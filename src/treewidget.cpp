#include "treewidget.h"
#include "season.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QDate>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QImageReader>
#include <QSvgRenderer>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QScreen>
#include <QStandardPaths>
#include <QWindow>
#include <QtMath>

namespace {

constexpr double CX = TreeScene::kWidth / 2.0;   // eje central del árbol
constexpr double kGroundY = 338.0;                // base (suelo)
constexpr double kTreeBottom = 348.0;             // donde empieza el texto

struct Tier { double top, bottom, half; };

// Pisos del árbol según el modelo (de arriba hacia abajo).
const QVector<Tier> &tiersFor(int model)
{
    static const QVector<Tier> classic = {
        { 52.0, 150.0, 62.0 },
        { 100.0, 228.0, 94.0 },
        { 165.0, 305.0, 126.0 },
    };
    static const QVector<Tier> tall = {   // abeto alto y delgado
        { 50.0, 112.0, 36.0 },
        { 82.0, 158.0, 52.0 },
        { 122.0, 206.0, 68.0 },
        { 166.0, 256.0, 84.0 },
        { 212.0, 305.0, 100.0 },
    };
    static const QVector<Tier> realistic = {   // franjas del abeto realista
        { 46.0, 125.0, 50.0 },
        { 80.0, 190.0, 82.0 },
        { 135.0, 250.0, 106.0 },
        { 190.0, 298.0, 122.0 },
    };
    if (model == TreeSettings::ModeloAlto)
        return tall;
    if (model == TreeSettings::ModeloRealista)
        return realistic;
    return classic;
}

// Espiral: cono de 5,5 vueltas que gira lentamente.
constexpr double kSpiralTop = 66.0, kSpiralBottom = 290.0, kSpiralRadius = 112.0, kSpiralTurns = 5.0;

QPointF spiralPoint(double u, double t, double phase, double *depth)
{
    const double y = kSpiralBottom - u * (kSpiralBottom - kSpiralTop);
    const double r = kSpiralRadius * (1.0 - u) + 3.0;
    const double th = u * kSpiralTurns * 2 * M_PI + t * 0.35 + phase;
    if (depth)
        *depth = std::cos(th);
    return QPointF(CX + r * std::sin(th), y + r * 0.24 * std::cos(th));
}

QPainterPath scallopPath(const Tier &t)
{
    const int n = 4 + int(t.half / 32.0);
    const double w = 2.0 * t.half / n;
    QPainterPath p;
    p.moveTo(CX - t.half, t.bottom);
    for (int i = 0; i < n; ++i) {
        const double x0 = CX - t.half + i * w;
        p.quadTo(x0 + w / 2.0, t.bottom + 11.0, x0 + w, t.bottom);
    }
    return p;
}

double halfWidthAt(const Tier &t, double frac)
{
    return t.half * std::pow(qBound(0.0, frac, 1.0), 1.2) * 0.9;
}

QPainterPath tierPath(const Tier &t)
{
    const double h = t.bottom - t.top;
    QPainterPath p;
    p.moveTo(CX, t.top);
    p.quadTo(CX - t.half * 0.45, t.top + h * 0.55, CX - t.half, t.bottom);
    const int n = 4 + int(t.half / 32.0);
    const double w = 2.0 * t.half / n;
    for (int i = 0; i < n; ++i) {
        const double x0 = CX - t.half + i * w;
        p.quadTo(x0 + w / 2.0, t.bottom + 11.0, x0 + w, t.bottom);
    }
    p.quadTo(CX + t.half * 0.45, t.top + h * 0.55, CX, t.top);
    p.closeSubpath();
    return p;
}

QColor mix(const QColor &a, const QColor &b, double k)
{
    k = qBound(0.0, k, 1.0);
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * k),
                            float(a.greenF() + (b.greenF() - a.greenF()) * k),
                            float(a.blueF() + (b.blueF() - a.blueF()) * k),
                            float(a.alphaF() + (b.alphaF() - a.alphaF()) * k));
}

QColor withAlpha(QColor c, double a)
{
    c.setAlphaF(float(qBound(0.0, a, 1.0)));
    return c;
}

// Regalos al pie del árbol (coordenadas de la escena)
const QRectF kGiftBoxes[] = { QRectF(50, kGroundY - 18, 26, 18), QRectF(76, kGroundY - 30, 40, 30),
                              QRectF(164, kGroundY - 34, 42, 34), QRectF(208, kGroundY - 20, 28, 20) };
constexpr int kGiftCount = int(std::size(kGiftBoxes));

QRectF giftLid(const QRectF &r)
{
    return QRectF(r.left() - 2, r.top(), r.width() + 4, qMax(5.0, r.height() * 0.24));
}

constexpr int kClassicColors = 6;   // colores de las bolas clásicas multicolor
constexpr int kClassicBlue = 2;     // la azul: lleva el logo de Deepin

constexpr double kGiftAnim = 2.6;   // segundos que dura la sorpresa de un regalo

double rnd(double a, double b)
{
    return a + (b - a) * QRandomGenerator::global()->generateDouble();
}

void drawOutlinedText(QPainter &p, const QString &text, const QFont &font, const QPointF &center,
                      double maxWidth, const QColor &fill, const QColor &outline, double outlineWidth)
{
    QPainterPath path;
    path.addText(0, 0, font, text);
    const QRectF br = path.boundingRect();
    if (br.isEmpty())
        return;
    const double sc = br.width() > maxWidth ? maxWidth / br.width() : 1.0;

    p.save();
    p.translate(center);
    p.scale(sc, sc);
    p.translate(-br.center());
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(outline, outlineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(path);
    QLinearGradient g(0, br.top(), 0, br.bottom());
    g.setColorAt(0, fill.lighter(145));
    g.setColorAt(0.5, fill);
    g.setColorAt(1, fill.darker(125));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawPath(path);
    p.restore();
}

// Punto aleatorio dentro del árbol, eligiendo un piso ponderado por su área.
QPointF randomPointInTree(QRandomGenerator &rng, const QVector<Tier> &tiers)
{
    QVector<double> areas;
    double total = 0;
    for (const Tier &t : tiers) {
        areas << t.half * (t.bottom - t.top);
        total += areas.last();
    }
    double r = rng.generateDouble() * total;
    int idx = 0;
    while (idx < tiers.size() - 1 && r > areas[idx]) {
        r -= areas[idx];
        ++idx;
    }
    const Tier &t = tiers[idx];
    const double h = t.bottom - t.top;
    const double y = t.top + 18 + rng.generateDouble() * (h - 22);
    const double frac = (y - t.top) / h;
    const double x = CX + (rng.generateDouble() * 2 - 1) * halfWidthAt(t, frac);
    return QPointF(x, y);
}

// Caché en disco de imágenes que cuesta generar (abeto realista, cara del mapache):
// así el arbolito arranca rápido. El nombre lleva lo que las define.
QString cacheFile(const QString &name)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (dir.isEmpty() || !QDir().mkpath(dir))
        return {};
    return dir + QLatin1Char('/') + name;
}

QImage loadCached(const QString &path, const QSize &expected)
{
    if (path.isEmpty() || !QFileInfo::exists(path))
        return {};
    QImage img(path);
    if (img.size() != expected)
        return {};
    return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

// Guarda la imagen y deja solo las `keep` más recientes con el mismo prefijo.
void storeCached(const QString &path, const QImage &img, const QString &prefix, int keep)
{
    if (path.isEmpty() || !img.save(path, "PNG"))
        return;
    QDir dir = QFileInfo(path).dir();
    const QFileInfoList old = dir.entryInfoList({ prefix + QStringLiteral("*.png") }, QDir::Files, QDir::Time);
    for (int i = keep; i < old.size(); ++i)
        QFile::remove(old[i].absoluteFilePath());
}

// Recorta la imagen al cuadrado central y la deja de un tamaño cómodo.
QImage squareCrop(const QImage &src, int size)
{
    if (src.isNull())
        return {};
    const int side = qMin(src.width(), src.height());
    const QImage sq = src.copy((src.width() - side) / 2, (src.height() - side) / 2, side, side);
    return sq.scaled(size, size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
        .convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

} // namespace

// ───────────────────────────── TreeScene ─────────────────────────────

void TreeScene::setSettings(const TreeSettings &s)
{
    const TreeSettings old = m_s;
    const double oldH = baseHeight();
    const bool first = !m_initialized;
    m_initialized = true;
    m_s = s;
    ++m_stamp;
    if (!m_now.isValid())
        m_now = Season::now();
    m_fireworks.setArea(QRectF(0, 0, kWidth, 300));
    m_giftFireworks.setArea(QRectF(0, 0, kWidth, 300));
    const bool shapeChanged = old.treeModel != s.treeModel;
    if (first || shapeChanged || old.lightCount != s.lightCount)
        regenerateLights();
    if (first || shapeChanged || old.ornamentCount != s.ornamentCount)
        regenerateOrnaments();
    if (first || old.ornamentImage != s.ornamentImage)
        m_customImage = loadBallImage(s.ornamentImage);
    if (first || old.treeSnow() != s.treeSnow() || old.snowAmount != s.snowAmount || oldH != baseHeight())
        regenerateSnow();
}

double TreeScene::baseHeight() const
{
    double h = kTreeBottom;
    if (!m_s.message.trimmed().isEmpty())
        h += 38;
    if (m_s.showCountdown)
        h += 24;
    return h + 6;
}

void TreeScene::regenerateLights()
{
    QRandomGenerator lrng(2025);
    m_lights.clear();
    for (int i = 0; i < m_s.lightCount; ++i) {
        Light l;
        l.pos = randomPointInTree(lrng, tiersFor(m_s.treeModel));
        l.colorIdx = int(lrng.bounded(1000));
        l.phase = lrng.generateDouble() * 2 * M_PI;
        l.rate = 0.6 + lrng.generateDouble() * 0.8;
        m_lights << l;
    }
}

void TreeScene::regenerateOrnaments()
{
    // Posiciones fijas (semilla) y separadas entre sí para que no se encimen.
    QRandomGenerator rng(1224);
    m_ornaments.clear();
    for (int i = 0; i < m_s.ornamentCount; ++i) {
        Ornament o;
        for (int tries = 0; tries < 40; ++tries) {
            o.pos = randomPointInTree(rng, tiersFor(m_s.treeModel));
            bool ok = true;
            for (const Ornament &other : std::as_const(m_ornaments))
                if (QLineF(o.pos, other.pos).length() < 19) {
                    ok = false;
                    break;
                }
            if (ok)
                break;
        }
        o.colorIdx = int(rng.bounded(1000));
        o.radius = 5.5 + rng.generateDouble() * 2.0;
        m_ornaments << o;
    }
}

TreeScene::OrnamentKind TreeScene::ornamentKind(int index) const
{
    const OrnamentKind kind = baseOrnamentKind(index);
    // Las bolas clásicas azules llevan el logo de Deepin (en multicolor; si se
    // eligió un solo color, se respeta)
    if (kind == Clasica && m_s.ornamentMulticolor && index < m_ornaments.size()
        && m_ornaments[index].colorIdx % kClassicColors == kClassicBlue)
        return Logo;
    return kind;
}

TreeScene::OrnamentKind TreeScene::baseOrnamentKind(int index) const
{
    switch (m_s.ornamentStyle) {
    case TreeSettings::BolasLogo:
        return Logo;
    case TreeSettings::BolasMapache:
        return Mapache;
    case TreeSettings::BolasClasicas:
        return Clasica;
    case TreeSettings::BolasImagen:
        return m_customImage.isNull() ? Clasica : Propia;
    default: {
        static const OrnamentKind mix[] = { Logo, Mapache, Clasica };
        return mix[index % 3];
    }
    }
}

const QImage &TreeScene::deepinLogo()
{
    static QImage img;
    static bool tried = false;
    if (tried)
        return img;
    tried = true;

    const QStringList candidates = {
        QStringLiteral("/usr/share/icons/bloom-classic/places/128/deepin-launcher.svg"),
        QStringLiteral("/usr/share/icons/bloom-classic/places/256/deepin-launcher.svg"),
        QStringLiteral("/usr/share/icons/bloom-classic-dark/places/128/deepin-launcher.svg"),
        QStringLiteral("/usr/share/icons/bloom-classic/places/64/deepin-launcher.svg"),
    };
    for (const QString &path : candidates) {
        if (!QFileInfo::exists(path))
            continue;
        QSvgRenderer r(path);
        if (!r.isValid())
            continue;
        img = QImage(160, 160, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        r.render(&p, QRectF(0, 0, 160, 160));
        return img;
    }

    // Respaldo: bola azul con un remolino blanco dibujado a mano.
    img = QImage(160, 160, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, 0, 160);
    g.setColorAt(0, QColor("#00abff"));
    g.setColorAt(1, QColor("#0163fa"));
    p.setPen(QPen(Qt::white, 8));
    p.setBrush(g);
    p.drawEllipse(QRectF(6, 6, 148, 148));
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i < 3; ++i) {
        p.setPen(QPen(QColor(255, 255, 255, 230 - i * 50), 9 - i * 2, Qt::SolidLine, Qt::RoundCap));
        const double rr = 52 - i * 15;
        p.drawArc(QRectF(80 - rr, 80 - rr, 2 * rr, 2 * rr), (40 + i * 70) * 16, 230 * 16);
    }
    return img;
}

QIcon TreeScene::appIcon()
{
    return QIcon(QStringLiteral(":/arbolito-navidad.svg"));
}

const QImage &TreeScene::raccoonFace()
{
    static QImage img;
    static bool tried = false;
    if (tried)
        return img;
    tried = true;

    // El mapache, mascota de Deepin, viene en uno de los fondos de pantalla del sistema.
    // Decodificar ese JPEG grande tarda: la cara recortada se guarda en caché.
    const QString wallpaper = QStringLiteral("/usr/share/wallpapers/deepin/deepin_raccoon.jpg");
    const QFileInfo wi(wallpaper);
    const QString cached = wi.exists()
            ? cacheFile(QStringLiteral("mapache-v1-%1-%2.png").arg(wi.size()).arg(wi.lastModified().toSecsSinceEpoch()))
            : QString();
    img = loadCached(cached, QSize(160, 160));
    if (!img.isNull())
        return img;
    QImageReader reader(wallpaper);
    const QSize full = reader.size();
    if (full.isValid()) {
        // Zona de la cara (proporcional, para no depender de la resolución exacta).
        const int side = int(full.width() * 0.172);
        const QRect face(int(full.width() * 0.418), int(full.height() * 0.352), side, side);
        reader.setClipRect(face);
        reader.setScaledSize(QSize(160, 160));
        img = reader.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (!img.isNull())
            storeCached(cached, img, QStringLiteral("mapache-"), 1);
    }
    if (img.isNull())
        img = deepinLogo();   // si no está el fondo, usar el logo
    return img;
}

QImage TreeScene::loadBallImage(const QString &path)
{
    if (path.isEmpty() || !QFileInfo::exists(path))
        return {};
    if (path.endsWith(QLatin1String(".svg"), Qt::CaseInsensitive)) {
        QSvgRenderer r(path);
        if (!r.isValid())
            return {};
        QImage img(160, 160, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::white);
        QPainter p(&img);
        r.render(&p, QRectF(0, 0, 160, 160));
        return img;
    }
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize sz = reader.size();
    if (sz.isValid() && qMax(sz.width(), sz.height()) > 1200)
        reader.setScaledSize(sz.scaled(800, 800, Qt::KeepAspectRatio));
    return squareCrop(reader.read(), 160);
}

void TreeScene::regenerateSnow()
{
    m_flakes.clear();
    if (!m_s.treeSnow() || m_iconMode)
        return;
    auto *rng = QRandomGenerator::global();
    const double h = baseHeight();
    for (int i = 0; i < m_s.snowAmount; ++i) {
        Flake f;
        f.front = rng->bounded(3) != 0;
        f.radius = f.front ? 1.2 + rng->generateDouble() * 2.0 : 0.8 + rng->generateDouble() * 1.2;
        f.speed = (f.front ? 22 : 12) + rng->generateDouble() * 22;
        f.phase = rng->generateDouble() * 2 * M_PI;
        f.pos = QPointF(rng->generateDouble() * kWidth, rng->generateDouble() * h);
        m_flakes << f;
    }
}

void TreeScene::update(double t, double dt)
{
    m_time = t;
    const double h = baseHeight();
    auto *rng = QRandomGenerator::global();
    for (Flake &f : m_flakes) {
        f.pos.ry() += f.speed * dt;
        f.pos.rx() += std::sin(t * 1.3 + f.phase) * 10.0 * dt;
        if (f.pos.y() > h + 4) {
            f.pos = QPointF(rng->generateDouble() * kWidth, -4);
        }
        if (f.pos.x() < -4) f.pos.rx() += kWidth + 8;
        if (f.pos.x() > kWidth + 4) f.pos.rx() -= kWidth + 8;
    }

    for (Spark &s : m_sparks) {
        s.vel.ry() += 180 * dt;
        s.pos += s.vel * dt;
        s.life -= dt * 1.1;
    }
    m_sparks.erase(std::remove_if(m_sparks.begin(), m_sparks.end(),
                                  [](const Spark &s) { return s.life <= 0; }),
                   m_sparks.end());

    for (Spark &s : m_sparks)
        if (s.snow)
            s.vel.rx() *= std::exp(-dt * 1.5);   // la nieve frena en el aire
    for (Confetti &c : m_confetti) {
        c.vel *= std::exp(-dt * 1.8);
        c.vel.ry() += 90 * dt;
        c.pos += c.vel * dt;
        c.angle += c.spin * dt;
        c.life -= dt;
    }
    m_confetti.erase(std::remove_if(m_confetti.begin(), m_confetti.end(),
                                    [](const Confetti &c) { return c.life <= 0; }),
                     m_confetti.end());

    m_wiggle *= std::exp(-dt * 2.8);

    // La fecha se mira una vez por segundo (cuenta regresiva, Reyes, adviento…)
    if (t - m_nowAt >= 1.0 || t < m_nowAt) {
        m_now = Season::now();
        m_nowAt = t;
    }
    // El 1 de enero (y en el último minuto del año) hay fuegos detrás del árbol
    if (m_s.seasonal && !m_iconMode && Season::isNewYear(m_now) && t >= m_nextRocket) {
        m_fireworks.launch();
        m_nextRocket = t + rnd(1.2, 3.2);
    }
    m_fireworks.update(dt);
    m_giftFireworks.update(dt);

    if (m_openGift >= 0) {
        const double before = m_giftT;
        m_giftT += dt;
        if (before < 0.15 && m_giftT >= 0.15) {   // la sorpresa sale cuando se levanta la tapa
            const QRectF box = kGiftBoxes[m_openGift];
            const QPointF top(box.center().x(), box.top());
            if (m_surprise == SorpresaConfeti) {
                static const QColor colors[] = { QColor("#ff5252"), QColor("#ffd740"), QColor("#69f0ae"),
                                                 QColor("#40c4ff"), QColor("#e040fb"), QColor("#ffffff") };
                for (int i = 0; i < 70; ++i) {
                    Confetti c;
                    c.pos = top;
                    const double ang = qDegreesToRadians(rnd(-150, -30));
                    const double sp = rnd(120, 300);
                    c.vel = QPointF(std::cos(ang) * sp, std::sin(ang) * sp);
                    c.angle = rnd(0, 360);
                    c.spin = rnd(-540, 540);
                    c.life = rnd(1.6, 2.4);
                    c.color = colors[i % int(std::size(colors))];
                    m_confetti << c;
                }
            } else if (m_surprise == SorpresaFuegos) {
                m_giftFireworks.burstAt(QPointF(top.x(), top.y() - 80), 0.8);
                m_giftFireworks.burstAt(QPointF(top.x() + rnd(-30, 30), top.y() - 130), 0.65);
            }
        }
        if (m_giftT >= kGiftAnim)
            m_openGift = -1;
    }
}

bool TreeScene::openGiftAt(const QPointF &pos)
{
    if (!m_s.showGifts)
        return false;
    for (int i = kGiftCount - 1; i >= 0; --i) {
        const QRectF hit = kGiftBoxes[i].adjusted(-3, -6, 3, 0);
        if (!hit.contains(pos))
            continue;
        if (m_openGift >= 0)
            return true;   // ya hay uno abierto: esperar a que termine
        m_openGift = i;
        m_giftT = 0;
        // Una sorpresa distinta de la anterior
        do {
            m_surprise = QRandomGenerator::global()->bounded(int(SurpriseCount));
        } while (m_surprise == m_lastSurprise);
        m_lastSurprise = m_surprise;
        if (m_surprise == SorpresaMensaje) {
            static const char *const greetings[] = {
                QT_TRANSLATE_NOOP("TreeScene", "¡Felices fiestas!"),
                QT_TRANSLATE_NOOP("TreeScene", "¡Próspero Año Nuevo!"),
                QT_TRANSLATE_NOOP("TreeScene", "¡Paz y amor!"),
                QT_TRANSLATE_NOOP("TreeScene", "¡Eres genial!"),
                QT_TRANSLATE_NOOP("TreeScene", "¡Un abrazo!"),
                QT_TRANSLATE_NOOP("TreeScene", "¡Ho, ho, ho!"),
                QT_TRANSLATE_NOOP("TreeScene", "¡Gracias por usar Deepin!"),
            };
            m_greeting = QCoreApplication::translate(
                    "TreeScene", greetings[QRandomGenerator::global()->bounded(int(std::size(greetings)))]);
        }
        m_wiggle = qMax(m_wiggle, 1.5);
        return true;
    }
    return false;
}

void TreeScene::shake(double dx, double dy)
{
    const double speed = std::hypot(dx, dy);
    if (speed < 2)
        return;
    // Se inclina hacia el lado contrario al movimiento y se balancea
    m_wiggle = qBound(-6.0, m_wiggle - dx * 0.12, 6.0);
    // Si hay nieve en las ramas (o nevando), se cae un poco
    if (!(m_s.branchSnow || m_s.treeSnow() || m_s.groundSnow))
        return;
    const int n = qMin(6, int(speed / 6) + 1);
    QRandomGenerator *rng = QRandomGenerator::global();
    for (int i = 0; i < n; ++i) {
        Spark s;
        s.pos = randomPointInTree(*rng, tiersFor(m_s.treeModel));
        s.vel = QPointF(-dx * rnd(2, 5) + rnd(-15, 15), rnd(-20, 10));
        s.life = rnd(0.9, 1.4);
        s.color = Qt::white;
        s.snow = true;
        m_sparks << s;
    }
}

void TreeScene::celebrate()
{
    for (int i = 0; i < 3; ++i)
        m_fireworks.launch();
}

bool TreeScene::kingsDecor() const
{
    return m_s.seasonal && Season::isKingsSeason(m_now.date());
}

int TreeScene::visibleOrnaments() const
{
    if (!m_s.adventCalendar)
        return m_ornaments.size();
    return Season::adventOrnaments(m_now.date(), m_ornaments.size());
}

void TreeScene::burst(const QPointF &pos)
{
    const QVector<QColor> pal = lightPalette();
    auto *rng = QRandomGenerator::global();
    for (int i = 0; i < 36; ++i) {
        const double ang = rng->generateDouble() * 2 * M_PI;
        const double sp = 60 + rng->generateDouble() * 140;
        Spark s;
        s.pos = pos;
        s.vel = QPointF(std::cos(ang) * sp, std::sin(ang) * sp - 60);
        s.life = 0.7 + rng->generateDouble() * 0.5;
        s.color = rng->bounded(3) == 0 ? QColor("#fff8e1") : pal[rng->bounded(pal.size())];
        m_sparks << s;
    }
    m_wiggle = 3.0;
}

QVector<QColor> TreeScene::lightPalette() const
{
    switch (m_s.lightMode) {
    case TreeSettings::Calidas:
        return { QColor("#ffd27a"), QColor("#ffb347"), QColor("#fff1c1"), QColor("#ffcc66") };
    case TreeSettings::Frias:
        return { QColor("#bfe9ff"), QColor("#7fd4ff"), QColor("#ffffff"), QColor("#9fb8ff") };
    case TreeSettings::ColorUnico:
        return { m_s.lightColor };
    default:
        return { QColor("#ff3b3b"), QColor("#ffd23f"), QColor("#3b8bff"),
                 QColor("#3bff6e"), QColor("#ff5ce1"), QColor("#ff9a3b") };
    }
}

void TreeScene::paint(QPainter &p, double t) const
{
    p.setRenderHint(QPainter::Antialiasing);

    if (!m_iconMode) {
        paintSnow(p, false);
        m_fireworks.paint(p);   // detrás del árbol
    }

    p.save();
    const double angle = m_wiggle * std::sin(t * 16.0);
    p.translate(CX, kGroundY);
    p.rotate(angle);
    p.translate(-CX, -kGroundY);
    if (m_s.treeModel == TreeSettings::ModeloPixel && !m_iconMode)
        paintPixelated(p, t);
    else
        paintTreeLayer(p, t);
    p.restore();

    if (!m_iconMode) {
        paintTexts(p);
        paintSnow(p, true);
        paintSparks(p);
        paintOpenGift(p);
        m_giftFireworks.paint(p);
    }
}

void TreeScene::paintTreeLayer(QPainter &p, double t) const
{
    const int model = m_s.treeModel;

    // Capa estática 1: sombra, tronco y árbol (la Espiral gira: se dibuja en vivo)
    const bool spiral = model == TreeSettings::ModeloEspiral;
    drawLayer(p, LayerTree, spiral ? QStringLiteral("espiral") : QString(), [&](QPainter &p) {
    if (!m_iconMode && !m_pixelPass) {
        QRadialGradient sh(QPointF(CX, kGroundY), 120);
        sh.setColorAt(0, QColor(0, 0, 0, 70));
        sh.setColorAt(1, QColor(0, 0, 0, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(sh);
        p.save();
        p.translate(CX, kGroundY);
        p.scale(1.0, 0.09);
        p.drawEllipse(QPointF(0, 0), 120, 120);
        p.restore();
    }
    if (spiral)
        return;
        if (model == TreeSettings::ModeloRealista) {
            p.save();
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(QRectF(0, 0, kWidth, kTreeBottom), realisticTree());
            p.restore();
        } else {
            // Tronco
            const QColor bark = m_s.trunkColor;
            QRectF trunk(CX - 14, 295, 28, kGroundY - 295);
            QLinearGradient tg(trunk.topLeft(), trunk.topRight());
            tg.setColorAt(0, bark.darker(140));
            tg.setColorAt(0.4, bark.lighter(115));
            tg.setColorAt(1, bark.darker(175));
            p.setPen(Qt::NoPen);
            p.setBrush(tg);
            p.drawRoundedRect(trunk, 3, 3);
            paintTree(p);
        }
    });

    if (spiral) {
        paintSpiral(p, t);
    } else {
        if (m_s.showGarland)
            paintGarland(p, t);          // las cuentas brillan: en vivo
        if (m_s.showOrnaments) {
            drawLayer(p, LayerOrnaments, QString::number(visibleOrnaments()),
                      [&](QPainter &p) { paintOrnaments(p); });
            paintAdventGlint(p, t);
        }
        paintLights(p, t);
    }
    const bool kings = kingsDecor();
    if (m_s.groundSnow || m_s.showGifts || kings) {
        // La tapa del regalo abierto se dibuja aparte (vuela)
        const int open = m_iconMode ? -1 : m_openGift;
        drawLayer(p, LayerFront, QStringLiteral("%1|%2").arg(open).arg(kings), [&](QPainter &p) {
            if (m_s.groundSnow)
                paintGroundSnow(p);
            if (m_s.showGifts)
                for (int i = 0; i < kGiftCount; ++i)
                    drawGift(p, i, true, i != open);
            if (kings)
                paintCrowns(p);
        });
    }
    if (m_s.showStar) {
        if (kings && m_s.topper == TreeSettings::PuntaEstrella)
            paintBethlehemTail(p, t);
        paintStar(p, t);
    }
    if (m_s.showRaccoon && !m_iconMode)
        paintRaccoon(p, t);
}

const QImage &TreeScene::glowSprite(const QColor &c, double scale) const
{
    if (std::abs(m_glowScale - scale) > 1e-6) {
        m_glowSprites.clear();
        m_glowScale = scale;
    }
    auto it = m_glowSprites.find(c.rgba());
    if (it == m_glowSprites.end()) {
        const double gr = 11.0;
        const int side = qCeil(2 * gr * scale) + 2;
        QImage img(side, side, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter q(&img);
        q.setRenderHint(QPainter::Antialiasing);
        q.translate(side / 2.0, side / 2.0);
        q.scale(scale, scale);
        QRadialGradient g(QPointF(0, 0), gr);
        g.setColorAt(0, withAlpha(c, 0.75));
        g.setColorAt(0.4, withAlpha(c, 0.25));
        g.setColorAt(1, withAlpha(c, 0));
        q.setPen(Qt::NoPen);
        q.setBrush(g);
        q.drawEllipse(QPointF(0, 0), gr, gr);
        q.end();
        it = m_glowSprites.insert(c.rgba(), img);
    }
    return *it;
}

const QImage &TreeScene::beadSprite(const QColor &c, double radius, double scale) const
{
    const QString key = QStringLiteral("%1|%2|%3").arg(c.rgba()).arg(radius).arg(scale);
    auto it = m_beadSprites.find(key);
    if (it == m_beadSprites.end()) {
        if (m_beadSprites.size() > 8)
            m_beadSprites.clear();
        const int side = qCeil(2 * (radius + 0.5) * scale) + 2;
        QImage img(side, side, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter q(&img);
        q.setRenderHint(QPainter::Antialiasing);
        q.translate(side / 2.0, side / 2.0);
        q.scale(scale, scale);
        q.setPen(Qt::NoPen);
        q.setBrush(c);
        q.drawEllipse(QPointF(0, 0), radius, radius);
        q.end();
        it = m_beadSprites.insert(key, img);
    }
    return *it;
}

void TreeScene::drawLayer(QPainter &p, Layer layer, const QString &key,
                          const std::function<void(QPainter &)> &draw) const
{
    // El icono se dibuja una sola vez; el pixel art se pinta a muy baja resolución y
    // después se cuantiza, así que pasar por una imagen intermedia cambiaría los píxeles.
    if (m_iconMode || m_pixelPass) {
        draw(p);
        return;
    }
    // Escala real en píxeles del dispositivo (la del meneo no cuenta: es una rotación)
    const QTransform tr = p.transform();
    const double dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    const double s = std::hypot(tr.m11(), tr.m12()) * dpr;
    LayerCache &c = m_layers[layer];
    if (c.image.isNull() || c.stamp != m_stamp || std::abs(c.scale - s) > 1e-6 || c.key != key) {
        c.image = QImage(qCeil(kWidth * s), qCeil(baseHeight() * s), QImage::Format_ARGB32_Premultiplied);
        c.image.fill(Qt::transparent);
        QPainter q(&c.image);
        q.setRenderHints(p.renderHints() | QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        q.scale(s, s);
        draw(q);
        q.end();
        c.scale = s;
        c.stamp = m_stamp;
        c.key = key;
    }
    p.save();
    // Sin rotación la copia es píxel a píxel; durante el meneo, suavizada
    p.setRenderHint(QPainter::SmoothPixmapTransform, tr.isRotating());
    p.drawImage(QRectF(0, 0, c.image.width() / s, c.image.height() / s), c.image);
    p.restore();
}

void TreeScene::paintPixelated(QPainter &p, double t) const
{
    // Se dibuja el árbol en baja resolución, se reduce la paleta y se amplía sin suavizar.
    const double px = qBound(3, m_s.pixelSize, 8);
    QImage img(int(std::ceil(kWidth / px)), int(std::ceil(kTreeBottom / px)), QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    {
        QPainter q(&img);
        q.scale(1.0 / px, 1.0 / px);
        m_pixelPass = true;
        paintTreeLayer(q, t);
        m_pixelPass = false;
    }
    auto level = [](int v) { return qBound(0, (v * 6 + 127) / 255 * 255 / 6, 255); };
    for (int y = 0; y < img.height(); ++y) {
        auto *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const QRgb c = line[x];
            line[x] = qAlpha(c) < 120 ? 0 : qRgba(level(qRed(c)), level(qGreen(c)), level(qBlue(c)), 255);
        }
    }
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawImage(QRectF(0, 0, img.width() * px, img.height() * px), img);
    p.restore();
}

void TreeScene::paintSpiral(QPainter &p, double t) const
{
    const QColor base = m_s.treeColor;
    const QVector<QColor> pal = lightPalette();
    const double sizeK = m_s.ornamentSize / 100.0;
    const double sf = m_s.blinkSpeed * 0.55;
    const double tt = m_iconMode ? 0.0 : t * m_s.spiralSpeed / 3.0;   // spiralPoint gira 0,35 rad/s con tt

    // Halo del cono
    QPainterPath cone;
    cone.moveTo(CX, kSpiralTop - 6);
    cone.lineTo(CX - kSpiralRadius - 6, kSpiralBottom + 8);
    cone.lineTo(CX + kSpiralRadius + 6, kSpiralBottom + 8);
    cone.closeSubpath();
    QLinearGradient cg(0, kSpiralTop, 0, kSpiralBottom);
    cg.setColorAt(0, withAlpha(base.lighter(150), 0.0));
    cg.setColorAt(1, withAlpha(base.lighter(130), 0.09));
    p.setPen(Qt::NoPen);
    p.setBrush(cg);
    p.drawPath(cone);

    // Base: un pequeño pie
    p.setBrush(QColor("#5d4037"));
    p.drawRoundedRect(QRectF(CX - 10, kSpiralBottom + 6, 20, kGroundY - kSpiralBottom - 6), 3, 3);

    constexpr int steps = 420;
    const bool useSprites = !m_iconMode && !m_pixelPass;
    const double spriteScale = useSprites
            ? std::hypot(p.transform().m11(), p.transform().m12())
                    * (p.device() ? p.device()->devicePixelRatioF() : 1.0)
            : 1.0;

    // Puntos de la cinta, calculados una vez por fotograma
    QPointF pts[steps + 1];
    double depth[steps + 1];
    for (int k = 0; k <= steps; ++k)
        pts[k] = spiralPoint(double(k) / steps, tt, 0, &depth[k]);

    for (int pass = 0; pass < 2; ++pass) {
        const bool front = pass == 1;
        // Cinta principal: los tramos seguidos con el mismo tono y grosor se dibujan
        // de una sola vez (antes era una línea por tramo: 840 por fotograma)
        p.setBrush(Qt::NoBrush);
        QPainterPath run;
        int runKey = -1;
        double runW = 0;
        QColor runColor;
        auto flush = [&] {
            if (runKey >= 0 && !run.isEmpty()) {
                p.setPen(QPen(runColor, runW, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawPath(run);
            }
            run = QPainterPath();
            runKey = -1;
        };
        for (int k = 0; k < steps; ++k) {
            const double d0 = depth[k];
            if ((d0 >= 0) != front) {
                flush();
                continue;
            }
            const double z = (d0 + 1) / 2;
            const int zq = qBound(0, int(z * 10 + 0.5), 10);                // 11 tonos
            const double w = (2.0 + 3.2 * zq / 10.0) * (1.0 - 0.45 * double(k) / steps);
            const int wq = int(w * 4 + 0.5);                                 // grosor de 0,25 en 0,25
            const int key = zq * 1000 + wq;
            if (key != runKey) {
                flush();
                runKey = key;
                runW = wq / 4.0;
                runColor = mix(base.darker(230), base.lighter(150), zq / 10.0);
                if (!front)
                    runColor.setAlphaF(0.6f);
                run.moveTo(pts[k]);
            }
            run.lineTo(pts[k + 1]);
        }
        flush();

        // Guirnalda dorada en la cara opuesta
        if (m_s.showGarland) {
            const double br = front ? 1.8 : 1.2;
            if (useSprites) {
                // La cuenta ya dibujada, copiada 160 veces: mucho más barato que 160 círculos
                const QImage &bead = beadSprite(withAlpha(m_s.garlandColor, front ? 0.95 : 0.45), br, spriteScale);
                const double half = bead.width() / spriteScale / 2;
                for (int k = 0; k < 160; ++k) {
                    double d;
                    const QPointF pt = spiralPoint(k / 160.0, tt, M_PI, &d);
                    if ((d >= 0) == front)
                        p.drawImage(QRectF(pt.x() - half, pt.y() - half, 2 * half, 2 * half), bead);
                }
            } else {
                QPainterPath beads;
                for (int k = 0; k < 160; ++k) {
                    double d;
                    const QPointF pt = spiralPoint(k / 160.0, tt, M_PI, &d);
                    if ((d >= 0) == front)
                        beads.addEllipse(pt, br, br);
                }
                p.setPen(Qt::NoPen);
                p.setBrush(withAlpha(m_s.garlandColor, front ? 0.95 : 0.45));
                p.drawPath(beads);
            }
        }
        // Bolas colgando de la cinta
        if (m_s.showOrnaments) {
            const int visible = visibleOrnaments();
            for (int i = 0; i < visible; ++i) {
                double d;
                const double u = 0.04 + 0.9 * (i + 0.5) / m_ornaments.size();
                const QPointF pt = spiralPoint(u, tt, 0.4, &d);
                if ((d >= 0) != front)
                    continue;
                const OrnamentKind kind = ornamentKind(i);
                const double r = m_ornaments[i].radius * sizeK * (kind == Clasica ? 1.0 : 1.35) * (0.75 + 0.25 * (d + 1) / 2);
                drawOrnament(p, pt + QPointF(0, r + 2), r, kind, m_ornaments[i].colorIdx);
                if (!front) {   // las de atrás, un poco más oscuras
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(0, 0, 0, 70));
                    p.drawEllipse(pt + QPointF(0, r + 2), r, r);
                }
            }
        }
        // Luces sobre la cinta
        p.setPen(Qt::NoPen);
        for (int i = 0; i < m_lights.size(); ++i) {
            const Light &l = m_lights[i];
            double d;
            const QPointF pt = spiralPoint((i + 0.5) / m_lights.size(), tt, -0.25, &d);
            if ((d >= 0) != front)
                continue;
            const QColor c = pal[l.colorIdx % pal.size()];
            double b = m_iconMode ? 1.0 : (m_s.lightsOn ? 0.2 + 0.8 * (0.5 + 0.5 * std::sin(t * sf * l.rate + l.phase)) : 0.0);
            if (!front)
                b *= 0.45;
            if (b > 0.05) {
                if (useSprites) {
                    // El mismo halo ya dibujado que usan los otros modelos (radio 11 ≈ 10)
                    const QImage &spr = glowSprite(c, spriteScale);
                    const double half = spr.width() / spriteScale / 2 * (10.0 / 11.0);
                    p.setOpacity(b);
                    p.drawImage(QRectF(pt.x() - half, pt.y() - half, 2 * half, 2 * half), spr);
                    p.setOpacity(1.0);
                } else {
                    QRadialGradient g(pt, 10);
                    g.setColorAt(0, withAlpha(c, 0.75 * b));
                    g.setColorAt(1, withAlpha(c, 0));
                    p.setBrush(g);
                    p.drawEllipse(pt, 10, 10);
                }
            }
            p.setBrush(m_s.lightsOn || m_iconMode ? mix(c.darker(260), c.lighter(115), b) : c.darker(280));
            p.drawEllipse(pt, 2.4, 2.4);
        }
    }
}

const QImage &TreeScene::realisticTree() const
{
    // Generar el abeto cuesta unos cientos de milisegundos: se guarda y solo se
    // rehace si cambian sus colores o la densidad (compartido con los iconos).
    static QImage cache;
    static QString cacheKey;
    const QString key = QStringLiteral("%1|%2|%3").arg(m_s.treeColor.rgba()).arg(m_s.trunkColor.rgba()).arg(m_s.needleDensity);
    if (key == cacheKey && !cache.isNull())
        return cache;
    cacheKey = key;

    constexpr double k = 3.0;   // resolución extra para que se vea nítido al agrandarlo
    // También en disco: generarlo tarda medio segundo y retrasaría el arranque.
    // (Cambiar la versión "v1" si cambia el dibujo.)
    const QString file = cacheFile(QStringLiteral("abeto-v1-%1.png").arg(QString::fromLatin1(
            QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Md5).toHex().left(12))));
    cache = loadCached(file, QSize(int(kWidth * k), int(kTreeBottom * k)));
    if (!cache.isNull())
        return cache;
    struct Store {   // se guarda al terminar de dibujarlo
        const QString &file;
        ~Store() { storeCached(file, cache, QStringLiteral("abeto-"), 3); }
    } store { file };

    cache = QImage(int(kWidth * k), int(kTreeBottom * k), QImage::Format_ARGB32_Premultiplied);
    cache.fill(Qt::transparent);
    QPainter p(&cache);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(k, k);

    const QColor base = m_s.treeColor;
    const QColor bark = m_s.trunkColor;
    const double dens = qBound(50, m_s.needleDensity, 150) / 100.0;
    QRandomGenerator rng(1977);
    auto rnd = [&rng](double a, double b) { return a + (b - a) * rng.generateDouble(); };
    auto bez = [](const QPointF &a, const QPointF &c, const QPointF &b, double t) {
        return (1 - t) * (1 - t) * a + 2 * (1 - t) * t * c + t * t * b;
    };
    auto tangent = [](const QPointF &a, const QPointF &c, const QPointF &b, double t) {
        const QPointF d = 2 * (1 - t) * (c - a) + 2 * t * (b - c);
        const double l = std::hypot(d.x(), d.y());
        return l > 1e-6 ? d / l : QPointF(1, 0);
    };
    auto rotate = [](const QPointF &v, double ang) {
        return QPointF(v.x() * std::cos(ang) - v.y() * std::sin(ang), v.x() * std::sin(ang) + v.y() * std::cos(ang));
    };
    auto normalized = [](QPointF v) {
        const double l = std::hypot(v.x(), v.y());
        return l > 1e-6 ? v / l : v;
    };

    // Tronco con corteza y tallo central
    QPainterPath tp;
    tp.moveTo(CX - 6, 225);
    tp.lineTo(CX + 6, 225);
    tp.lineTo(CX + 11, kGroundY);
    tp.quadTo(CX, kGroundY + 3, CX - 11, kGroundY);
    tp.closeSubpath();
    QLinearGradient tg(CX - 11, 0, CX + 11, 0);
    tg.setColorAt(0, bark.darker(170));
    tg.setColorAt(0.35, bark.lighter(125));
    tg.setColorAt(1, bark.darker(210));
    p.setPen(Qt::NoPen);
    p.setBrush(tg);
    p.drawPath(tp);
    p.setPen(QPen(withAlpha(bark.darker(260), 0.65), 0.7, Qt::SolidLine, Qt::RoundCap));
    for (int i = 0; i < 18; ++i) {
        const double y0 = rnd(300, 330);
        const double x = CX + rnd(-8, 8);
        p.drawLine(QPointF(x, y0), QPointF(x + rnd(-1, 1), y0 + rnd(4, 9)));
    }
    // Interior denso y oscuro: entre las ramas no se ve a través del árbol
    QPainterPath core;
    core.moveTo(CX, 52);
    core.quadTo(CX - 36, 170, CX - 88, 284);
    core.quadTo(CX, 300, CX + 88, 284);
    core.quadTo(CX + 36, 170, CX, 52);
    QRadialGradient cg(QPointF(CX - 20, 150), 170);
    cg.setColorAt(0, base.darker(260));
    cg.setColorAt(1, base.darker(380));
    p.setPen(Qt::NoPen);
    p.setBrush(cg);
    p.drawPath(core);

    // Ramas: verticilos alrededor del tronco, en 3D (las de atrás más oscuras)
    struct Branch { QPointF a, c, b; double depth, len; };
    QVector<Branch> branches;
    const double apex = 44, baseY = 300, maxHalf = 124;
    for (double y = apex + 5; y < baseY; y += rnd(4.5, 7.0) / dens) {
        const double f = (y - apex) / (baseY - apex);
        const double half = maxHalf * std::pow(f, 0.9) + 5;
        const int n = 4 + int(f * 6 * dens);
        const double phase = rnd(0, 2 * M_PI);
        for (int i = 0; i < n; ++i) {
            const double phi = phase + i * 2 * M_PI / n + rnd(-0.3, 0.3);
            const double sx = std::sin(phi), depth = std::cos(phi);
            const double len = half * rnd(0.8, 1.08);
            const QPointF a(CX, y);
            const QPointF b(CX + len * sx, y + len * rnd(0.16, 0.27) + 3 * depth);
            const QPointF c(CX + len * sx * 0.55, y + len * 0.02 - 2);
            branches << Branch { a, c, b, depth, len };
        }
    }
    std::sort(branches.begin(), branches.end(), [](const Branch &x, const Branch &y) { return x.depth < y.depth; });

    float baseH, baseS, baseV;
    base.getHsvF(&baseH, &baseS, &baseV);
    if (baseH < 0)
        baseH = 0.38f;
    auto needles = [&](const QPointF &a, const QPointF &c, const QPointF &b, double t0, double shade, double scale) {
        const double len = QLineF(a, c).length() + QLineF(c, b).length();
        const int steps = qMax(3, int(len / 1.25 * dens));
        for (int j = 0; j <= steps; ++j) {
            const double t = t0 + (1 - t0) * j / steps;
            const QPointF pt = bez(a, c, b, t);
            const QPointF tan = tangent(a, c, b, t);
            for (int side = -1; side <= 1; side += 2) {
                QPointF dir = rotate(tan, side * qDegreesToRadians(rnd(35, 70)));
                dir.ry() += 0.35;   // las agujas caen un poco por su peso
                dir = normalized(dir);
                const double L = rnd(2.6, 4.6) * scale * (1.0 - 0.25 * t);
                // Luz desde arriba a la izquierda; las puntas (brotes nuevos) más claras
                const double light = 1.0 + 0.22 * (CX - pt.x()) / maxHalf - 0.12 * (pt.y() - 150) / 150;
                const double v = baseV * shade * (0.72 + 0.45 * t) * light * rnd(0.85, 1.15);
                const double sat = baseS * rnd(0.85, 1.1) * (1.0 - 0.12 * t);
                const double h = baseH + rnd(-0.015, 0.015) - 0.02 * t;
                const QColor col = QColor::fromHsvF(float(std::fmod(h + 1.0, 1.0)), float(qBound(0.0, sat, 1.0)),
                                                    float(qBound(0.0, v, 1.0)), float(rnd(0.75, 1.0)));
                p.setPen(QPen(col, rnd(0.55, 0.9), Qt::SolidLine, Qt::RoundCap));
                p.drawLine(pt, pt + dir * L);
            }
        }
    };

    p.setBrush(Qt::NoBrush);
    for (const Branch &br : std::as_const(branches)) {
        const double shade = 0.45 + 0.55 * (br.depth + 1) / 2;
        QPainterPath twig;   // la rama se ve desde donde sale del follaje interior
        twig.moveTo(bez(br.a, br.c, br.b, 0.3));
        for (int j = 1; j <= 8; ++j)
            twig.lineTo(bez(br.a, br.c, br.b, 0.3 + 0.7 * j / 8));
        p.setPen(QPen(mix(bark.darker(150), base.darker(260), 0.5), 0.4 + 0.8 * shade));
        p.drawPath(twig);
        needles(br.a, br.c, br.b, 0.18, shade, 1.0);

        const int subs = 2 + int(br.len / 28);
        for (int k2 = 0; k2 < subs; ++k2) {
            const double t0 = rnd(0.3, 0.88);
            const QPointF o = bez(br.a, br.c, br.b, t0);
            QPointF dir = rotate(tangent(br.a, br.c, br.b, t0), (k2 % 2 ? 1 : -1) * qDegreesToRadians(rnd(25, 50)));
            dir.ry() += 0.25;
            dir = normalized(dir);
            const double sl = br.len * rnd(0.18, 0.32) * (1.0 - 0.4 * t0);
            const QPointF e = o + dir * sl;
            const QPointF m = (o + e) / 2 + QPointF(0, -sl * 0.1);
            p.setPen(QPen(mix(bark.darker(150), base.darker(260), 0.5), 0.5));
            p.drawLine(o, e);
            needles(o, m, e, 0.0, shade, 0.85);
        }
    }

    // Sombreado general (solo sobre lo pintado): interior más oscuro y luz cálida arriba
    p.setCompositionMode(QPainter::CompositionMode_SourceAtop);
    QRadialGradient inner(QPointF(CX, 200), 150);
    inner.setColorAt(0, QColor(0, 0, 0, 80));
    inner.setColorAt(0.5, QColor(0, 0, 0, 25));
    inner.setColorAt(1, QColor(0, 0, 0, 0));
    p.fillRect(QRectF(0, 0, kWidth, kTreeBottom), inner);
    QLinearGradient sun(CX - 130, 40, CX + 130, 300);
    sun.setColorAt(0, QColor(255, 248, 210, 45));
    sun.setColorAt(0.5, QColor(0, 0, 0, 0));
    sun.setColorAt(1, QColor(0, 0, 0, 55));
    p.fillRect(QRectF(0, 0, kWidth, kTreeBottom), sun);
    return cache;
}

void TreeScene::paintGroundSnow(QPainter &p) const
{
    QPainterPath mound;
    mound.moveTo(8, kGroundY + 6);
    mound.cubicTo(30, kGroundY - 12, 110, kGroundY - 9, CX, kGroundY - 8);
    mound.cubicTo(170, kGroundY - 9, 250, kGroundY - 12, 272, kGroundY + 6);
    mound.closeSubpath();
    QLinearGradient g(0, kGroundY - 12, 0, kGroundY + 6);
    g.setColorAt(0, QColor("#ffffff"));
    g.setColorAt(1, QColor("#cfdff0"));
    p.setPen(QPen(QColor(160, 190, 220, 160), 1.0));
    p.setBrush(g);
    p.drawPath(mound);
}

void TreeScene::paintRaccoon(QPainter &p, double t) const
{
    // Mapache de Deepin, la mascota: cabeza ancha con antifaz marrón ribeteado de
    // crema, franja blanca en la cara, camiseta azul de "deepin", zapatillas
    // blancas y cola a rayas. Para la ocasión, con gorro de Santa.
    const QColor fur("#e3ad7c"), furLight("#f7d7b3"), furShade("#c98d5c"), furDark("#a8683f");
    const QColor maskC("#7a4a2c"), maskDark("#5a321c"), rim("#fbe7cf"), white("#fffaf3"), ink("#2a1a12");
    const QColor shirt("#2f7cf6"), shirtDark("#1a56c9");
    const QColor edge(120, 70, 40, 110);   // contorno suave para que se lea a tamaño pequeño
    const double hop = std::abs(std::sin(t * 2.4)) * 1.4;

    p.save();
    p.translate(34, kGroundY);
    p.setPen(Qt::NoPen);

    // Sombra (se encoge un poco al dar saltitos)
    QRadialGradient shg(QPointF(0, 0), 16);
    shg.setColorAt(0, QColor(0, 0, 0, 80));
    shg.setColorAt(1, QColor(0, 0, 0, 0));
    p.setBrush(shg);
    p.drawEllipse(QPointF(0, 0), 16 - hop, 3.2);

    p.translate(0, -hop);

    // ── Cola: esponjosa, con anillos oscuros y la punta oscura ──
    {
        const double sway = std::sin(t * 2.0) * 4.0;
        const QPointF a(-5, -15), b(-24, -13), c(-31 + sway, -30), d(-21 + sway * 1.4, -45);
        auto at = [&](double u) {
            const double v = 1 - u;
            return v * v * v * a + 3 * v * v * u * b + 3 * v * u * u * c + u * u * u * d;
        };
        const int n = 28;
        QVector<QPointF> left, right;
        for (int i = 0; i <= n; ++i) {
            const double u = double(i) / n;
            const QPointF q = at(u);
            const QPointF tg = at(qMin(1.0, u + 0.01)) - at(qMax(0.0, u - 0.01));
            const double len = std::hypot(tg.x(), tg.y());
            const QPointF nrm(-tg.y() / len, tg.x() / len);
            double w = 3.0 + 2.1 * std::sin(M_PI * qMin(1.0, u * 1.1));
            if (u > 0.86)
                w *= std::sqrt(qMax(0.0, (1 - u) / 0.14));
            left << q + nrm * w;
            right.prepend(q - nrm * w);
        }
        QPainterPath tail;
        tail.moveTo(left.first());
        for (const QPointF &q : std::as_const(left))
            tail.lineTo(q);
        for (const QPointF &q : std::as_const(right))
            tail.lineTo(q);
        tail.closeSubpath();

        QLinearGradient tgr(-34, -30, -10, -30);
        tgr.setColorAt(0, furLight);
        tgr.setColorAt(1, furShade);
        p.setBrush(tgr);
        p.drawPath(tail);

        p.save();
        p.setClipPath(tail);
        const double rings[][2] = { { 0.20, 0.31 }, { 0.43, 0.54 }, { 0.65, 0.76 }, { 0.86, 1.01 } };
        for (const auto &r : rings) {
            QPainterPath band;
            band.moveTo(at(r[0]));
            for (int k = 1; k <= 6; ++k)
                band.lineTo(at(r[0] + (qMin(1.0, r[1]) - r[0]) * k / 6.0));
            p.setPen(QPen(r[0] > 0.8 ? maskDark : maskC, 16, Qt::SolidLine, Qt::FlatCap));
            p.setBrush(Qt::NoBrush);
            p.drawPath(band);
        }
        // Brillo a lo largo de la cola
        p.setPen(QPen(QColor(255, 255, 255, 50), 2.2, Qt::SolidLine, Qt::RoundCap));
        QPainterPath gloss;
        gloss.moveTo(at(0.12) + QPointF(1.5, -2));
        for (int k = 1; k <= 10; ++k)
            gloss.lineTo(at(0.12 + 0.7 * k / 10.0) + QPointF(1.6, -1.6));
        p.drawPath(gloss);
        p.restore();
        p.setPen(QPen(edge, 0.6));
        p.setBrush(Qt::NoBrush);
        p.drawPath(tail);
        p.setPen(Qt::NoPen);
    }

    // ── Piernas y zapatillas ──
    for (double sx : { -1.0, 1.0 }) {
        QLinearGradient lg(sx * 5 - 3, 0, sx * 5 + 3, 0);
        lg.setColorAt(0, sx < 0 ? fur : furShade);
        lg.setColorAt(1, sx < 0 ? furShade : fur);
        p.setBrush(lg);
        p.setPen(QPen(edge, 0.5));
        p.drawRoundedRect(QRectF(sx * 5 - 3, -14, 6, 12), 2.6, 2.6);
        p.setPen(Qt::NoPen);
        // Zapatilla: suela gris, cuerpo blanco, punta redondeada y detalle azul
        // (las puntas miran hacia fuera)
        const double cx = sx * 5.8;
        p.setBrush(QColor("#b9c4d2"));
        p.drawRoundedRect(QRectF(cx - 5.2, -2.6, 10.4, 2.8), 1.4, 1.4);
        QPainterPath shoe;
        shoe.moveTo(cx - sx * 4.4, -1.6);
        shoe.lineTo(cx - sx * 4.4, -4.6);
        shoe.quadTo(cx - sx * 4.4, -6.8, cx - sx * 1.4, -6.8);
        shoe.quadTo(cx + sx * 2.4, -6.6, cx + sx * 4.8, -3.0);
        shoe.lineTo(cx + sx * 4.8, -1.6);
        shoe.closeSubpath();
        QLinearGradient zg(0, -6.2, 0, -1.6);
        zg.setColorAt(0, Qt::white);
        zg.setColorAt(1, QColor("#e3e9f1"));
        p.setBrush(zg);
        p.setPen(QPen(QColor(140, 155, 175, 150), 0.5));
        p.drawPath(shoe);
        p.setPen(QPen(shirt, 0.9, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(cx - sx * 2.8, -3.2), QPointF(cx + sx * 1.6, -3.2));
        p.setPen(QPen(QColor(150, 165, 185), 0.45, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(cx - sx * 2.2, -5.6), QPointF(cx - sx * 0.2, -5.0));   // cordones
        p.drawLine(QPointF(cx - sx * 2.0, -4.6), QPointF(cx + sx * 0.2, -4.2));
        p.setPen(Qt::NoPen);
    }

    // ── Barriga (asoma bajo la camiseta) ──
    p.setBrush(fur);
    p.setPen(QPen(edge, 0.5));
    p.drawRoundedRect(QRectF(-10, -20, 20, 10), 4.8, 4.8);
    p.setPen(Qt::NoPen);
    p.setBrush(furLight);
    p.drawEllipse(QPointF(0, -14.5), 5.6, 3.4);

    // ── Brazos ──
    auto arm = [&](double x, double y, double angle) {
        p.save();
        p.translate(x, y);
        p.rotate(angle);
        QLinearGradient ag(0, -3.4, 0, 3.4);
        ag.setColorAt(0, shirt.lighter(110));
        ag.setColorAt(1, shirtDark);
        p.setBrush(ag);
        p.setPen(QPen(shirtDark.darker(120), 0.5));
        p.drawRoundedRect(QRectF(-1, -3.4, 12, 6.8), 3.4, 3.4);
        p.setPen(Qt::NoPen);
        p.setBrush(shirtDark);
        p.drawRoundedRect(QRectF(9.2, -3.4, 1.8, 6.8), 0.9, 0.9);   // puño
        // Mano con deditos
        p.setBrush(fur);
        p.setPen(QPen(edge, 0.5));
        p.drawEllipse(QPointF(13, 0), 3.4, 3.2);
        p.setPen(QPen(furDark, 0.55, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(14.6, -1.2), QPointF(16.0, -1.4));
        p.drawLine(QPointF(14.9, 0.4), QPointF(16.3, 0.4));
        p.setPen(Qt::NoPen);
        p.restore();
    };
    arm(-8, -29, 150);   // el izquierdo, abierto hacia fuera

    // ── Camiseta azul con "deepin" ──
    QPainterPath tee;
    tee.moveTo(-6.5, -35);
    tee.quadTo(0, -32.2, 6.5, -35);
    tee.quadTo(11.5, -34.2, 12, -29);
    tee.lineTo(12.4, -18.5);
    tee.quadTo(12.4, -15.2, 9, -15.2);
    tee.lineTo(-9, -15.2);
    tee.quadTo(-12.4, -15.2, -12.4, -18.5);
    tee.lineTo(-12, -29);
    tee.quadTo(-11.5, -34.2, -6.5, -35);
    tee.closeSubpath();
    QLinearGradient sg(-12, 0, 12, 0);
    sg.setColorAt(0, shirt.lighter(118));
    sg.setColorAt(0.45, shirt);
    sg.setColorAt(1, shirtDark);
    p.setBrush(sg);
    p.drawPath(tee);
    p.save();
    p.setClipPath(tee);
    p.setBrush(shirtDark);
    p.drawRect(QRectF(-13, -17.4, 26, 2.4));                  // dobladillo
    p.setBrush(QColor(10, 30, 80, 70));
    p.drawEllipse(QPointF(0, -34.2), 13, 4.2);                // sombra de la cabeza
    p.restore();
    p.setPen(QPen(shirtDark, 1.1, Qt::SolidLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    QPainterPath collar;
    collar.moveTo(-6.5, -34.7);
    collar.quadTo(0, -31.8, 6.5, -34.7);
    p.drawPath(collar);
    p.setPen(QPen(shirtDark.darker(115), 0.5));
    p.drawPath(tee);
    p.setPen(Qt::NoPen);
    {
        QFont f = QApplication::font();
        f.setPixelSize(48);
        f.setWeight(QFont::DemiBold);
        f.setLetterSpacing(QFont::PercentageSpacing, 96);
        QPainterPath text;
        text.addText(0, 0, f, QStringLiteral("deepin"));
        const QRectF br = text.boundingRect();
        p.save();
        p.translate(0, -24.4);
        const double k = 14.0 / br.width();
        p.scale(k, k);
        p.translate(-br.center());
        p.setBrush(QColor(255, 255, 255, 240));
        p.drawPath(text);
        p.restore();
    }

    // ── Cabeza ──
    p.save();
    p.translate(0, -46);
    p.rotate(std::sin(t * 1.7) * 4);

    // Orejas puntiagudas, blancas por dentro con un mechón
    for (double sx : { -1.0, 1.0 }) {
        QPainterPath e;
        e.moveTo(sx * 7.5, -11);
        e.quadTo(sx * 14.5, -24.5, sx * 19.5, -23.5);
        e.quadTo(sx * 22.5, -14, sx * 19.5, -5.5);
        e.closeSubpath();
        QLinearGradient eg(sx * 10, -22, sx * 19, -8);
        eg.setColorAt(0, fur);
        eg.setColorAt(1, furShade);
        p.setBrush(eg);
        p.setPen(QPen(edge, 0.6));
        p.drawPath(e);
        p.setPen(Qt::NoPen);
        QPainterPath in;
        in.moveTo(sx * 10.8, -11);
        in.quadTo(sx * 15.5, -20, sx * 18.2, -19.8);
        in.quadTo(sx * 19.8, -14, sx * 17.6, -8.5);
        in.closeSubpath();
        QLinearGradient ig(sx * 14, -20, sx * 16, -9);
        ig.setColorAt(0, white);
        ig.setColorAt(1, QColor("#f3d9c8"));
        p.setBrush(ig);
        p.drawPath(in);
        p.setPen(QPen(furShade, 0.6, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(sx * 14.2, -12.5), QPointF(sx * 16.2, -16.5));
        p.setPen(Qt::NoPen);
    }

    // Contorno de la cabeza: ancho, más alto por arriba y con mejillas abultadas
    QPainterPath head;
    head.moveTo(0, -15.5);
    head.cubicTo(14.5, -15.5, 23.5, -9, 23.5, 0);
    head.cubicTo(23.5, 8.5, 15, 12.5, 0, 12.5);
    head.cubicTo(-15, 12.5, -23.5, 8.5, -23.5, 0);
    head.cubicTo(-23.5, -9, -14.5, -15.5, 0, -15.5);
    QRadialGradient hg(QPointF(-6, -9), 32);
    hg.setColorAt(0, furLight);
    hg.setColorAt(0.6, fur);
    hg.setColorAt(1, furShade);
    p.setBrush(hg);
    p.setPen(QPen(edge, 0.7));
    p.drawPath(head);
    p.setPen(Qt::NoPen);

    // Antifaz: dos manchas grandes con relieve, ribeteadas de crema
    for (double sx : { -1.0, 1.0 }) {
        QPainterPath m;
        m.moveTo(sx * 2.2, -8.5);
        m.cubicTo(sx * 9, -13, sx * 20.5, -11, sx * 22, -2);
        m.cubicTo(sx * 23, 6.2, sx * 16, 10.8, sx * 9.5, 9.2);
        m.cubicTo(sx * 4.5, 8.2, sx * 1.6, 3, sx * 2.2, -8.5);
        m.closeSubpath();
        p.setPen(QPen(rim, 2.0));
        QRadialGradient mg(QPointF(sx * 11, -5), 15);
        mg.setColorAt(0, maskC.lighter(125));
        mg.setColorAt(0.7, maskC);
        mg.setColorAt(1, maskDark);
        p.setBrush(mg);
        p.drawPath(m);
    }
    p.setPen(Qt::NoPen);

    // Franja blanca del centro de la cara hasta el hocico
    QPainterPath blaze;
    blaze.moveTo(-2.2, -10.8);
    blaze.quadTo(0, -11.8, 2.2, -10.8);
    blaze.cubicTo(3.2, -4, 4, 0, 8.6, 4);
    blaze.cubicTo(10.2, 9.4, 5, 12.5, 0, 12.5);
    blaze.cubicTo(-5, 12.5, -10.2, 9.4, -8.6, 4);
    blaze.cubicTo(-4, 0, -3.2, -4, -2.2, -10.8);
    QLinearGradient bg(0, -11, 0, 12.5);
    bg.setColorAt(0, white);
    bg.setColorAt(0.75, white);
    bg.setColorAt(1, QColor("#efdcc8"));
    p.setBrush(bg);
    p.drawPath(blaze);

    // Puntos de la frente
    p.setBrush(furDark);
    p.drawEllipse(QPointF(-2.7, -12.9), 1.35, 1.2);
    p.drawEllipse(QPointF(2.7, -12.9), 1.35, 1.2);

    // Ojos grandes y brillantes: miran a un lado y a otro, parpadean y a veces
    // guiña el derecho, como en el fondo de pantalla de Deepin.
    const double cyc = std::fmod(t, 6.0);
    const bool blink = std::fmod(t, 4.3) < 0.13;
    const bool wink = cyc > 4.6 && cyc < 5.5;
    const QPointF look(0.75 * std::sin(t * 0.55), 0.25 * std::sin(t * 0.9));
    for (double sx : { -1.0, 1.0 }) {
        const QPointF e(sx * 10.2, -1.6);
        if (blink || (wink && sx > 0)) {
            QPainterPath lid;
            lid.moveTo(e + QPointF(-3.4, 0.7));
            lid.quadTo(e + QPointF(0, -2.8), e + QPointF(3.4, 0.7));
            p.setPen(QPen(ink, 1.3, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            p.drawPath(lid);
            p.drawLine(e + QPointF(sx * 2.8, -0.6), e + QPointF(sx * 4.3, -1.9));
            p.drawLine(e + QPointF(sx * 1.4, -1.5), e + QPointF(sx * 2.2, -3.0));
            p.setPen(Qt::NoPen);
        } else {
            p.setBrush(white);
            p.drawEllipse(e, 4.1, 4.3);
            const QPointF ic = e + look + QPointF(0, 0.3);
            QRadialGradient irg(ic + QPointF(0, 1.2), 3.4);
            irg.setColorAt(0, QColor("#b06a3b"));
            irg.setColorAt(1, QColor("#4a2512"));
            p.setBrush(irg);
            p.drawEllipse(ic, 3.0, 3.2);
            p.setBrush(ink);
            p.drawEllipse(ic + QPointF(0, 0.2), 1.6, 1.8);
            p.setBrush(Qt::white);
            p.drawEllipse(ic + QPointF(-1.0, -1.1), 1.15, 1.0);
            p.drawEllipse(ic + QPointF(1.0, 1.3), 0.5, 0.5);
            // Párpado superior
            p.setPen(QPen(QColor(60, 30, 15, 150), 0.6));
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRectF(e.x() - 4.1, e.y() - 4.3, 8.2, 8.6), 25 * 16, 130 * 16);
            p.setPen(Qt::NoPen);
        }
    }

    // Nariz brillante
    QPainterPath nose;
    nose.moveTo(-3.1, 2.6);
    nose.cubicTo(-3.1, 1.1, 3.1, 1.1, 3.1, 2.6);
    nose.cubicTo(3.1, 4.5, 1, 5.5, 0, 5.5);
    nose.cubicTo(-1, 5.5, -3.1, 4.5, -3.1, 2.6);
    QLinearGradient ng(0, 1.2, 0, 5.5);
    ng.setColorAt(0, QColor("#4a3428"));
    ng.setColorAt(1, ink);
    p.setBrush(ng);
    p.drawPath(nose);
    p.setBrush(QColor(255, 255, 255, 180));
    p.drawEllipse(QPointF(-1.0, 2.4), 1.0, 0.55);

    // Boca abierta y sonriente con lengua
    QPainterPath mouth;
    mouth.moveTo(-3.6, 7);
    mouth.quadTo(0, 6.1, 3.6, 7);
    mouth.cubicTo(3.2, 10.8, -3.2, 10.8, -3.6, 7);
    p.setBrush(QColor("#7a1f1f"));
    p.drawPath(mouth);
    p.save();
    p.setClipPath(mouth);
    p.setBrush(QColor("#ff6f6f"));
    p.drawEllipse(QPointF(0.4, 10.2), 2.7, 2.2);
    p.setBrush(Qt::white);
    p.drawRoundedRect(QRectF(-1.6, 6.2, 3.2, 1.3), 0.5, 0.5);   // dientecitos
    p.restore();
    p.setPen(QPen(ink, 0.7, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(0, 5.3), QPointF(0, 6.6));
    p.setPen(Qt::NoPen);

    // Gorro de Santa, ladeado entre las orejas, con borde de peluche
    p.save();
    p.translate(0, -13.8);
    p.rotate(-8 + std::sin(t * 1.7 + 0.6) * 1.5);
    QPainterPath hat;
    hat.moveTo(-10, 0);
    hat.cubicTo(-7, -13, 6, -19.5, 17.5, -12);
    hat.cubicTo(11, -10, 9, -5, 10.5, 0);
    hat.closeSubpath();
    QLinearGradient rg(-10, -16, 10, 0);
    rg.setColorAt(0, QColor("#f2635f"));
    rg.setColorAt(1, QColor("#b71c1c"));
    p.setBrush(rg);
    p.setPen(QPen(QColor(120, 15, 15, 140), 0.5));
    p.drawPath(hat);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 60));
    QPainterPath fold;
    fold.moveTo(-5, -4);
    fold.quadTo(-2, -12, 6, -14.5);
    fold.quadTo(-1, -10, -2.5, -3);
    fold.closeSubpath();
    p.drawPath(fold);
    QPainterPath brim;
    brim.setFillRule(Qt::WindingFill);
    brim.addRoundedRect(QRectF(-12.2, -2.7, 24.4, 5.4), 2.7, 2.7);
    for (int i = 0; i < 9; ++i) {
        brim.addEllipse(QPointF(-10.4 + i * 2.6, -2.3), 1.6, 1.4);
        brim.addEllipse(QPointF(-9.1 + i * 2.6, 2.3), 1.6, 1.4);
    }
    QLinearGradient brg(0, -4, 0, 4);
    brg.setColorAt(0, Qt::white);
    brg.setColorAt(1, QColor("#dbe5ef"));
    p.setBrush(brg);
    p.drawPath(brim.simplified());
    QRadialGradient pg(QPointF(16.8, -13), 3.6);
    pg.setColorAt(0, Qt::white);
    pg.setColorAt(1, QColor("#d3dee9"));
    p.setBrush(pg);
    p.drawEllipse(QPointF(17.8, -12), 3.3, 3.3);
    p.restore();
    p.restore();

    // El brazo derecho saluda por delante, junto a la cara
    arm(8, -29, -30 + 18 * std::sin(t * 4.0));

    p.restore();
}

void TreeScene::paintTree(QPainter &p) const
{
    const QColor base = m_s.treeColor;
    const QVector<Tier> &tiers = tiersFor(m_s.treeModel);
    const bool snowy = m_s.branchSnow;
    const bool deepin = m_s.treeModel == TreeSettings::ModeloDeepin;
    for (int i = tiers.size() - 1; i >= 0; --i) {
        const Tier &t = tiers[i];
        const QPainterPath path = tierPath(t);

        QLinearGradient g(CX - t.half, 0, CX + t.half, 0);
        g.setColorAt(0.0, base.darker(175));
        g.setColorAt(0.35, base.lighter(128));
        g.setColorAt(0.6, base);
        g.setColorAt(1.0, base.darker(200));
        p.setPen(QPen(base.darker(240), 1.0));
        p.setBrush(g);
        p.drawPath(path);

        // Textura: filas de "ramitas" dentro del piso
        p.save();
        p.setClipPath(path);
        // En el modelo Deepin las ramitas son "olas" claras, como el remolino del logo.
        p.setPen(deepin ? QPen(QColor(255, 255, 255, 80), 1.8, Qt::SolidLine, Qt::RoundCap)
                        : QPen(withAlpha(base.darker(200), 0.55), 1.6, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        const double h = t.bottom - t.top;
        for (double frac : { 0.42, 0.72 }) {
            const double y = t.top + h * frac;
            const double hw = halfWidthAt(t, frac) + 4;
            const int n = qMax(2, int(hw / 14));
            const double w = 2 * hw / n;
            QPainterPath row;
            row.moveTo(CX - hw, y);
            for (int k = 0; k < n; ++k) {
                const double x0 = CX - hw + k * w;
                row.quadTo(x0 + w / 2, y + 7, x0 + w, y);
            }
            p.drawPath(row);
        }
        // Brillo superior
        QLinearGradient shine(0, t.top, 0, t.bottom);
        shine.setColorAt(0, QColor(255, 255, 255, 40));
        shine.setColorAt(0.5, QColor(255, 255, 255, 0));
        p.fillPath(path, shine);

        if (snowy) {
            // Nieve en la punta del piso y sobre la ladera izquierda
            QPainterPath cap;
            cap.moveTo(CX - 60, t.top - 4);
            cap.lineTo(CX + 60, t.top - 4);
            for (int k = 0; k <= 12; ++k) {
                const double x = CX + 60 - k * 10.0;
                cap.lineTo(x, t.top + 13 + 2.5 * std::sin(k * 1.7));
            }
            cap.closeSubpath();
            p.fillPath(cap, QColor(255, 255, 255, 235));
            QPainterPath slope;
            slope.moveTo(CX, t.top);
            slope.quadTo(CX - t.half * 0.45, t.top + h * 0.55, CX - t.half, t.bottom);
            p.setPen(QPen(QColor(255, 255, 255, 200), 3.5, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            p.drawPath(slope);
        }
        p.restore();

        if (snowy) {
            // Borde de nieve en los festones, con su sombra azulada y algunas gotas
            const QPainterPath band = scallopPath(t);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(150, 185, 225, 170), 7, Qt::SolidLine, Qt::RoundCap));
            p.drawPath(band.translated(0, 1.8));
            p.setPen(QPen(QColor(255, 255, 255), 5.5, Qt::SolidLine, Qt::RoundCap));
            p.drawPath(band);
            p.setPen(Qt::NoPen);
            p.setBrush(Qt::white);
            const int n = 4 + int(t.half / 32.0);
            const double w = 2.0 * t.half / n;
            for (int k = 0; k < n; k += 2)
                p.drawEllipse(QPointF(CX - t.half + k * w + w / 2, t.bottom + 8.5), 2.0, 3.2);
        }
    }
}

void TreeScene::paintGarland(QPainter &p, double t) const
{
    p.setPen(Qt::NoPen);
    const QVector<Tier> &tiers = tiersFor(m_s.treeModel);
    const QColor bead = m_s.garlandColor;
    for (int i = 0; i < tiers.size(); ++i) {
        const Tier &tr = tiers[i];
        const double h = tr.bottom - tr.top;
        const double fa = 0.38, fb = 0.82;
        const QPointF a(CX - halfWidthAt(tr, fa), tr.top + h * fa);
        const QPointF b(CX + halfWidthAt(tr, fb), tr.top + h * fb);
        const QPointF c((a.x() + b.x()) / 2, (a.y() + b.y()) / 2 + 20);
        const int steps = int(QLineF(a, b).length() / 5.0);
        for (int k = 0; k <= steps; ++k) {
            const double u = double(k) / steps;
            const QPointF pt = (1 - u) * (1 - u) * a + 2 * (1 - u) * u * c + u * u * b;
            const double shimmer = m_iconMode ? 1.0 : 0.6 + 0.4 * std::sin(t * 4 + k * 0.7 + i);
            p.setBrush(withAlpha(bead, 0.55 + 0.45 * shimmer));
            p.drawEllipse(pt, 1.7, 1.7);
        }
    }
}

void TreeScene::drawOrnament(QPainter &p, const QPointF &c, double r, OrnamentKind kind, int colorIdx) const
{
    static const QColor kBalls[kClassicColors] = { QColor("#d32f2f"), QColor("#ffc107"), QColor("#1e88e5"),
                                                   QColor("#cfd8dc"), QColor("#8e24aa"), QColor("#f06292") };
    QPainterPath circle;
    circle.addEllipse(c, r, r);

    if (kind == Clasica) {
        QColor col = kBalls[colorIdx % int(std::size(kBalls))];
        if (!m_s.ornamentMulticolor) {
            // Un solo color, con pequeñas variaciones de tono para que no se vea plano.
            col = m_s.ornamentColor;
            col = (colorIdx % 3 == 0) ? col.lighter(118) : (colorIdx % 3 == 1 ? col.darker(112) : col);
        }
        QRadialGradient g(c - QPointF(r * 0.35, r * 0.4), r * 1.4);
        g.setColorAt(0, col.lighter(170));
        g.setColorAt(0.45, col);
        g.setColorAt(1, col.darker(200));
        p.setPen(QPen(col.darker(230), 0.6));
        p.setBrush(g);
        p.drawPath(circle);
    } else {
        const QImage &img = kind == Logo ? deepinLogo() : (kind == Mapache ? raccoonFace() : m_customImage);
        // El logo ya es redondo (con borde blanco): se dibuja un poco más grande para
        // que su círculo coincida con la bola. Las fotos se recortan en círculo.
        const double k = kind == Logo ? 1.06 : 1.0;
        p.save();
        p.setClipPath(circle);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if (kind != Logo)
            p.fillPath(circle, Qt::white);
        p.drawImage(QRectF(c.x() - r * k, c.y() - r * k, 2 * r * k, 2 * r * k), img);
        // Volumen: sombra hacia el borde inferior derecho
        QRadialGradient shade(c - QPointF(r * 0.3, r * 0.35), r * 1.5);
        shade.setColorAt(0.0, QColor(255, 255, 255, 0));
        shade.setColorAt(0.6, QColor(0, 0, 0, 0));
        shade.setColorAt(1.0, QColor(0, 0, 0, 120));
        p.fillPath(circle, shade);
        p.restore();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#e0b84f"), qMax(0.8, r * 0.09)));
        p.drawPath(circle);
    }

    // Brillo
    QRadialGradient gloss(c - QPointF(r * 0.38, r * 0.45), r * 0.55);
    gloss.setColorAt(0, QColor(255, 255, 255, 200));
    gloss.setColorAt(1, QColor(255, 255, 255, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(gloss);
    p.drawEllipse(c - QPointF(r * 0.38, r * 0.45), r * 0.55, r * 0.55);

    // Gancho dorado
    const QRectF cap(c.x() - r * 0.28, c.y() - r - r * 0.22, r * 0.56, r * 0.34);
    QLinearGradient cg(cap.topLeft(), cap.topRight());
    cg.setColorAt(0, QColor("#a07a1c"));
    cg.setColorAt(0.45, QColor("#ffe082"));
    cg.setColorAt(1, QColor("#8d6e1a"));
    p.setBrush(cg);
    p.drawRoundedRect(cap, 1, 1);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#9e9e9e"), qMax(0.6, r * 0.08)));
    p.drawEllipse(QPointF(c.x(), cap.top() - r * 0.12), r * 0.14, r * 0.14);
}

void TreeScene::paintOrnaments(QPainter &p) const
{
    const double sizeK = m_s.ornamentSize / 100.0;
    const int n = visibleOrnaments();
    for (int i = 0; i < n; ++i) {
        const Ornament &o = m_ornaments[i];
        const OrnamentKind kind = ornamentKind(i);
        // Las bolas con imagen son un poco más grandes para que se distinga el dibujo.
        const double r = o.radius * sizeK * (kind == Clasica ? 1.0 : 1.45);
        drawOrnament(p, o.pos, r, kind, o.colorIdx);
    }
}

void TreeScene::paintLights(QPainter &p, double t) const
{
    const QVector<QColor> pal = lightPalette();
    const double sf = m_s.blinkSpeed * 0.55;
    p.setPen(Qt::NoPen);
    const bool useSprites = !m_iconMode && !m_pixelPass;
    const double spriteScale = useSprites
            ? std::hypot(p.transform().m11(), p.transform().m12())
                    * (p.device() ? p.device()->devicePixelRatioF() : 1.0)
            : 1.0;
    for (const Light &l : m_lights) {
        const QColor c = pal[l.colorIdx % pal.size()];
        double b = 0.0;
        if (m_iconMode)
            b = 1.0;
        else if (m_s.lightsOn)
            b = 0.2 + 0.8 * (0.5 + 0.5 * std::sin(t * sf * l.rate + l.phase));

        if (b > 0.05) {
            const double gr = 11.0;
            if (useSprites) {
                // El halo ya dibujado; el brillo de la luz es su opacidad
                const QImage &spr = glowSprite(c, spriteScale);
                const double half = spr.width() / spriteScale / 2;
                p.setOpacity(b);
                p.drawImage(QRectF(l.pos.x() - half, l.pos.y() - half, 2 * half, 2 * half), spr);
                p.setOpacity(1.0);
            } else {
                QRadialGradient g(l.pos, gr);
                g.setColorAt(0, withAlpha(c, 0.75 * b));
                g.setColorAt(0.4, withAlpha(c, 0.25 * b));
                g.setColorAt(1, withAlpha(c, 0));
                p.setBrush(g);
                p.drawEllipse(l.pos, gr, gr);
            }
        }
        p.setBrush(m_s.lightsOn || m_iconMode ? mix(c.darker(260), c.lighter(115), b) : c.darker(280));
        const double core = m_pixelPass ? 4.5 : 2.6;   // en pixel art, un "píxel" de luz
        p.drawEllipse(l.pos, core, core);
        if (b > 0.6 && !m_pixelPass) {
            p.setBrush(QColor(255, 255, 255, int(255 * (b - 0.6) / 0.4)));
            p.drawEllipse(l.pos, 1.1, 1.1);
        }
    }
}

void TreeScene::paintStar(QPainter &p, double t) const
{
    const QPointF c(CX, 38);
    const double R = 22, r = 9.5;
    const double pulse = m_iconMode ? 1.0 : 0.5 + 0.5 * std::sin(t * 2.2);
    const QColor sc = m_s.starColor;

    p.setPen(Qt::NoPen);
    if (!m_iconMode) {
        const double gr = 44 + 8 * pulse;
        QRadialGradient glow(c, gr);
        glow.setColorAt(0, withAlpha(sc, 0.45 + 0.25 * pulse));
        glow.setColorAt(0.35, withAlpha(sc, 0.15));
        glow.setColorAt(1, withAlpha(sc, 0));
        p.setBrush(glow);
        p.drawEllipse(c, gr, gr);

        p.save();
        p.translate(c);
        p.rotate(t * 18);
        for (int i = 0; i < 12; ++i) {
            const double len = (i % 2 ? 30 : 40) + 6 * pulse;
            QLinearGradient rg(0, -R, 0, -len);
            rg.setColorAt(0, withAlpha(sc.lighter(140), 0.7));
            rg.setColorAt(1, withAlpha(sc, 0));
            p.setPen(QPen(QBrush(rg), 1.4, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(0, -R + 2), QPointF(0, -len));
            p.rotate(30);
        }
        p.restore();
    }

    if (m_s.topper == TreeSettings::PuntaLogoDeepin) {
        // Logo de Deepin en la punta, con un anillo brillante
        const double lr = 19.0;
        p.setPen(Qt::NoPen);
        p.setBrush(withAlpha(sc.lighter(150), 0.6 + 0.3 * pulse));
        p.drawEllipse(c, lr + 2.5, lr + 2.5);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(QRectF(c.x() - lr * 1.06, c.y() - lr * 1.06, 2 * lr * 1.06, 2 * lr * 1.06), deepinLogo());
        QRadialGradient gloss(c - QPointF(lr * 0.4, lr * 0.45), lr * 0.6);
        gloss.setColorAt(0, QColor(255, 255, 255, 170));
        gloss.setColorAt(1, QColor(255, 255, 255, 0));
        p.setBrush(gloss);
        p.drawEllipse(c - QPointF(lr * 0.4, lr * 0.45), lr * 0.6, lr * 0.6);
        return;
    }

    QPainterPath star;
    if (kingsDecor()) {
        // Estrella de Belén: cuatro rayos largos y cuatro cortos
        for (int i = 0; i < 16; ++i) {
            const double ang = qDegreesToRadians(-90.0 + i * 22.5);
            const double rad = (i % 2) ? 6.0 : (i % 4 == 0 ? R + 6 : R * 0.62);
            const QPointF pt = c + QPointF(std::cos(ang) * rad, std::sin(ang) * rad);
            if (i == 0)
                star.moveTo(pt);
            else
                star.lineTo(pt);
        }
    } else {
        for (int i = 0; i < 10; ++i) {
            const double ang = qDegreesToRadians(-90.0 + i * 36.0);
            const double rad = (i % 2) ? r : R;
            const QPointF pt = c + QPointF(std::cos(ang) * rad, std::sin(ang) * rad);
            if (i == 0)
                star.moveTo(pt);
            else
                star.lineTo(pt);
        }
    }
    star.closeSubpath();
    QRadialGradient fill(c - QPointF(4, 6), R * 1.3);
    fill.setColorAt(0, QColor(255, 255, 255));
    fill.setColorAt(0.25, sc.lighter(140));
    fill.setColorAt(1, sc.darker(140));
    p.setPen(QPen(sc.darker(180), 1.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(fill);
    p.drawPath(star);
}

void TreeScene::paintGifts(QPainter &p) const
{
    for (int i = 0; i < kGiftCount; ++i)
        drawGift(p, i, true, true);
}

// Un regalo: la caja (body) y la tapa con el lazo (lid), que pueden ir por separado.
void TreeScene::drawGift(QPainter &p, int index, bool body, bool lid) const
{
    QColor box, ribbon;
    if (m_s.giftsMulticolor) {
        static const QColor boxes[] = { QColor("#1e88e5"), QColor("#d32f2f"), QColor("#fbc02d"), QColor("#8e24aa") };
        static const QColor ribbons[] = { QColor("#ffffff"), QColor("#ffd54f"), QColor("#c62828"), QColor("#e0e0e0") };
        box = boxes[index];
        ribbon = ribbons[index];
    } else {
        // Un solo color con distintos tonos y cintas doradas / blancas
        const QColor c = m_s.giftColor;
        const QColor boxes[] = { c.lighter(125), c, c.darker(115), c.lighter(140) };
        static const QColor ribbons[] = { QColor("#ffffff"), QColor("#ffd54f"), QColor("#fff3e0"), QColor("#ffd54f") };
        box = boxes[index];
        ribbon = ribbons[index];
    }
    const QRectF r = kGiftBoxes[index];
    const QRectF lr = giftLid(r);
    const double rw = qMax(3.0, r.width() * 0.14);

    if (body) {
        QLinearGradient g(r.topLeft(), r.bottomRight());
        g.setColorAt(0, box.lighter(135));
        g.setColorAt(1, box.darker(140));
        p.setPen(QPen(box.darker(200), 0.8));
        p.setBrush(g);
        p.drawRoundedRect(r, 2, 2);
        if (!lid) {   // abierto: se ve el interior oscuro
            p.setPen(Qt::NoPen);
            p.setBrush(box.darker(260));
            p.drawRoundedRect(QRectF(r.left() + 1.5, r.top() + 0.5, r.width() - 3, 3.5), 1, 1);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(ribbon);
        p.drawRect(QRectF(r.center().x() - rw / 2, r.top(), rw, r.height()));
    }
    if (!lid)
        return;
    p.setPen(QPen(box.darker(200), 0.8));
    p.setBrush(box.lighter(112));
    p.drawRoundedRect(lr, 2, 2);
    p.setPen(Qt::NoPen);
    p.setBrush(ribbon);
    p.drawRect(QRectF(r.center().x() - rw / 2, lr.top(), rw, lr.height()));
    p.drawRect(QRectF(lr.left(), lr.center().y() - rw / 2.5, lr.width(), rw / 1.25));

    const QPointF k(r.center().x(), r.top());
    p.setPen(QPen(ribbon.darker(160), 0.8));
    p.setBrush(ribbon.lighter(110));
    p.save();
    p.translate(k);
    p.rotate(-25);
    p.drawEllipse(QRectF(-rw * 2.2, -rw * 0.8, rw * 2.2, rw * 1.6));
    p.rotate(50);
    p.drawEllipse(QRectF(0, -rw * 0.8, rw * 2.2, rw * 1.6));
    p.restore();
    p.setBrush(ribbon.darker(115));
    p.drawEllipse(k, rw * 0.55, rw * 0.55);
}

void TreeScene::paintOpenGift(QPainter &p) const
{
    // Confeti (sigue cayendo aunque el regalo ya se haya cerrado)
    p.setPen(Qt::NoPen);
    for (const Confetti &c : m_confetti) {
        p.save();
        p.translate(c.pos);
        p.rotate(c.angle);
        p.setOpacity(qBound(0.0, c.life / 0.6, 1.0));
        p.setBrush(c.color);
        // Girando en 3D: el papelito se ve más ancho o más angosto
        const double w = 4.2 * std::abs(std::cos(qDegreesToRadians(c.angle * 1.7)));
        p.drawRect(QRectF(-w / 2, -1.4, qMax(0.8, w), 2.8));
        p.restore();
    }
    p.setOpacity(1.0);
    if (m_openGift < 0)
        return;

    const QRectF box = kGiftBoxes[m_openGift];
    const double t = m_giftT;

    // La tapa salta, gira un poco y vuelve a caer en su sitio
    const double up = qMax(0.0, 150.0 * t - 0.5 * 260.0 * t * t);   // en el suelo otra vez a los ~1,15 s
    const double tilt = up > 0 ? 18.0 * std::sin(t * 9.0) * qMin(1.0, up / 20.0) : 0.0;

    // Sorpresas que salen de la caja (antes de la tapa, para que la tapa quede delante)
    const QPointF top(box.center().x(), box.top());
    if (m_surprise == SorpresaMapache && t > 0.1) {
        // El mapache se asoma, saluda y vuelve a meterse
        const double k = t < 0.5 ? (t - 0.1) / 0.4 : t < 2.0 ? 1.0 : qMax(0.0, 1.0 - (t - 2.0) / 0.5);
        const double ease = 1 - std::pow(1 - qBound(0.0, k, 1.0), 3);
        const double r = 13;
        const QPointF c(top.x(), top.y() + r + 2 - ease * (2 * r + 6) + 2 * std::sin(t * 10) * (k >= 1 ? 1 : 0));
        p.save();
        p.setClipRect(QRectF(0, 0, kWidth, box.top() + 1));
        QPainterPath circle;
        circle.addEllipse(c, r, r);
        p.setClipPath(circle, Qt::IntersectClip);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.fillPath(circle, Qt::white);
        p.drawImage(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), raccoonFace());
        p.restore();
        p.save();
        p.setClipRect(QRectF(0, 0, kWidth, box.top() + 1));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#e0b84f"), 1.4));
        p.drawEllipse(c, r, r);
        p.restore();
    }

    p.save();
    const QRectF lid = giftLid(box);
    p.translate(box.center().x(), lid.center().y() - up);
    p.rotate(tilt);
    p.translate(-box.center().x(), -lid.center().y());
    drawGift(p, m_openGift, false, true);
    p.restore();

    if (m_surprise == SorpresaMensaje && t > 0.15) {
        const double k = (t - 0.15) / (kGiftAnim - 0.15);
        const double alpha = k < 0.15 ? k / 0.15 : k > 0.75 ? qMax(0.0, (1 - k) / 0.25) : 1.0;
        QFont f = QApplication::font();
        f.setPixelSize(15);
        f.setBold(true);
        p.save();
        p.setOpacity(alpha);
        const double x = qBound(70.0, top.x(), kWidth - 70.0);
        drawOutlinedText(p, m_greeting, f, QPointF(x, top.y() - 26 - 40 * k), kWidth - 20,
                         QColor("#ffd54f"), QColor(60, 20, 0, 200), 3.0);
        p.restore();
    }
}

// Calendario de adviento: la bola de hoy brilla un poco
void TreeScene::paintAdventGlint(QPainter &p, double t) const
{
    if (!m_s.adventCalendar || m_iconMode || m_pixelPass || m_s.treeModel == TreeSettings::ModeloEspiral)
        return;
    const int day = Season::adventDay(m_now.date());
    const int n = visibleOrnaments();
    if (day < 1 || day > 24 || n <= 0)
        return;
    // La nueva de hoy es la última que apareció
    const Ornament &o = m_ornaments[n - 1];
    const double r = o.radius * m_s.ornamentSize / 100.0 * (ornamentKind(n - 1) == Clasica ? 1.0 : 1.45);
    const double pulse = 0.5 + 0.5 * std::sin(t * 3.0);
    const QPointF c = o.pos + QPointF(r * 0.55, -r * 0.6);
    const double L = 3.5 + 3.5 * pulse;
    p.save();
    p.setPen(QPen(QColor(255, 255, 255, int(150 + 100 * pulse)), 1.1, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(c - QPointF(L, 0), c + QPointF(L, 0));
    p.drawLine(c - QPointF(0, L), c + QPointF(0, L));
    p.setPen(QPen(QColor(255, 255, 255, int(90 * pulse)), 0.9, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(c - QPointF(L, L) * 0.5, c + QPointF(L, L) * 0.5);
    p.drawLine(c - QPointF(L, -L) * 0.5, c + QPointF(L, -L) * 0.5);
    p.restore();
}

// Las tres coronas de los Reyes Magos al pie del árbol
void TreeScene::paintCrowns(QPainter &p) const
{
    auto crown = [&p](const QPointF &base, double w, const QColor &metal, const QColor &gem) {
        const double h = w * 0.72;
        QPainterPath c;
        c.moveTo(base.x() - w / 2, base.y());
        c.lineTo(base.x() - w / 2, base.y() - h * 0.55);
        // Cinco puntas
        const int n = 5;
        for (int i = 0; i < n; ++i) {
            const double x0 = base.x() - w / 2 + w * i / n;
            const double tip = (i % 2 == 0) ? h : h * 0.78;
            c.lineTo(x0 + w / (2.0 * n), base.y() - tip);
            c.lineTo(x0 + w / n, base.y() - h * 0.55);
        }
        c.lineTo(base.x() + w / 2, base.y());
        c.closeSubpath();
        QLinearGradient g(base.x() - w / 2, 0, base.x() + w / 2, 0);
        g.setColorAt(0, metal.darker(150));
        g.setColorAt(0.4, metal.lighter(140));
        g.setColorAt(1, metal.darker(170));
        p.setPen(QPen(metal.darker(220), 0.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(g);
        p.drawPath(c);
        // Banda con piedras
        const QRectF band(base.x() - w / 2, base.y() - h * 0.3, w, h * 0.22);
        p.setBrush(metal.darker(125));
        p.drawRect(band);
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 3; ++i) {
            const QPointF gc(base.x() - w * 0.3 + w * 0.3 * i, band.center().y());
            p.setBrush(i == 1 ? gem : gem.lighter(130));
            p.drawEllipse(gc, w * 0.07, w * 0.07);
        }
        // Perlas en las puntas
        p.setBrush(QColor("#fff8e1"));
        for (int i = 0; i < n; i += 2) {
            const double x = base.x() - w / 2 + w * i / n + w / (2.0 * n);
            p.drawEllipse(QPointF(x, base.y() - h - 1.2), 1.5, 1.5);
        }
    };
    crown(QPointF(28, kGroundY + 1), 26, QColor("#f2c230"), QColor("#d32f2f"));      // Melchor: oro
    crown(QPointF(CX, kGroundY + 3), 22, QColor("#cfd8dc"), QColor("#1e88e5"));      // Gaspar: plata
    crown(QPointF(253, kGroundY + 1), 24, QColor("#e0a370"), QColor("#43a047"));     // Baltasar: cobre
}

// Estrella de Belén: una cola dorada que cruza el cielo
void TreeScene::paintBethlehemTail(QPainter &p, double t) const
{
    const QPointF c(CX, 38);
    const QPointF end(CX - 128, 10);
    const QPointF dir = (end - c) / QLineF(c, end).length();
    const QPointF nrm(-dir.y(), dir.x());
    QPainterPath tail;
    tail.moveTo(c + nrm * 9);
    tail.quadTo((c + end) / 2 + nrm * 7, end);
    tail.quadTo((c + end) / 2 - nrm * 5, c - nrm * 9);
    tail.closeSubpath();
    QLinearGradient g(c, end);
    g.setColorAt(0, QColor(255, 236, 150, 220));
    g.setColorAt(0.5, QColor(255, 214, 90, 90));
    g.setColorAt(1, QColor(255, 214, 90, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawPath(tail);
    // Polvo de estrellas en la cola
    for (int i = 0; i < 9; ++i) {
        const double u = (i + 0.5) / 9.0;
        const double tw = m_iconMode ? 1.0 : 0.5 + 0.5 * std::sin(t * 4.0 + i * 1.9);
        const QPointF pt = c + (end - c) * u + nrm * (std::sin(i * 2.3) * 5 * (1 - u));
        p.setBrush(QColor(255, 250, 220, int(220 * (1 - u) * tw)));
        p.drawEllipse(pt, 1.3 * (1 - u * 0.5), 1.3 * (1 - u * 0.5));
    }
}

void TreeScene::paintSnow(QPainter &p, bool front) const
{
    p.setPen(Qt::NoPen);
    for (const Flake &f : m_flakes) {
        if (f.front != front)
            continue;
        p.setBrush(QColor(255, 255, 255, front ? 225 : 140));
        p.drawEllipse(f.pos, f.radius, f.radius);
    }
}

void TreeScene::paintSparks(QPainter &p) const
{
    p.setPen(Qt::NoPen);
    for (const Spark &s : m_sparks) {
        const double a = qBound(0.0, s.life, 1.0);
        if (s.snow) {   // nieve que se cae de las ramas al sacudir el árbol
            p.setBrush(QColor(255, 255, 255, int(235 * a)));
            p.drawEllipse(s.pos, 1.6, 1.6);
            continue;
        }
        const double rad = 2.0 + 3.0 * a;
        QRadialGradient g(s.pos, rad * 2);
        g.setColorAt(0, withAlpha(QColor(255, 255, 255), a));
        g.setColorAt(0.3, withAlpha(s.color, a));
        g.setColorAt(1, withAlpha(s.color, 0));
        p.setBrush(g);
        p.drawEllipse(s.pos, rad * 2, rad * 2);
    }
}

void TreeScene::paintTexts(QPainter &p) const
{
    // El contorno de las letras es lo más caro de la escena: se guarda en una capa
    // que solo se rehace si cambia el texto (la cuenta regresiva, una vez al día).
    if (m_s.message.trimmed().isEmpty() && !m_s.showCountdown)
        return;
    const QString countdown = m_s.showCountdown ? Season::countdownText(m_now) : QString();
    drawLayer(p, LayerTexts, countdown, [&](QPainter &p) {
    double y = kTreeBottom;
    const QString msg = m_s.message.trimmed();
    if (!msg.isEmpty()) {
        QFont f(QStringLiteral("Noto Serif"));
        f.setPixelSize(27);
        f.setBold(true);
        f.setItalic(true);
        drawOutlinedText(p, msg, f, QPointF(CX, y + 19), kWidth - 14,
                         m_s.textColor, QColor(255, 255, 255, 235), 5.0);
        y += 38;
    }
    if (m_s.showCountdown) {
        QFont f = QApplication::font();
        f.setPixelSize(14);
        f.setBold(true);
        drawOutlinedText(p, countdown, f, QPointF(CX, y + 12), kWidth - 14,
                         QColor(255, 255, 255), QColor(0, 0, 0, 170), 3.5);
    }
    });
}

QPixmap TreeScene::renderIcon(const TreeSettings &s, int size)
{
    TreeScene scene;
    scene.m_iconMode = true;
    scene.setSettings(s);

    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    const double sc = size / 330.0;
    p.translate(size / 2.0, 0);
    p.scale(sc, sc);
    p.translate(-CX, -12);
    scene.paint(p, 0.0);
    return pm;
}

void TreeScene::renderStill(QPainter &p, const TreeSettings &s, const QDateTime &when)
{
    TreeScene scene;
    scene.m_now = when;
    scene.setSettings(s);
    scene.m_now = when;
    scene.m_nowAt = 1e9;
    scene.paint(p, 2.0);
}

// ───────────────────────────── TreeWidget ─────────────────────────────

TreeWidget::TreeWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_NoSystemBackground);
    setAutoFillBackground(false);
    setWindowTitle(tr("Arbolito de Navidad"));
    setCursor(Qt::PointingHandCursor);

    m_timer.setInterval(33);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &TreeWidget::tick);
    m_clock.start();
}

void TreeWidget::applySettings(const TreeSettings &s)
{
    const TreeSettings old = m_scene.settings();
    m_scene.setSettings(s);
    setWindowOpacity(s.opacity / 100.0);

    if (!m_initialized || old.alwaysOnTop != s.alwaysOnTop)
        updateWindowFlags();
    updateGeometryFromSettings(m_initialized);

    if (!m_initialized) {
        QPoint pos = s.position;
        const QScreen *scr = QGuiApplication::screenAt(pos);
        if (pos.x() < 0 || !scr) {
            const QRect ag = QGuiApplication::primaryScreen()->availableGeometry();
            pos = QPoint(ag.right() - width() - 40, ag.bottom() - height() - 20);
        }
        move(pos);
        m_initialized = true;
    }
    update();
}

void TreeWidget::updateWindowFlags()
{
    const bool wasVisible = isVisible();
    Qt::WindowFlags f = Qt::FramelessWindowHint | Qt::Tool | Qt::NoDropShadowWindowHint;
    if (settings().alwaysOnTop)
        f |= Qt::WindowStaysOnTopHint;
    setWindowFlags(f);
    if (wasVisible)
        show();
}

void TreeWidget::updateGeometryFromSettings(bool keepBottomCenter)
{
    const double sc = scaleFactor();
    const QSize ns(qRound(TreeScene::kWidth * sc), qRound(m_scene.baseHeight() * sc));
    if (ns == size() && minimumSize() == ns)
        return;
    const bool anchor = keepBottomCenter && isVisible();
    const QPoint bottomCenter(x() + width() / 2, y() + height());
    setFixedSize(ns);
    if (anchor)
        move(bottomCenter.x() - ns.width() / 2, bottomCenter.y() - ns.height());
}

void TreeWidget::tick()
{
    const double t = m_clock.elapsed() / 1000.0;
    const double dt = qMin(t - m_lastT, 0.1);
    m_lastT = t;
    m_scene.update(t, dt);
    update();
}

void TreeWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(rect(), Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(scaleFactor(), scaleFactor());
    m_scene.paint(p, m_lastT);
}

void TreeWidget::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return QWidget::mousePressEvent(e);
    m_pressed = true;
    m_dragging = false;
    m_manualDrag = false;
    m_pressGlobal = e->globalPosition().toPoint();
}

void TreeWidget::mouseMoveEvent(QMouseEvent *e)
{
    if (!m_pressed || settings().locked)
        return;
    const QPoint gp = e->globalPosition().toPoint();
    if (!m_dragging && (gp - m_pressGlobal).manhattanLength() > QApplication::startDragDistance()) {
        m_dragging = true;
        if (windowHandle() && windowHandle()->startSystemMove()) {
            m_pressed = false;   // el gestor de ventanas se encarga del arrastre
        } else {
            m_manualDrag = true;
            m_dragOffset = m_pressGlobal - pos();
        }
    }
    if (m_manualDrag)
        move(gp - m_dragOffset);
}

void TreeWidget::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) {
        if (m_pressed && !m_dragging) {
            const QPointF pos = e->position() / scaleFactor();
            if (!m_scene.openGiftAt(pos))
                m_scene.burst(pos);
        }
        m_pressed = false;
        m_dragging = false;
        m_manualDrag = false;
    }
    QWidget::mouseReleaseEvent(e);
}

void TreeWidget::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton)
        emit settingsRequested();
}

void TreeWidget::wheelEvent(QWheelEvent *e)
{
    const int steps = e->angleDelta().y() / 120;
    if (steps == 0)
        return;
    TreeSettings s = settings();
    s.scale = qBound(50, s.scale + steps * 10, 250);
    if (s.scale == settings().scale)
        return;
    applySettings(s);
    emit settingsChangedByUser(s);
}

void TreeWidget::contextMenuEvent(QContextMenuEvent *e)
{
    emit contextMenuRequested(e->globalPos());
}

void TreeWidget::moveEvent(QMoveEvent *e)
{
    QWidget::moveEvent(e);
    const QPoint delta = pos() - m_lastPos;
    const bool first = m_lastPos.isNull();
    m_lastPos = pos();
    if (settings().position == pos())
        return;
    // Moverlo a mano lo sacude (no al colocarlo al arrancar)
    if (!first && isVisible() && delta.manhattanLength() < 400)
        m_scene.shake(delta.x() / scaleFactor(), delta.y() / scaleFactor());
    m_scene.setPosition(pos());
    emit settingsChangedByUser(settings());
}

void TreeWidget::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    m_timer.start();
}

void TreeWidget::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    m_timer.stop();
}
