#pragma once

#include "treesettings.h"

#include <QElapsedTimer>
#include <QHash>
#include <QIcon>
#include <QImage>
#include <QPixmap>
#include <QPointF>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include <functional>

class QPainter;

// Escena dibujable del arbolito (independiente del widget, para poder
// renderizar también el icono de la bandeja).
class TreeScene
{
public:
    static constexpr double kWidth = 280.0;

    void setSettings(const TreeSettings &s);
    const TreeSettings &settings() const { return m_s; }

    double baseHeight() const;
    void update(double t, double dt);
    void paint(QPainter &p, double t) const;
    void burst(const QPointF &pos);

    static QPixmap renderIcon(const TreeSettings &s, int size);
    // Icono de la aplicación (el mismo SVG que se instala en el tema de iconos).
    static QIcon appIcon();

    // Imágenes de las bolas (se cargan una sola vez).
    static const QImage &deepinLogo();
    static const QImage &raccoonFace();
    static QImage loadBallImage(const QString &path);

private:
    struct Light { QPointF pos; int colorIdx; double phase; double rate; };
    enum OrnamentKind { Clasica, Logo, Mapache, Propia };
    struct Ornament { QPointF pos; int colorIdx; double radius; };
    struct Flake { QPointF pos; double radius; double speed; double phase; bool front; };
    struct Spark { QPointF pos; QPointF vel; double life; QColor color; };

    void regenerateLights();
    void regenerateSnow();
    void regenerateOrnaments();
    OrnamentKind ornamentKind(int index) const;

    void paintTreeLayer(QPainter &p, double t) const;
    void paintPixelated(QPainter &p, double t) const;
    void paintSpiral(QPainter &p, double t) const;
    void paintGroundSnow(QPainter &p) const;
    const QImage &realisticTree() const;
    void paintRaccoon(QPainter &p, double t) const;
    void drawOrnament(QPainter &p, const QPointF &c, double r, OrnamentKind kind, int colorIdx) const;
    void paintStar(QPainter &p, double t) const;
    void paintTree(QPainter &p) const;
    void paintGarland(QPainter &p, double t) const;
    void paintOrnaments(QPainter &p) const;
    void paintLights(QPainter &p, double t) const;
    void paintGifts(QPainter &p) const;
    void paintSnow(QPainter &p, bool front) const;
    void paintSparks(QPainter &p) const;
    void paintTexts(QPainter &p) const;

    QVector<QColor> lightPalette() const;

    // Capas que no cambian de un fotograma a otro (árbol, bolas, regalos, textos):
    // se dibujan una vez en una imagen a la resolución real de la pantalla y
    // después solo se copian. Se rehacen al cambiar la configuración, la escala
    // o la clave (p. ej. el texto de la cuenta regresiva).
    enum Layer { LayerTree = 0, LayerOrnaments, LayerFront, LayerTexts, LayerCount };
    struct LayerCache { QImage image; double scale = 0; quint64 stamp = 0; QString key; };
    void drawLayer(QPainter &p, Layer layer, const QString &key,
                   const std::function<void(QPainter &)> &draw) const;

    TreeSettings m_s;
    QVector<Light> m_lights;
    QVector<Ornament> m_ornaments;
    QVector<Flake> m_flakes;
    QVector<Spark> m_sparks;
    double m_wiggle = 0.0;
    double m_time = 0.0;
    bool m_iconMode = false;
    QImage m_customImage;
    bool m_initialized = false;
    mutable bool m_pixelPass = false;   // dibujando la capa de baja resolución (pixel art)
    mutable LayerCache m_layers[LayerCount];
    // Halo de las luces ya dibujado, uno por color (a la escala de la pantalla)
    const QImage &glowSprite(const QColor &c, double scale) const;
    mutable QHash<QRgb, QImage> m_glowSprites;
    mutable double m_glowScale = 0;
    quint64 m_stamp = 1;                 // cambia con cada setSettings: invalida las capas
};

// Ventana flotante, sin bordes y transparente que muestra la escena.
class TreeWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TreeWidget(QWidget *parent = nullptr);

    const TreeSettings &settings() const { return m_scene.settings(); }
    void applySettings(const TreeSettings &s);

signals:
    void settingsRequested();
    void contextMenuRequested(const QPoint &globalPos);
    void settingsChangedByUser(const TreeSettings &s);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void moveEvent(QMoveEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    void tick();
    void updateGeometryFromSettings(bool keepBottomCenter);
    void updateWindowFlags();
    double scaleFactor() const { return settings().scale / 100.0; }

    TreeScene m_scene;
    QTimer m_timer;
    QElapsedTimer m_clock;
    double m_lastT = 0.0;

    QPoint m_pressGlobal;
    QPoint m_dragOffset;
    bool m_pressed = false;
    bool m_dragging = false;
    bool m_manualDrag = false;
    bool m_initialized = false;
};
