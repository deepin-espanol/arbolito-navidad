#include "treesettings.h"
#include "autostart.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QJsonValue>
#include <QSettings>
#include <QStandardPaths>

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
    seasonal      = s.value("season/holidays", d.seasonal).toBool();
    adventCalendar = s.value("season/advent", d.adventCalendar).toBool();
    music         = s.value("music/on", d.music).toBool();
    musicVolume   = s.value("music/volume", d.musicVolume).toInt();
    melody        = s.value("music/melody", d.melody).toInt();
    packedUntil   = s.value("season/packedUntil").toDate();
    packPromptYear = s.value("season/packPromptYear", 0).toInt();
    lastHoliday   = s.value("season/lastHoliday").toDate();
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
    s.setValue("season/holidays", seasonal);
    s.setValue("season/advent", adventCalendar);
    s.setValue("music/on", music);
    s.setValue("music/volume", musicVolume);
    s.setValue("music/melody", melody);
    if (packedUntil.isValid())
        s.setValue("season/packedUntil", packedUntil);
    else
        s.remove("season/packedUntil");
    s.setValue("season/packPromptYear", packPromptYear);
    if (lastHoliday.isValid())
        s.setValue("season/lastHoliday", lastHoliday);
    s.setValue("window/scale", scale);
    s.setValue("window/opacity", opacity);
    s.setValue("window/onTop", alwaysOnTop);
    s.setValue("window/locked", locked);
    s.setValue("window/pos", position);
}

// ── Exportar / importar la decoración ──────────────────────────────────

namespace {

constexpr auto kFormat = "arbolito-navidad-decoracion";

QJsonValue toJson(const QColor &c) { return c.name(c.alpha() < 255 ? QColor::HexArgb : QColor::HexRgb); }
QJsonValue toJson(int v) { return v; }
QJsonValue toJson(bool v) { return v; }
QJsonValue toJson(const QString &v) { return v; }

bool fromJson(const QJsonValue &v, QColor *out)
{
    const QColor c = QColor::fromString(v.toString());
    if (!v.isString() || !c.isValid())
        return false;
    *out = c;
    return true;
}
bool fromJson(const QJsonValue &v, int *out)
{
    if (!v.isDouble())
        return false;
    *out = v.toInt();
    return true;
}
bool fromJson(const QJsonValue &v, bool *out)
{
    if (!v.isBool())
        return false;
    *out = v.toBool();
    return true;
}
bool fromJson(const QJsonValue &v, QString *out)
{
    if (!v.isString())
        return false;
    *out = v.toString();
    return true;
}

// Imagen propia de las bolas, reducida, como PNG en base64.
QString imageToData(const QString &path)
{
    if (path.isEmpty())
        return {};
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize sz = reader.size();
    if (sz.isValid() && qMax(sz.width(), sz.height()) > 320)
        reader.setScaledSize(sz.scaled(320, 320, Qt::KeepAspectRatio));
    const QImage img = reader.read();
    if (img.isNull())
        return {};
    QByteArray png;
    QBuffer buf(&png);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return QString::fromLatin1(png.toBase64());
}

QString dataToImage(const QString &data)
{
    const QByteArray png = QByteArray::fromBase64(data.toLatin1());
    QImage img;
    if (png.isEmpty() || !img.loadFromData(png, "PNG"))
        return {};
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/bolas");
    QDir().mkpath(dir);
    const QString path = dir + QLatin1Char('/')
            + QString::fromLatin1(QCryptographicHash::hash(png, QCryptographicHash::Sha1).toHex().left(16))
            + QStringLiteral(".png");
    if (!QFileInfo::exists(path) && !img.save(path, "PNG"))
        return {};
    return path;
}

} // namespace

QJsonObject TreeSettings::exportDecoration() const
{
    QJsonObject deco;
#define X(f) deco.insert(QStringLiteral(#f), toJson(f));
    TREE_DECORATION_FIELDS(X)
#undef X
    deco.remove(QStringLiteral("ornamentImage"));   // la ruta no sirve en otro equipo

    QJsonObject json;
    json.insert(QStringLiteral("format"), QLatin1String(kFormat));
    json.insert(QStringLiteral("version"), 1);
    json.insert(QStringLiteral("model"), treeModel);
    json.insert(QStringLiteral("message"), message);
    json.insert(QStringLiteral("decoration"), deco);
    const QString img = imageToData(ornamentImage);
    if (!img.isEmpty())
        json.insert(QStringLiteral("ornamentImage"), img);
    return json;
}

bool TreeSettings::importDecoration(const QJsonObject &json, QString *error)
{
    auto fail = [error](const char *msg) {
        if (error)
            *error = QCoreApplication::translate("TreeSettings", msg);
        return false;
    };
    if (json.value(QStringLiteral("format")).toString() != QLatin1String(kFormat))
        return fail(QT_TRANSLATE_NOOP("TreeSettings", "El archivo no es una decoración del Arbolito de Navidad."));
    if (json.value(QStringLiteral("version")).toInt() > 1)
        return fail(QT_TRANSLATE_NOOP("TreeSettings", "La decoración se hizo con una versión más nueva del Arbolito."));
    const int model = json.value(QStringLiteral("model")).toInt(-1);
    if (model < 0 || model >= modelNames().size())
        return fail(QT_TRANSLATE_NOOP("TreeSettings", "La decoración es de un modelo de árbol desconocido."));

    // Se parte de la decoración de fábrica del modelo y se toma lo que traiga el archivo.
    setModel(model);
    resetDecoration();
    const QJsonObject deco = json.value(QStringLiteral("decoration")).toObject();
#define X(f)                                               \
    if (deco.contains(QStringLiteral(#f))) {               \
        auto v = f;                                        \
        if (fromJson(deco.value(QStringLiteral(#f)), &v))  \
            f = v;                                         \
    }
    TREE_DECORATION_FIELDS(X)
#undef X
    ornamentImage = dataToImage(json.value(QStringLiteral("ornamentImage")).toString());
    if (json.value(QStringLiteral("message")).isString())
        message = json.value(QStringLiteral("message")).toString().left(40);

    // Valores fuera de rango (archivo editado a mano)
    lightMode = qBound(0, lightMode, int(ColorUnico));
    lightCount = qBound(0, lightCount, 120);
    blinkSpeed = qBound(1, blinkSpeed, 10);
    topper = qBound(0, topper, int(PuntaLogoDeepin));
    ornamentStyle = qBound(0, ornamentStyle, int(BolasImagen));
    ornamentCount = qBound(0, ornamentCount, 30);
    ornamentSize = qBound(60, ornamentSize, 180);
    spiralSpeed = qBound(0, spiralSpeed, 10);
    pixelSize = qBound(3, pixelSize, 8);
    needleDensity = qBound(50, needleDensity, 150);
    return true;
}
