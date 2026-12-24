#include "autostart.h"
#include "fireworks.h"
#include "musicbox.h"
#include "postcard.h"
#include "season.h"
#include "settingsdialog.h"
#include "snowoverlay.h"
#include "treesettings.h"
#include "treewidget.h"

#include <DAboutDialog>
#include <DApplication>
#include <DDialog>
#include <DMenu>

#include <QAction>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QJsonDocument>
#include <QSettings>
#include <QStandardPaths>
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
            m_settings = withBookkeeping(s);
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

        // Reloj de las fiestas: Año Nuevo a medianoche, días de fiesta, guardar el árbol
        m_clockTimer.setInterval(1000);
        connect(&m_clockTimer, &QTimer::timeout, this, &Controller::checkDate);
        m_clockTimer.start();
        m_wasOldYear = isLastDayOfYear(Season::now());
        QTimer::singleShot(4000, this, &Controller::maybeOfferPackAway);

        setTreeVisible(true);
    }

    ~Controller() override
    {
        clearOverlays();
        for (FireworksOverlay *o : std::as_const(m_fireworks))
            if (o)
                o->close();
    }

private:
    void apply(const TreeSettings &s)
    {
        const bool colorsChanged = s.treeColor != m_settings.treeColor || s.starColor != m_settings.starColor
                || s.lightMode != m_settings.lightMode || s.lightColor != m_settings.lightColor
                || s.treeModel != m_settings.treeModel || s.topper != m_settings.topper
                || s.ornamentStyle != m_settings.ornamentStyle;
        if (s.autostart != m_settings.autostart && !Autostart::setEnabled(s.autostart))
            qWarning("No se pudo cambiar el arranque automático");
        m_settings = withBookkeeping(s);
        m_settings.autostart = Autostart::isEnabled();
        m_settings.position = m_tree.settings().position;
        m_tree.applySettings(m_settings);
        updateOverlays();
        updateMusic();
        if (colorsChanged)
            refreshTrayIcon();
        scheduleSave();
    }

    void scheduleSave() { m_saveTimer.start(); }

    // Las copias de la configuración (diálogo, ventana) no llevan al día lo que
    // anota el controlador sobre las fiestas.
    TreeSettings withBookkeeping(TreeSettings s) const
    {
        s.lastHoliday = m_settings.lastHoliday;
        s.packPromptYear = m_settings.packPromptYear;
        s.packedUntil = m_settings.packedUntil;
        return s;
    }

    void setTreeVisible(bool visible)
    {
        m_tree.setVisible(visible);
        updateOverlays();
        updateMusic();
    }

    void updateMusic()
    {
        m_music.setMelody(m_settings.melody);
        m_music.setVolume(m_settings.musicVolume);
        m_music.setEnabled(m_settings.music && m_tree.isVisible());
    }

    static bool isLastDayOfYear(const QDateTime &now)
    {
        return now.date().month() == 12 && now.date().day() == 31;
    }

    // Fuegos artificiales en todas las pantallas (y unos cuantos en el árbol)
    void showFireworks(double seconds)
    {
        m_fireworks.removeAll(nullptr);
        if (m_fireworks.isEmpty())
            for (QScreen *screen : QGuiApplication::screens())
                m_fireworks << new FireworksOverlay(screen);
        for (FireworksOverlay *o : std::as_const(m_fireworks))
            if (o)
                o->start(seconds);
        m_tree.celebrate();
    }

    void checkDate()
    {
        const QDateTime now = Season::now();
        const bool oldYear = isLastDayOfYear(now);
        // ¡Feliz Año Nuevo! El espectáculo empieza justo a medianoche
        if (m_wasOldYear && !oldYear && m_settings.seasonal && m_tree.isVisible())
            showFireworks(90);
        m_wasOldYear = oldYear;

        const QDate today = now.date();
        if (!Season::isPackAwayTime(today) && m_settings.lastHoliday != today) {
            m_settings.lastHoliday = today;
            scheduleSave();
        }
        if (today != m_lastCheckedDay) {
            if (m_lastCheckedDay.isValid())
                maybeOfferPackAway();
            m_lastCheckedDay = today;
        }
    }

    // Pasado el Día de Reyes, ofrecer guardar el árbol hasta diciembre (una vez al año,
    // y solo si estuvo puesto estas fiestas: no a quien lo instala en marzo).
    void maybeOfferPackAway()
    {
        const QDate today = Season::now().date();
        if (!Season::isPackAwayTime(today) || m_packDialog || m_settings.packPromptYear == today.year()
            || !m_settings.lastHoliday.isValid() || m_settings.lastHoliday.daysTo(today) > 330
            || !m_tree.isVisible())
            return;
        m_settings.packPromptYear = today.year();
        scheduleSave();

        m_packDialog = new DDialog(tr("Ya pasó el Día de Reyes"),
                                   tr("¿Guardamos el arbolito hasta el próximo diciembre?\n"
                                      "Se cerrará y volverá solo el 1 de diciembre al iniciar la sesión."));
        m_packDialog->setAttribute(Qt::WA_DeleteOnClose);
        m_packDialog->setIcon(TreeScene::appIcon());
        m_packDialog->addButton(tr("Dejarlo puesto"));
        m_packDialog->addButton(tr("Guardar hasta diciembre"), true, DDialog::ButtonRecommend);
        connect(m_packDialog, &DDialog::buttonClicked, this, [this](int index) {
            if (index == 1)
                packAway();
        });
        m_packDialog->show();
    }

    void packAway()
    {
        m_settings.packedUntil = Season::unpackDate(Season::now().date());
        if (!Autostart::setEnabled(true))
            qWarning("No se pudo activar el arranque automático");
        m_settings.autostart = Autostart::isEnabled();
        m_settings.save();
        qApp->quit();
    }

    QString documentsDir(QStandardPaths::StandardLocation where) const
    {
        const QString dir = QStandardPaths::writableLocation(where);
        return dir.isEmpty() ? QDir::homePath() : dir;
    }

    void notify(const QString &title, const QString &text, bool error = false)
    {
        if (!error && m_tray && m_tray->isVisible() && QSystemTrayIcon::supportsMessages()) {
            m_tray->showMessage(title, text, TreeScene::appIcon());
            return;
        }
        auto *d = new DDialog(title, text);
        d->setAttribute(Qt::WA_DeleteOnClose);
        d->setIcon(TreeScene::appIcon());
        d->addButton(tr("Aceptar"), true, DDialog::ButtonRecommend);
        d->show();
    }

    void savePostcard()
    {
        const QString path = QFileDialog::getSaveFileName(
                nullptr, tr("Guardar postal"),
                documentsDir(QStandardPaths::PicturesLocation) + QStringLiteral("/postal-navidad.png"),
                tr("Imagen PNG (*.png)"));
        if (path.isEmpty())
            return;
        if (Postcard::save(m_settings, path))
            notify(tr("Postal guardada"), QDir::toNativeSeparators(path));
        else
            notify(tr("No se pudo guardar la postal"), QDir::toNativeSeparators(path), true);
    }

    void exportDecoration()
    {
        const QString path = QFileDialog::getSaveFileName(
                nullptr, tr("Exportar decoración"),
                documentsDir(QStandardPaths::DocumentsLocation) + QStringLiteral("/mi-arbolito.json"),
                tr("Decoración del arbolito (*.json)"));
        if (path.isEmpty())
            return;
        QFile f(path);
        const QByteArray json = QJsonDocument(m_settings.exportDecoration()).toJson();
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(json) == json.size())
            notify(tr("Decoración exportada"), QDir::toNativeSeparators(path));
        else
            notify(tr("No se pudo exportar la decoración"), f.errorString(), true);
    }

    void importDecoration()
    {
        const QString path = QFileDialog::getOpenFileName(
                nullptr, tr("Importar decoración"), documentsDir(QStandardPaths::DocumentsLocation),
                tr("Decoración del arbolito (*.json)"));
        if (path.isEmpty())
            return;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            notify(tr("No se pudo importar la decoración"), f.errorString(), true);
            return;
        }
        QJsonParseError err;
        const QJsonDocument doc = QJsonDocument::fromJson(f.read(4 * 1024 * 1024), &err);
        TreeSettings s = m_settings;
        QString why;
        if (!doc.isObject()) {
            notify(tr("No se pudo importar la decoración"), err.errorString(), true);
            return;
        }
        if (!s.importDecoration(doc.object(), &why)) {
            notify(tr("No se pudo importar la decoración"), why, true);
            return;
        }
        apply(s);
        if (m_dialog)
            m_dialog->setSettings(m_settings);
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
            connect(m_dialog, &SettingsDialog::fireworksRequested, this, [this] { showFireworks(12); });
            connect(m_dialog, &SettingsDialog::postcardRequested, this, &Controller::savePostcard);
            connect(m_dialog, &SettingsDialog::exportRequested, this, &Controller::exportDecoration);
            connect(m_dialog, &SettingsDialog::importRequested, this, &Controller::importDecoration);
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
        toggle(tr("Caja de música"), &TreeSettings::music);
        m_menu->addAction(tr("Fuegos artificiales"), this, [this] { showFireworks(12); });
        QMenu *share = m_menu->addMenu(tr("Compartir"));
        share->addAction(tr("Guardar postal…"), this, &Controller::savePostcard);
        share->addAction(tr("Exportar decoración…"), this, &Controller::exportDecoration);
        share->addAction(tr("Importar decoración…"), this, &Controller::importDecoration);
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
    QList<QPointer<FireworksOverlay>> m_fireworks;
    QSystemTrayIcon *m_tray = nullptr;
    DMenu *m_menu = nullptr;
    QTimer m_saveTimer;
    QTimer m_clockTimer;
    MusicBox m_music;
    bool m_wasOldYear = false;
    QDate m_lastCheckedDay;
    QPointer<DDialog> m_packDialog;
};

int main(int argc, char *argv[])
{
    DApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("navidad"));
    app.setApplicationName(QStringLiteral("arbolito-navidad"));
    app.setApplicationVersion(QStringLiteral(APP_VERSION));
    app.setQuitOnLastWindowClosed(false);

    // Guardado hasta diciembre: al iniciar la sesión no sale. Si se abre a mano,
    // se vuelve a poner.
    {
        QSettings st;
        const QDate until = st.value(QStringLiteral("season/packedUntil")).toDate();
        if (until.isValid()) {
            if (app.arguments().contains(QLatin1String(Autostart::kArgument)) && Season::now().date() < until)
                return 0;
            st.remove(QStringLiteral("season/packedUntil"));
        }
    }

    if (!app.setSingleInstance(QStringLiteral("arbolito-navidad")))
        return 0;
    Autostart::refresh();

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
