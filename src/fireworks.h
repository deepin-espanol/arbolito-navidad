#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QPointF>
#include <QRectF>
#include <QTimer>
#include <QVector>
#include <QWidget>

class QPainter;
class QScreen;

// Fuegos artificiales: cohetes que suben y estallan en chispas con gravedad.
// Funciona en cualquier sistema de coordenadas: el tamaño de las explosiones
// sale de la altura de la zona (setArea).
class Fireworks
{
public:
    void setArea(const QRectF &area) { m_area = area; }
    QRectF area() const { return m_area; }

    void launch();                                      // un cohete al azar
    void burstAt(const QPointF &pos, double size = 1.0, int type = -1);
    void update(double dt);
    void paint(QPainter &p) const;
    void clear();
    bool isEmpty() const { return m_rockets.isEmpty() && m_sparks.isEmpty(); }
    // Zona que ocupan ahora (para repintar solo eso)
    QRectF boundingRect() const;

private:
    enum Type { Peonia = 0, Anillo, Sauce, Doble, Crepitante, TypeCount };
    struct Rocket { QPointF pos, vel, accel; double fuse; double size; int type; QColor color; };
    struct Spark {
        QPointF pos, vel;
        double life, maxLife;
        double drag, gravity, width;
        QColor color;
        bool twinkle;
        bool trail;   // chispa de la estela del cohete
    };

    double unit() const { return m_area.height() / 10.0; }
    void explode(const Rocket &r);

    QRectF m_area { 0, 0, 280, 300 };
    QVector<Rocket> m_rockets;
    QVector<Spark> m_sparks;
    double m_time = 0;
};

// Capa transparente a pantalla completa para el espectáculo de Año Nuevo
// (o cuando se piden desde el menú). No recibe clics ni foco.
class FireworksOverlay : public QWidget
{
    Q_OBJECT
public:
    explicit FireworksOverlay(QScreen *screen);
    // Lanza cohetes durante `seconds` segundos; después se cierra sola.
    void start(double seconds);

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    void tick();

    Fireworks m_fw;
    QTimer m_timer;
    QElapsedTimer m_clock;
    double m_lastT = 0;
    double m_until = 0;
    double m_nextLaunch = 0;
    QRect m_lastDirty;
};
