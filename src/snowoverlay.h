#pragma once

#include <QElapsedTimer>
#include <QPointF>
#include <QTimer>
#include <QVector>
#include <QWidget>

class QScreen;

// Capa transparente a pantalla completa por la que cae la nieve.
// No recibe clics ni foco: el escritorio se sigue usando con normalidad.
class SnowOverlay : public QWidget
{
    Q_OBJECT
public:
    explicit SnowOverlay(QScreen *screen);
    void setAmount(int amount);   // mismo rango que TreeSettings::snowAmount (0..200)

protected:
    void paintEvent(QPaintEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    struct Flake {
        QPointF pos;
        double radius;
        double speed;
        double phase;
        double sway;
        double angle;
        double spin;
        double alpha;
        bool crystal;
    };

    Flake makeFlake(bool anywhere) const;
    QRect flakeRect(const Flake &f) const;
    void tick();

    QVector<Flake> m_flakes;
    QTimer m_timer;
    QElapsedTimer m_clock;
    double m_lastT = 0.0;
};
