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
    setWindowTitle(QStringLiteral("Nieve"));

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

    QRegion dirty;
    const int w = width(), h = height();
    for (Flake &f : m_flakes) {
        dirty += flakeRect(f);
        f.pos.ry() += f.speed * dt;
        f.pos.rx() += (wind * (0.4 + f.speed / 130.0) + std::cos(t * 1.1 + f.phase) * f.sway) * dt;
        f.angle += f.spin * dt;
        if (f.pos.y() - f.radius > h)
            f = makeFlake(false);
        if (f.pos.x() < -20)
            f.pos.rx() += w + 40;
        else if (f.pos.x() > w + 20)
            f.pos.rx() -= w + 40;
        dirty += flakeRect(f);
    }
    // Muchas zonas pequeñas: dejar que Qt las combine, pero sin pasarnos.
    if (dirty.rectCount() > 600)
        update();
    else
        update(dirty);
}

void SnowOverlay::paintEvent(QPaintEvent *e)
{
    QPainter p(this);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(e->rect(), Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.setRenderHint(QPainter::Antialiasing);

    const QRect area = e->rect();
    for (const Flake &f : std::as_const(m_flakes)) {
        if (!area.intersects(flakeRect(f)))
            continue;
        if (f.crystal) {
            // Cristal de seis puntas con un borde gris suave para que se vea sobre fondos claros
            p.save();
            p.translate(f.pos);
            p.rotate(f.angle);
            QPainterPath arms;
            const double r = f.radius;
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
            p.setPen(QPen(QColor(90, 110, 140, int(70 * f.alpha)), 2.6, Qt::SolidLine, Qt::RoundCap));
            p.drawPath(arms);
            p.setPen(QPen(QColor(255, 255, 255, int(255 * f.alpha)), 1.2, Qt::SolidLine, Qt::RoundCap));
            p.drawPath(arms);
            p.restore();
        } else {
            QRadialGradient g(f.pos, f.radius * 1.5);
            g.setColorAt(0, QColor(255, 255, 255, int(255 * f.alpha)));
            g.setColorAt(0.55, QColor(245, 250, 255, int(200 * f.alpha)));
            g.setColorAt(0.8, QColor(110, 130, 165, int(95 * f.alpha)));
            g.setColorAt(1, QColor(120, 140, 170, 0));
            p.setPen(Qt::NoPen);
            p.setBrush(g);
            p.drawEllipse(f.pos, f.radius * 1.5, f.radius * 1.5);
        }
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
