#pragma once

#include <QColor>
#include <QDate>
#include <QJsonObject>
#include <QCoreApplication>
#include <QMap>
#include <QPoint>
#include <QString>
#include <QStringList>
#include <QVariantMap>

// Todas las opciones personalizables del arbolito.
//
// Las opciones de "decoración" (colores, luces, bolas, adornos y las propias de
// cada modelo) se guardan por separado para cada modelo de árbol: al cambiar de
// modelo se recupera la decoración que tenía ese modelo. El mensaje, la nieve y
// las opciones de la ventana son comunes a todos.
struct TreeSettings
{
    enum LightMode { Multicolor = 0, Calidas, Frias, ColorUnico };
    enum SnowMode { NieveArbolito = 0, NievePantalla, NieveAmbos };
    enum TreeModel { ModeloClasico = 0, ModeloAlto, ModeloEspiral, ModeloNevado, ModeloPixel, ModeloDeepin,
                     ModeloRealista };
    enum Topper { PuntaEstrella = 0, PuntaLogoDeepin };
    enum OrnamentStyle { BolasMezcla = 0, BolasLogo, BolasMapache, BolasClasicas, BolasImagen };

    int treeModel = ModeloClasico;

    // ── Decoración (una por modelo) ──────────────────────
    QColor treeColor { "#1f7a3a" };
    QColor trunkColor { "#6d4c41" };
    int lightMode = Multicolor;
    QColor lightColor { "#ffd54f" };
    int lightCount = 40;      // 0..120
    int blinkSpeed = 5;       // 1..10
    bool lightsOn = true;

    bool showStar = true;
    QColor starColor { "#ffd700" };
    int topper = PuntaEstrella;
    bool showRaccoon = false;          // mapache de Deepin junto al árbol
    bool showOrnaments = true;
    int ornamentStyle = BolasMezcla;   // logo de Deepin + mapache + clásicas
    int ornamentCount = 14;            // 0..30
    int ornamentSize = 100;            // % 60..180
    bool ornamentMulticolor = true;    // bolas clásicas multicolor o de un solo color
    QColor ornamentColor { "#d32f2f" };
    QString ornamentImage;             // imagen propia para las bolas
    bool showGarland = true;
    QColor garlandColor { "#ffd54f" };
    bool showGifts = true;
    bool giftsMulticolor = true;
    QColor giftColor { "#c62828" };
    bool branchSnow = false;           // nieve acumulada en las ramas
    bool groundSnow = false;           // montículo de nieve en el suelo
    QColor textColor { "#e53935" };

    int spiralSpeed = 3;               // Espiral: velocidad de giro 0..10
    int pixelSize = 4;                 // Pixel art: tamaño del píxel 3..8
    int needleDensity = 100;           // Realista: densidad de agujas % 50..150

    // ── Comunes ──────────────────────────────────────────
    bool showSnow = true;
    int snowAmount = 60;      // 0..200
    int snowMode = NieveArbolito;

    bool treeSnow() const { return showSnow && snowMode != NievePantalla; }
    bool screenSnow() const { return showSnow && snowMode != NieveArbolito; }

    QString message = QCoreApplication::translate("TreeSettings", "¡Feliz Navidad!");
    bool showCountdown = true;

    bool seasonal = true;          // fuegos artificiales en Año Nuevo y decoración de Reyes
    bool adventCalendar = false;   // en diciembre aparece una bola nueva cada día
    bool music = false;            // caja de música con villancicos
    int musicVolume = 40;          // 0..100
    int melody = 0;                // 0 = todas seguidas; 1.. = una sola (MusicBox::melodyNames)

    QDate packedUntil;             // guardado hasta esta fecha (no sale al iniciar la sesión)
    int packPromptYear = 0;        // año en que ya se ofreció guardarlo
    QDate lastHoliday;             // último día de fiestas (dic. – 6 ene.) en que estuvo abierto

    int scale = 100;          // % 50..250
    int opacity = 100;        // % 20..100
    bool alwaysOnTop = true;
    bool locked = false;
    bool autostart = false;   // iniciar con la sesión (se guarda como lanzador en ~/.config/autostart)

    QPoint position { -1, -1 };

    // Decoración guardada de los demás modelos (clave: número de modelo).
    QMap<QString, QVariantMap> profiles;

    // Cambia de modelo guardando la decoración actual y recuperando la del nuevo
    // (o la de fábrica de ese modelo, si es la primera vez).
    void setModel(int model);
    // Vuelve la decoración del modelo actual a la de fábrica.
    void resetDecoration();
    QVariantMap decoration() const;
    void setDecoration(const QVariantMap &m);

    static QStringList modelNames();
    bool isTierModel() const;   // modelos hechos con pisos (admiten nieve en las ramas)

    void load();
    void save() const;

    // Decoración del modelo actual en JSON, para compartirla (la imagen propia
    // de las bolas va dentro del archivo).
    QJsonObject exportDecoration() const;
    // Aplica una decoración exportada; si no es válida devuelve false y el motivo.
    bool importDecoration(const QJsonObject &json, QString *error = nullptr);

private:
    void applyModelPreset();
};
