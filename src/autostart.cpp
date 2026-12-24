#include "autostart.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

namespace {

constexpr auto kAppId = "org.deepinenespanol.arbolito-navidad";   // id del paquete linyaps

QString autostartFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
            + QStringLiteral("/autostart/arbolito-navidad.desktop");
}

// Orden para arrancar la app: en linyaps hay que pasar por ll-cli, porque el
// binario solo existe dentro de su contenedor.
QString execLine()
{
    const QString bin = QCoreApplication::applicationFilePath();
    const QString arg = QLatin1String(Autostart::kArgument);
    if (bin.startsWith(QStringLiteral("/opt/apps/")) || qEnvironmentVariableIsSet("LINGLONG_APPID"))
        return QStringLiteral("ll-cli run %1 -- /opt/apps/%1/files/bin/arbolito-navidad %2").arg(QLatin1String(kAppId), arg);
    if (QFile::exists(QStringLiteral("/usr/bin/arbolito-navidad")))
        return QStringLiteral("arbolito-navidad ") + arg;
    return QLatin1Char('"') + bin + QStringLiteral("\" ") + arg;
}

} // namespace

bool Autostart::isEnabled()
{
    return QFile::exists(autostartFile());
}

void Autostart::refresh()
{
    QFile f(autostartFile());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    const QByteArray content = f.readAll();
    f.close();
    if (!content.contains("Exec=" + execLine().toUtf8() + "\n"))
        setEnabled(true);
}

bool Autostart::setEnabled(bool enabled)
{
    const QString path = autostartFile();
    if (!enabled)
        return !QFile::exists(path) || QFile::remove(path);

    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return false;
    const QByteArray desktop =
            "[Desktop Entry]\n"
            "Type=Application\n"
            "Name=Arbolito de Navidad\n"
            "Name[en]=Christmas Tree\n"
            "Comment=Arbolito de Navidad flotante y personalizable\n"
            "Comment[en]=Floating and customizable Christmas tree\n"
            "Exec=" + execLine().toUtf8() + "\n"
            "Icon=arbolito-navidad\n"
            "Terminal=false\n"
            "X-GNOME-Autostart-enabled=true\n"
            "X-Deepin-Vendor=user-custom\n";
    return f.write(desktop) == desktop.size();
}
