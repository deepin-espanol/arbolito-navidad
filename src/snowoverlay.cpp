#include "snowoverlay.h"

#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QRandomGenerator>
#include <QScreen>
#include <QtMath>

SnowOverlay::SnowOverlay(QScreen *screen)
    : QWidget(nullptr,
              Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint
                  | Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus
                  | Qt::NoDropShadowWindowHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Nieve"));

    setScreen(screen);
    setGeometry(screen->geometry());

    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, &SnowOverlay::tick);
    m_clock.start();
}

void SnowOverlay::setAmount(int amount)
{
    // Escala la cantidad según el área de la pantalla (60 ≈ 200 copos en 1080p).
    const double area = double(width()) * height() / (1920.0 * 1080.0);
    const int target = qBound(0, int(amount * 3.3 * area), 1500);
    while (m_flakes.size() > target)
        m_flakes.removeLast();
    while (m_flakes.size() < target)
        m_flakes << makeFlake(true);
    update();
}

SnowOverlay::Flake SnowOverlay::makeFlake(bool anywhere) const
{
    auto *rng = QRandomGenerator::global();
    Flake f;
    const double depth = rng->generateDouble();          // 0 = lejos, 1 = cerca
    f.crystal = depth > 0.82;
    f.radius = f.crystal ? 4.5 + depth * 4.0 : 1.0 + depth * 2.6;
    f.speed = 30 + depth * 80 + rng->generateDouble() * 20;
    f.phase = rng->generateDouble() * 2 * M_PI;
    f.sway = 8 + rng->generateDouble() * 22;
    f.angle = rng->generateDouble() * 60;
    f.spin = (rng->generateDouble() - 0.5) * 60;
    f.alpha = 0.45 + depth * 0.5;
    const double y = anywhere ? rng->generateDouble() * height() : -f.radius * 2 - rng->generateDouble() * 40;
    f.pos = QPointF(rng->generateDouble() * width(), y);
    return f;
}

QRect SnowOverlay::flakeRect(const Flake &f) const
{
    const int r = int(std::ceil(f.radius * (f.crystal ? 1.15 : 1.6))) + 2;
    return QRect(int(f.pos.x()) - r, int(f.pos.y()) - r, 2 * r + 1, 2 * r + 1);
}

void SnowOverlay::tick()
{
    const double t = m_clock.elapsed() / 1000.0;
    const double dt = qMin(t - m_lastT, 0.1);
    m_lastT = t;

    // Viento suave que cambia lentamente
    const double wind = 14.0 * std::sin(t * 0.13) + 7.0 * std::sin(t * 0.41 + 1.3);

    // Zona a repintar: los bloques de 64 px por los que pasa algún copo. Unir un
    // rectángulo por copo en un QRegion se vuelve muy lento con cientos de copos.
    const int w = width(), h = height();
    const int cols = w / kTile + 1, rows = h / kTile + 1;
    m_dirtyTiles.fill(false, cols * rows);
    auto mark = [&](const QRect &r) {
        const int x0 = qBound(0, r.left() / kTile, cols - 1), x1 = qBound(0, r.right() / kTile, cols - 1);
        const int y0 = qBound(0, r.top() / kTile, rows - 1), y1 = qBound(0, r.bottom() / kTile, rows - 1);
        if (r.right() < 0 || r.bottom() < 0 || r.left() >= w || r.top() >= h)
            return;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                m_dirtyTiles[y * cols + x] = true;
    };
    for (Flake &f : m_flakes) {
        const QRect before = flakeRect(f);
        f.pos.ry() += f.speed * dt;
        f.pos.rx() += (wind * (0.4 + f.speed / 130.0) + std::cos(t * 1.1 + f.phase) * f.sway) * dt;
        f.angle += f.spin * dt;
        if (f.pos.y() - f.radius > h)
            f = makeFlake(false);
        if (f.pos.x() < -20)
            f.pos.rx() += w + 40;
        else if (f.pos.x() > w + 20)
            f.pos.rx() -= w + 40;
        const QRect after = flakeRect(f);
        // Si el copo dio la vuelta por un borde, sus dos posiciones están lejos
        if ((before.center() - after.center()).manhattanLength() < kTile) {
            mark(before.united(after));
        } else {
            mark(before);
            mark(after);
        }
    }
    // Cada fila de bloques se junta en tramos: rectángulos ordenados y sin solaparse
    QVector<QRect> rects;
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            if (!m_dirtyTiles[y * cols + x])
                continue;
            int x2 = x;
            while (x2 + 1 < cols && m_dirtyTiles[y * cols + x2 + 1])
                ++x2;
            rects << QRect(x * kTile, y * kTile, (x2 - x + 1) * kTile, kTile);
            x = x2;
        }
    }
    if (rects.isEmpty())
        return;
    QRegion dirty;
    dirty.setRects(rects.constData(), int(rects.size()));
    update(dirty);
}

const QImage &SnowOverlay::sprite(const Flake &f) const
{
    // Copos ya dibujados: los redondos por tamaño y los cristales por tamaño y ángulo
    // (tienen simetría de 60°). La transparencia de cada copo se aplica al copiarlos.
    const double dpr = devicePixelRatioF();
    const int sizeKey = f.crystal ? qRound(f.radius * 2) : qRound(f.radius * 10);
    int angleKey = 0;
    if (f.crystal) {
        double a = std::fmod(f.angle, 60.0);
        if (a < 0)
            a += 60.0;
        angleKey = int(a / 5.0) % 12;
    }
    const quint32 key = (f.crystal ? 1u << 31 : 0u) | quint32(sizeKey) << 8 | quint32(angleKey);
    auto it = m_sprites.find(key);
    if (it != m_sprites.end())
        return *it;

    const double r = f.crystal ? sizeKey / 2.0 : sizeKey / 10.0;
    const double extent = f.crystal ? r * 1.15 + 2 : r * 1.5 + 1;
    const int side = qCeil(2 * extent * dpr) + 2;
    QImage img(side, side, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(side / 2.0, side / 2.0);
    p.scale(dpr, dpr);
    if (f.crystal) {
        p.rotate(angleKey * 5.0);
        QPainterPath arms;
        for (int i = 0; i < 6; ++i) {
            const double a = qDegreesToRadians(i * 60.0);
            const QPointF dir(std::cos(a), std::sin(a));
            const QPointF n(-dir.y(), dir.x());
            arms.moveTo(0, 0);
            arms.lineTo(dir * r);
            const QPointF b = dir * (r * 0.55);
            arms.moveTo(b);
            arms.lineTo(b + (dir + n) * (r * 0.28));
            arms.moveTo(b);
            arms.lineTo(b + (dir - n) * (r * 0.28));
        }
        // Borde gris suave para que se vea sobre fondos claros
        p.setPen(QPen(QColor(90, 110, 140, 70), 2.6, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(arms);
        p.setPen(QPen(QColor(255, 255, 255), 1.2, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(arms);
    } else {
        QRadialGradient g(QPointF(0, 0), r * 1.5);
        g.setColorAt(0, QColor(255, 255, 255, 255));
        g.setColorAt(0.55, QColor(245, 250, 255, 200));
        g.setColorAt(0.8, QColor(110, 130, 165, 95));
        g.setColorAt(1, QColor(120, 140, 170, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawEllipse(QPointF(0, 0), r * 1.5, r * 1.5);
    }
    p.end();
    img.setDevicePixelRatio(dpr);
    return *m_sprites.insert(key, img);
}

void SnowOverlay::paintEvent(QPaintEvent *e)
{
    QPainter p(this);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    for (const QRect &r : e->region())
        p.fillRect(r, Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.setRenderHint(QPainter::Antialiasing);

    const QRegion area = e->region();
    for (const Flake &f : std::as_const(m_flakes)) {
        const QRect fr = flakeRect(f);
        if (!area.intersects(fr))
            continue;
        const QImage &img = sprite(f);
        const QSizeF sz = img.deviceIndependentSize();
        p.setOpacity(f.alpha);
        p.drawImage(QPointF(f.pos.x() - sz.width() / 2, f.pos.y() - sz.height() / 2), img);
    }
}

void SnowOverlay::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    m_lastT = m_clock.elapsed() / 1000.0;
    m_timer.start();
}

void SnowOverlay::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    m_timer.stop();
}
