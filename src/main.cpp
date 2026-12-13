#include "autostart.h"
#include "settingsdialog.h"
#include "snowoverlay.h"
#include "treesettings.h"
#include "treewidget.h"

#include <DAboutDialog>
#include <DApplication>
#include <DMenu>

#include <QAction>
#include <QPointer>
#include <QActionGroup>
#include <QScreen>
#include <QSystemTrayIcon>
#include <QLocale>
#include <QTimer>
#include <QTranslator>

DWIDGET_USE_NAMESPACE

class Controller : public QObject
{
    Q_OBJECT
public:
    Controller()
    {
        m_settings.load();

        m_saveTimer.setSingleShot(true);
        m_saveTimer.setInterval(600);
        connect(&m_saveTimer, &QTimer::timeout, this, [this] { m_settings.save(); });

        m_tree.applySettings(m_settings);
        connect(&m_tree, &TreeWidget::settingsRequested, this, &Controller::showSettings);
        connect(&m_tree, &TreeWidget::contextMenuRequested, this, [this](const QPoint &pos) {
            buildMenu()->exec(pos);
        });
        connect(&m_tree, &TreeWidget::settingsChangedByUser, this, [this](const TreeSettings &s) {
            m_settings = s;
            if (m_dialog)
                m_dialog->setSettings(s);
            scheduleSave();
        });

        if (QSystemTrayIcon::isSystemTrayAvailable()) {
            m_tray = new QSystemTrayIcon(this);
            m_tray->setToolTip(tr("Arbolito de Navidad"));
            refreshTrayIcon();
            m_tray->setContextMenu(buildMenu());
            connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
                if (r == QSystemTrayIcon::Trigger)
                    setTreeVisible(!m_tree.isVisible());
            });
            m_tray->show();
        }

        connect(qApp, &QCoreApplication::aboutToQuit, this, [this] { m_settings.save(); });
        connect(qobject_cast<DApplication *>(qApp), &DApplication::newInstanceStarted, this, [this] {
            setTreeVisible(true);
            m_tree.raise();
        });
        // Si se conecta o desconecta un monitor, rehacer las capas de nieve.
        auto rebuild = [this] { clearOverlays(); updateOverlays(); };
        connect(qApp, &QGuiApplication::screenAdded, this, rebuild);
        connect(qApp, &QGuiApplication::screenRemoved, this, rebuild);

        setTreeVisible(true);
    }

    ~Controller() override { clearOverlays(); }

private:
    void apply(const TreeSettings &s)
    {
        const bool colorsChanged = s.treeColor != m_settings.treeColor || s.starColor != m_settings.starColor
                || s.lightMode != m_settings.lightMode || s.lightColor != m_settings.lightColor
                || s.treeModel != m_settings.treeModel || s.topper != m_settings.topper
                || s.ornamentStyle != m_settings.ornamentStyle;
        if (s.autostart != m_settings.autostart && !Autostart::setEnabled(s.autostart))
            qWarning("No se pudo cambiar el arranque automático");
        m_settings = s;
        m_settings.autostart = Autostart::isEnabled();
        m_settings.position = m_tree.settings().position;
        m_tree.applySettings(m_settings);
        updateOverlays();
        if (colorsChanged)
            refreshTrayIcon();
        scheduleSave();
    }

    void scheduleSave() { m_saveTimer.start(); }

    void setTreeVisible(bool visible)
    {
        m_tree.setVisible(visible);
        updateOverlays();
    }

    void clearOverlays()
    {
        for (SnowOverlay *o : std::as_const(m_overlays))
            if (o)
                o->close();
        m_overlays.clear();
    }

    // Una capa de nieve por monitor, solo si la nieve de pantalla está activa.
    void updateOverlays()
    {
        const bool wanted = m_settings.screenSnow() && m_tree.isVisible();
        if (!wanted) {
            clearOverlays();
            return;
        }
        if (m_overlays.isEmpty()) {
            for (QScreen *screen : QGuiApplication::screens()) {
                auto *o = new SnowOverlay(screen);
                m_overlays << o;
            }
        }
        for (SnowOverlay *o : std::as_const(m_overlays)) {
            if (!o)
                continue;
            o->setAmount(m_settings.snowAmount);
            if (!o->isVisible())
                o->show();
        }
    }

    void refreshTrayIcon()
    {
        if (!m_tray)
            return;
        QIcon icon;
        for (int sz : { 16, 22, 24, 32, 48, 64 })
            icon.addPixmap(TreeScene::renderIcon(m_settings, sz));
        m_tray->setIcon(icon);
    }

    void showSettings()
    {
        if (!m_dialog) {
            m_dialog = new SettingsDialog;
            m_dialog->setAttribute(Qt::WA_DeleteOnClose);
            connect(m_dialog, &SettingsDialog::settingsChanged, this, &Controller::apply);
        }
        m_dialog->setSettings(m_settings);
        m_dialog->show();
        m_dialog->raise();
        m_dialog->activateWindow();
    }

    void showAbout()
    {
        auto *about = new DAboutDialog;
        about->setAttribute(Qt::WA_DeleteOnClose);
        about->setProductName(tr("Arbolito de Navidad"));
        about->setProductIcon(TreeScene::appIcon());
        about->setVersion(QStringLiteral(APP_VERSION));
        about->setDescription(tr(
            "Un arbolito de Navidad flotante y personalizable para tu escritorio, hecho con Qt6 y DTK6.\n\n"
            "• Arrastra para moverlo\n• Clic para lanzar destellos\n• Doble clic para personalizar\n"
            "• Rueda del ratón para cambiar el tamaño\n\n"
            "Hecho por la comunidad Deepin en Español."));
        about->setWebsiteName(QStringLiteral("Deepin en Español"));
        about->setWebsiteLink(QStringLiteral("https://deepinenespañol.org/"));
        about->setLicense(tr("Arbolito de Navidad es software libre bajo la licencia GPL-3.0 o posterior."));
        about->show();
    }

    QMenu *buildMenu()
    {
        // Se reconstruye cada vez para reflejar el estado actual.
        if (!m_menu) {
            m_menu = new DMenu;
            connect(m_menu, &QMenu::aboutToShow, this, [this] { fillMenu(); });
        }
        fillMenu();
        return m_menu;
    }

    void fillMenu()
    {
        m_menu->clear();
        auto toggle = [this](const QString &text, bool TreeSettings::*member) {
            QAction *a = m_menu->addAction(text);
            a->setCheckable(true);
            a->setChecked(m_settings.*member);
            connect(a, &QAction::toggled, this, [this, member](bool on) {
                TreeSettings s = m_settings;
                s.*member = on;
                apply(s);
                if (m_dialog)
                    m_dialog->setSettings(m_settings);
            });
        };

        m_menu->addAction(tr("Personalizar…"), this, &Controller::showSettings);
        QMenu *modelMenu = m_menu->addMenu(tr("Modelo de árbol"));
        auto *modelGroup = new QActionGroup(modelMenu);
        const QStringList models = TreeSettings::modelNames();
        for (int i = 0; i < models.size(); ++i) {
            QAction *a = modelMenu->addAction(models[i]);
            a->setCheckable(true);
            a->setChecked(m_settings.treeModel == i);
            modelGroup->addAction(a);
            connect(a, &QAction::triggered, this, [this, i] {
                TreeSettings s = m_settings;
                s.setModel(i);
                apply(s);
                if (m_dialog)
                    m_dialog->setSettings(m_settings);
            });
        }
        m_menu->addSeparator();
        toggle(tr("Luces encendidas"), &TreeSettings::lightsOn);
        toggle(tr("Mapache de Deepin"), &TreeSettings::showRaccoon);
        toggle(tr("Nieve"), &TreeSettings::showSnow);
        QMenu *snowMenu = m_menu->addMenu(tr("Dónde cae la nieve"));
        snowMenu->setEnabled(m_settings.showSnow);
        auto *group = new QActionGroup(snowMenu);
        const QStringList modes = { tr("Solo en el arbolito"), tr("En toda la pantalla"),
                                    tr("En el arbolito y la pantalla") };
        for (int i = 0; i < modes.size(); ++i) {
            QAction *a = snowMenu->addAction(modes[i]);
            a->setCheckable(true);
            a->setChecked(m_settings.snowMode == i);
            group->addAction(a);
            connect(a, &QAction::triggered, this, [this, i] {
                TreeSettings s = m_settings;
                s.snowMode = i;
                apply(s);
                if (m_dialog)
                    m_dialog->setSettings(m_settings);
            });
        }
        toggle(tr("Cuenta regresiva"), &TreeSettings::showCountdown);
        m_menu->addSeparator();
        toggle(tr("Siempre encima"), &TreeSettings::alwaysOnTop);
        toggle(tr("Bloquear posición"), &TreeSettings::locked);
        toggle(tr("Iniciar con el sistema"), &TreeSettings::autostart);
        m_menu->addAction(m_tree.isVisible() ? tr("Ocultar arbolito") : tr("Mostrar arbolito"),
                          this, [this] { setTreeVisible(!m_tree.isVisible()); });
        m_menu->addSeparator();
        m_menu->addAction(tr("Acerca de"), this, &Controller::showAbout);
        m_menu->addAction(tr("Salir"), qApp, &QCoreApplication::quit);
    }

    TreeSettings m_settings;
    TreeWidget m_tree;
    QPointer<SettingsDialog> m_dialog;
    QList<QPointer<SnowOverlay>> m_overlays;
    QSystemTrayIcon *m_tray = nullptr;
    DMenu *m_menu = nullptr;
    QTimer m_saveTimer;
};

int main(int argc, char *argv[])
{
    DApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("navidad"));
    app.setApplicationName(QStringLiteral("arbolito-navidad"));
    app.setApplicationVersion(QStringLiteral(APP_VERSION));
    app.setQuitOnLastWindowClosed(false);

    if (!app.setSingleInstance(QStringLiteral("arbolito-navidad")))
        return 0;

    // Traducciones de DTK y, encima, las de la app embebidas en :/translations.
    // El español es el idioma original; si el idioma del sistema no está
    // traducido se usa el inglés.
    app.loadTranslator();
    QTranslator translator;
    if (QLocale().language() != QLocale::Spanish) {
        const bool ok = translator.load(QLocale(), QStringLiteral("arbolito-navidad"), QStringLiteral("_"),
                                        QStringLiteral(":/translations"))
                        || translator.load(QStringLiteral(":/translations/arbolito-navidad_en"));
        if (ok)
            app.installTranslator(&translator);
    }
    app.setApplicationDisplayName(QCoreApplication::translate("main", "Arbolito de Navidad"));
    app.setProductName(QCoreApplication::translate("main", "Arbolito de Navidad"));
    app.setApplicationHomePage(QStringLiteral("https://deepinenespañol.org/"));
    app.setApplicationLicense(QStringLiteral("GPL-3.0+"));

    app.setWindowIcon(TreeScene::appIcon());

    Controller controller;
    return app.exec();
}

#include "main.moc"
