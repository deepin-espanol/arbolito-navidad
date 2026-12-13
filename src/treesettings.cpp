#include "treesettings.h"
#include "autostart.h"

#include <QCoreApplication>
#include <QSettings>

#include <type_traits>

// Lista de las opciones que forman la "decoración" de cada modelo.
#define TREE_DECORATION_FIELDS(X)                                                            \
    X(treeColor) X(trunkColor) X(lightMode) X(lightColor) X(lightCount) X(blinkSpeed)        \
    X(lightsOn) X(showStar) X(starColor) X(topper) X(showRaccoon) X(showOrnaments)           \
    X(ornamentStyle) X(ornamentCount) X(ornamentSize) X(ornamentMulticolor) X(ornamentColor) \
    X(ornamentImage) X(showGarland) X(garlandColor) X(showGifts) X(giftsMulticolor)          \
    X(giftColor) X(branchSnow) X(groundSnow) X(textColor) X(spiralSpeed) X(pixelSize)        \
    X(needleDensity)

QStringList TreeSettings::modelNames()
{
    return { QCoreApplication::translate("TreeSettings", "Pino clásico"),
             QCoreApplication::translate("TreeSettings", "Abeto alto"),
             QCoreApplication::translate("TreeSettings", "Espiral de luces"),
             QCoreApplication::translate("TreeSettings", "Nevado"),
             QCoreApplication::translate("TreeSettings", "Pixel art"),
             QCoreApplication::translate("TreeSettings", "Deepin"),
             QCoreApplication::translate("TreeSettings", "Realista") };
}

bool TreeSettings::isTierModel() const
{
    return treeModel != ModeloEspiral && treeModel != ModeloRealista;
}

QVariantMap TreeSettings::decoration() const
{
    QVariantMap m;
#define X(f) m.insert(QStringLiteral(#f), QVariant::fromValue(f));
    TREE_DECORATION_FIELDS(X)
#undef X
    return m;
}

void TreeSettings::setDecoration(const QVariantMap &m)
{
#define X(f)                                   \
    if (m.contains(QStringLiteral(#f)))        \
        f = m.value(QStringLiteral(#f)).value<std::decay_t<decltype(f)>>();
    TREE_DECORATION_FIELDS(X)
#undef X
}

void TreeSettings::resetDecoration()
{
    const TreeSettings defaults;
    setDecoration(defaults.decoration());
    applyModelPreset();
}

void TreeSettings::setModel(int model)
{
    if (model == treeModel)
        return;
    profiles.insert(QString::number(treeModel), decoration());
    treeModel = model;
    const auto it = profiles.constFind(QString::number(model));
    if (it != profiles.constEnd())
        setDecoration(*it);
    else
        resetDecoration();
}

void TreeSettings::applyModelPreset()
{
    switch (treeModel) {
    case ModeloNevado:
        branchSnow = true;
        groundSnow = true;
        lightMode = Calidas;
        break;
    case ModeloEspiral:
        lightCount = 60;
        ornamentCount = 10;
        break;
    case ModeloPixel:
        lightCount = 30;
        break;
    case ModeloDeepin:
        treeColor = QColor("#1565c0");
        starColor = QColor("#4fc3f7");
        topper = PuntaLogoDeepin;
        showRaccoon = true;
        lightMode = Frias;
        textColor = QColor("#42a5f5");
        garlandColor = QColor("#e3f2fd");
        break;
    case ModeloRealista:
        treeColor = QColor("#2e5e3e");
        trunkColor = QColor("#5d4037");
        lightMode = Calidas;
        lightCount = 70;
        ornamentCount = 16;
        break;
    default:
        break;
    }
}

void TreeSettings::load()
{
    QSettings s;
    const TreeSettings d;
    treeModel = s.value("tree/model", d.treeModel).toInt();

    if (s.contains("tree/decoration")) {
        setDecoration(s.value("tree/decoration").toMap());
    } else {
        // Configuración de versiones anteriores (una clave por opción).
        treeColor     = s.value("tree/color", d.treeColor).value<QColor>();
        lightMode     = s.value("lights/mode", d.lightMode).toInt();
        lightColor    = s.value("lights/color", d.lightColor).value<QColor>();
        lightCount    = s.value("lights/count", d.lightCount).toInt();
        blinkSpeed    = s.value("lights/speed", d.blinkSpeed).toInt();
        lightsOn      = s.value("lights/on", d.lightsOn).toBool();
        showStar      = s.value("tree/star", d.showStar).toBool();
        starColor     = s.value("tree/starColor", d.starColor).value<QColor>();
        topper        = s.value("tree/topper", d.topper).toInt();
        showRaccoon   = s.value("tree/raccoon", d.showRaccoon).toBool();
        showOrnaments = s.value("tree/ornaments", d.showOrnaments).toBool();
        ornamentStyle = s.value("ornaments/style", d.ornamentStyle).toInt();
        ornamentCount = s.value("ornaments/count", d.ornamentCount).toInt();
        ornamentSize  = s.value("ornaments/size", d.ornamentSize).toInt();
        ornamentMulticolor = s.value("ornaments/multicolor", d.ornamentMulticolor).toBool();
        ornamentColor = s.value("ornaments/color", d.ornamentColor).value<QColor>();
        ornamentImage = s.value("ornaments/image", d.ornamentImage).toString();
        showGarland   = s.value("tree/garland", d.showGarland).toBool();
        showGifts     = s.value("tree/gifts", d.showGifts).toBool();
        textColor     = s.value("text/color", d.textColor).value<QColor>();
        if (treeModel == ModeloNevado)
            branchSnow = groundSnow = true;
    }

    profiles.clear();
    const QVariantMap prof = s.value("tree/profiles").toMap();
    for (auto it = prof.cbegin(); it != prof.cend(); ++it)
        profiles.insert(it.key(), it.value().toMap());

    showSnow      = s.value("snow/show", d.showSnow).toBool();
    snowAmount    = s.value("snow/amount", d.snowAmount).toInt();
    snowMode      = s.value("snow/mode", d.snowMode).toInt();
    message       = s.value("text/message", d.message).toString();
    showCountdown = s.value("text/countdown", d.showCountdown).toBool();
    scale         = s.value("window/scale", d.scale).toInt();
    opacity       = s.value("window/opacity", d.opacity).toInt();
    alwaysOnTop   = s.value("window/onTop", d.alwaysOnTop).toBool();
    locked        = s.value("window/locked", d.locked).toBool();
    position      = s.value("window/pos", d.position).toPoint();
    autostart     = Autostart::isEnabled();
}

void TreeSettings::save() const
{
    QSettings s;
    s.setValue("tree/model", treeModel);
    s.setValue("tree/decoration", decoration());
    QVariantMap prof;
    for (auto it = profiles.cbegin(); it != profiles.cend(); ++it)
        prof.insert(it.key(), it.value());
    s.setValue("tree/profiles", prof);

    s.setValue("snow/show", showSnow);
    s.setValue("snow/amount", snowAmount);
    s.setValue("snow/mode", snowMode);
    s.setValue("text/message", message);
    s.setValue("text/countdown", showCountdown);
    s.setValue("window/scale", scale);
    s.setValue("window/opacity", opacity);
    s.setValue("window/onTop", alwaysOnTop);
    s.setValue("window/locked", locked);
    s.setValue("window/pos", position);
}
