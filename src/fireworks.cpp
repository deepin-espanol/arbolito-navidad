#include "fireworks.h"

#include <QPaintEvent>
#include <QPainter>
#include <QRandomGenerator>
#include <QScreen>
#include <QtMath>

namespace {

double rnd(double a, double b)
{
    return a + (b - a) * QRandomGenerator::global()->generateDouble();
}

QColor randomColor()
{
    static const QColor colors[] = { QColor("#ff4d4d"), QColor("#ffd34d"), QColor("#4dff88"), QColor("#4da6ff"),
                                     QColor("#c77dff"), QColor("#ff6ec7"), QColor("#5ff0ff"), QColor("#ff9a3c") };
    return colors[QRandomGenerator::global()->bounded(int(std::size(colors)))];
}

QColor mixWhite(const QColor &c, double k)
{
    k = qBound(0.0, k, 1.0);
    return QColor::fromRgbF(float(c.redF() + (1 - c.redF()) * k), float(c.greenF() + (1 - c.greenF()) * k),
                            float(c.blueF() + (1 - c.blueF()) * k));
}

} // namespace

// ───────────────────────────── Fireworks ─────────────────────────────

void Fireworks::launch()
{
    auto *rng = QRandomGenerator::global();
    Rocket r;
    const double h = m_area.height();
    r.pos = QPointF(m_area.left() + m_area.width() * rnd(0.12, 0.88), m_area.bottom());
    const double targetY = m_area.top() + h * rnd(0.08, 0.42);
    const double T = rnd(0.9, 1.5);
    const double dy = targetY - r.pos.y();
    // Sube frenando hasta detenerse justo arriba, como un cohete de verdad
    r.vel = QPointF(rnd(-0.6, 0.6) * unit(), 2 * dy / T);
    r.accel = QPointF(0, -2 * dy / (T * T));
    r.fuse = T;
    r.size = rnd(0.8, 1.2);
    const int roll = rng->bounded(100);
    r.type = roll < 35 ? Peonia : roll < 52 ? Anillo : roll < 70 ? Sauce : roll < 86 ? Doble : Crepitante;
    r.color = randomColor();
    m_rockets << r;
}

void Fireworks::burstAt(const QPointF &pos, double size, int type)
{
    Rocket r;
    r.pos = pos;
    r.vel = r.accel = QPointF();
    r.fuse = 0;
    r.size = size;
    r.type = type >= 0 ? type % TypeCount : QRandomGenerator::global()->bounded(int(TypeCount));
    r.color = randomColor();
    explode(r);
}

void Fireworks::explode(const Rocket &r)
{
    const double U = unit();
    auto add = [&](const QPointF &vel, const QColor &color, double life, double drag, double gravity,
                   bool twinkle) {
        Spark s;
        s.pos = r.pos;
        s.vel = vel;
        s.life = s.maxLife = life;
        s.drag = drag;
        s.gravity = gravity;
        s.width = qBound(1.1, U * 0.028, 3.0) * rnd(0.8, 1.15);
        s.color = color;
        s.twinkle = twinkle;
        s.trail = false;
        m_sparks << s;
    };
    // Dirección al azar en una esfera, vista de frente: el centro se ve relleno
    auto sphere = [](double speed) {
        const double z = rnd(-1, 1), phi = rnd(0, 2 * M_PI);
        const double k = std::sqrt(1 - z * z) * speed;
        return QPointF(std::cos(phi) * k, std::sin(phi) * k);
    };

    const double v = U * 2.6 * r.size;
    switch (r.type) {
    case Anillo: {
        const int n = 48;
        const double tilt = rnd(0.35, 1.0), rot = rnd(0, M_PI);
        for (int i = 0; i < n; ++i) {
            const double a = 2 * M_PI * i / n;
            const QPointF d(std::cos(a), std::sin(a) * tilt);
            const QPointF rd(d.x() * std::cos(rot) - d.y() * std::sin(rot), d.x() * std::sin(rot) + d.y() * std::cos(rot));
            add(rd * v * rnd(0.97, 1.03), r.color, rnd(1.2, 1.5), 1.5, U * 0.6, false);
        }
        for (int i = 0; i < 18; ++i)   // y un corazón de chispas blancas
            add(sphere(v * 0.35), QColor("#fff6d8"), rnd(0.8, 1.1), 1.8, U * 0.6, true);
        break;
    }
    case Sauce: {
        const QColor gold("#ffc457");
        for (int i = 0; i < 64; ++i)
            add(sphere(v * rnd(0.85, 1.0)), gold, rnd(2.4, 3.1), 1.15, U * 1.0, i % 3 == 0);
        break;
    }
    case Doble: {
        const QColor inner = randomColor();
        for (int i = 0; i < 56; ++i)
            add(sphere(v * rnd(0.9, 1.0)), r.color, rnd(1.3, 1.7), 1.4, U * 0.7, false);
        for (int i = 0; i < 32; ++i)
            add(sphere(v * rnd(0.5, 0.56)), inner, rnd(1.1, 1.4), 1.4, U * 0.7, false);
        break;
    }
    case Crepitante:
        for (int i = 0; i < 70; ++i)
            add(sphere(v * rnd(0.85, 1.0)), QColor("#f4f8ff"), rnd(1.4, 1.9), 1.4, U * 0.7, true);
        break;
    default:
        for (int i = 0; i < 72; ++i)
            add(sphere(v * rnd(0.88, 1.0)), r.color, rnd(1.3, 1.8), 1.4, U * 0.7, false);
        break;
    }

    // Destello del estallido
    Spark f;
    f.pos = r.pos;
    f.vel = QPointF();
    f.life = f.maxLife = 0.22;
    f.drag = f.gravity = 0;
    f.width = -U * 0.9 * r.size;   // ancho negativo: es un destello, no una chispa
    f.color = mixWhite(r.color, 0.6);
    f.twinkle = f.trail = false;
    m_sparks << f;
}

void Fireworks::update(double dt)
{
    m_time += dt;
    const double U = unit();
    for (int i = 0; i < m_rockets.size();) {
        Rocket &r = m_rockets[i];
        r.vel += r.accel * dt;
        r.pos += r.vel * dt;
        r.fuse -= dt;
        // Estela de chispitas doradas
        Spark s;
        s.pos = r.pos;
        s.vel = QPointF(rnd(-0.25, 0.25) * U, rnd(0.1, 0.5) * U);
        s.life = s.maxLife = rnd(0.25, 0.5);
        s.drag = 2.0;
        s.gravity = U * 0.5;
        s.width = qBound(0.9, U * 0.022, 2.4);
        s.color = QColor("#ffd9a0");
        s.twinkle = false;
        s.trail = true;
        m_sparks << s;
        if (r.fuse <= 0) {
            explode(r);
            m_rockets.removeAt(i);
        } else {
            ++i;
        }
    }

    for (Spark &s : m_sparks) {
        s.vel *= std::exp(-s.drag * dt);
        s.vel.ry() += s.gravity * dt;
        s.pos += s.vel * dt;
        s.life -= dt;
    }
    m_sparks.erase(std::remove_if(m_sparks.begin(), m_sparks.end(), [](const Spark &s) { return s.life <= 0; }),
                   m_sparks.end());
}

void Fireworks::paint(QPainter &p) const
{
    if (isEmpty())
        return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    // Sumar la luz: donde se cruzan chispas brilla más, como en el cielo
    p.setCompositionMode(QPainter::CompositionMode_Plus);
    p.setBrush(Qt::NoBrush);

    for (int i = 0; i < m_sparks.size(); ++i) {
        const Spark &s = m_sparks[i];
        const double frac = s.life / s.maxLife;   // 1 → 0
        double a = qMin(1.0, frac * 2.2);
        if (s.twinkle && frac < 0.65)
            a *= (int(m_time * 24 + i * 7.3) % 3 == 0) ? 1.0 : 0.15;
        if (a <= 0.02)
            continue;

        if (s.width < 0) {   // destello
            const double rad = -s.width * (1.3 - frac * 0.3);
            QRadialGradient g(s.pos, rad);
            QColor c = s.color;
            c.setAlphaF(float(0.7 * frac));
            g.setColorAt(0, c);
            c.setAlphaF(0);
            g.setColorAt(1, c);
            p.setPen(Qt::NoPen);
            p.setBrush(g);
            p.drawEllipse(s.pos, rad, rad);
            p.setBrush(Qt::NoBrush);
            continue;
        }

        // Al principio la chispa es casi blanca y después toma su color
        QColor c = s.trail ? s.color : mixWhite(s.color, (frac - 0.8) * 3.0);
        c.setAlphaF(float(a));
        const double tail = s.trail ? 0.0 : (s.drag < 1.3 ? 0.11 : 0.05);
        const QPointF end = s.pos - s.vel * tail;
        p.setPen(QPen(c, s.width, Qt::SolidLine, Qt::RoundCap));
        if (tail > 0)
            p.drawLine(s.pos, end);
        else
            p.drawPoint(s.pos);
    }

    for (const Rocket &r : m_rockets) {
        p.setPen(QPen(QColor(255, 240, 210), qBound(1.4, unit() * 0.04, 3.5), Qt::SolidLine, Qt::RoundCap));
        p.drawLine(r.pos, r.pos - r.vel * 0.03);
    }
    p.restore();
}

void Fireworks::clear()
{
    m_rockets.clear();
    m_sparks.clear();
}

QRectF Fireworks::boundingRect() const
{
    if (isEmpty())
        return {};
    double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
    auto grow = [&](const QPointF &pt, double m) {
        x0 = qMin(x0, pt.x() - m);
        y0 = qMin(y0, pt.y() - m);
        x1 = qMax(x1, pt.x() + m);
        y1 = qMax(y1, pt.y() + m);
    };
    for (const Spark &s : m_sparks) {
        const double m = s.width < 0 ? -s.width * 1.3 : 4 + s.width;
        grow(s.pos, m);
        if (s.width > 0)
            grow(s.pos - s.vel * 0.11, m);
    }
    for (const Rocket &r : m_rockets) {
        grow(r.pos, 6);
        grow(r.pos - r.vel * 0.03, 6);
    }
    return QRectF(QPointF(x0, y0), QPointF(x1, y1));
}

// ───────────────────────────── FireworksOverlay ─────────────────────────────

FireworksOverlay::FireworksOverlay(QScreen *screen)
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
    setWindowTitle(tr("Fuegos artificiales"));

    setScreen(screen);
    setGeometry(screen->geometry());
    m_fw.setArea(QRectF(0, 0, width(), height()));

    m_timer.setInterval(33);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &FireworksOverlay::tick);
}

void FireworksOverlay::start(double seconds)
{
    if (!m_clock.isValid()) {
        m_clock.start();
        m_lastT = 0;
    }
    m_until = qMax(m_until, m_clock.elapsed() / 1000.0 + seconds);
    if (!isVisible())
        show();
    m_timer.start();
}

void FireworksOverlay::tick()
{
    const double t = m_clock.elapsed() / 1000.0;
    const double dt = qMin(t - m_lastT, 0.1);
    m_lastT = t;

    if (t < m_until && t >= m_nextLaunch) {
        // A veces una salva de varios cohetes a la vez
        const int n = QRandomGenerator::global()->bounded(100) < 25 ? 3 : 1;
        for (int i = 0; i < n; ++i)
            m_fw.launch();
        m_nextLaunch = t + rnd(0.35, 1.0);
    }
    m_fw.update(dt);

    const QRect dirty = m_fw.boundingRect().toAlignedRect().adjusted(-2, -2, 2, 2) & rect();
    const QRect region = dirty.united(m_lastDirty);
    if (!region.isEmpty())
        update(region);
    m_lastDirty = dirty;

    if (t >= m_until && m_fw.isEmpty()) {
        m_timer.stop();
        close();
    }
}

void FireworksOverlay::paintEvent(QPaintEvent *e)
{
    QPainter p(this);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    for (const QRect &r : e->region())
        p.fillRect(r, Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    m_fw.paint(p);
}
