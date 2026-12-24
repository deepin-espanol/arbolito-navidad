#include "settingsdialog.h"
#include "musicbox.h"
#include "treewidget.h"

#include <DButtonBox>
#include <DFontSizeManager>
#include <DPalette>
#include <DLabel>
#include <DLineEdit>
#include <DSlider>
#include <DSwitchButton>

#include <QColorDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QStackedWidget>
#include <QVBoxLayout>

DWIDGET_USE_NAMESPACE

namespace {

struct Theme {
    const char *name;
    QColor tree, star, text;
    int lightMode;
};

const Theme kThemes[] = {
    { QT_TRANSLATE_NOOP("SettingsDialog", "Clásico"), QColor("#1f7a3a"), QColor("#ffd700"), QColor("#e53935"), TreeSettings::Multicolor },
    { QT_TRANSLATE_NOOP("SettingsDialog", "Nevado"), QColor("#cfe3e6"), QColor("#e0f7ff"), QColor("#4fc3f7"), TreeSettings::Frias },
    { QT_TRANSLATE_NOOP("SettingsDialog", "Rosa"), QColor("#d81b60"), QColor("#ffd54f"), QColor("#ff80ab"), TreeSettings::Calidas },
    { QT_TRANSLATE_NOOP("SettingsDialog", "Noche azul"), QColor("#1a3a6b"), QColor("#ffffff"), QColor("#90caf9"), TreeSettings::Frias },
    { QT_TRANSLATE_NOOP("SettingsDialog", "Dorado"), QColor("#9c7a1c"), QColor("#fff3c4"), QColor("#ffca28"), TreeSettings::Calidas },
};

} // namespace

SettingsDialog::SettingsDialog(QWidget *parent)
    : DDialog(parent)
{
    setTitle(tr("Personaliza tu arbolito"));
    setIcon(TreeScene::appIcon());
    setOnButtonClickedClose(false);
    setModal(false);

    auto *content = new QWidget(this);
    content->setMinimumWidth(600);
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(0, 6, 0, 0);

    auto *box = new DButtonBox(content);
    QList<DButtonBoxButton *> tabs = {
        new DButtonBoxButton(tr("Árbol")),
        new DButtonBoxButton(tr("Adornos")),
        new DButtonBoxButton(tr("Bolas")),
        new DButtonBoxButton(tr("Luces y nieve")),
        new DButtonBoxButton(tr("Texto y ventana")),
        new DButtonBoxButton(tr("Fiestas")),
    };
    box->setButtonList(tabs, true);
    tabs.first()->setChecked(true);

    auto *stack = new QStackedWidget(content);
    for (int i = 0; i < tabs.size(); ++i)
        connect(tabs[i], &QAbstractButton::clicked, stack, [stack, i] { stack->setCurrentIndex(i); });

    v->addWidget(box, 0, Qt::AlignHCenter);
    v->addSpacing(10);
    v->addWidget(stack);

    auto newPage = [stack] {
        auto *w = new QWidget(stack);
        auto *f = new QFormLayout(w);
        f->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        f->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        f->setVerticalSpacing(10);
        f->setHorizontalSpacing(18);
        stack->addWidget(w);
        return f;
    };

    // ── Página 1: Árbol ─────────────────────────────
    QFormLayout *f1 = newPage();
    auto *themes = new QWidget;
    auto *th = new QHBoxLayout(themes);
    th->setContentsMargins(0, 0, 0, 0);
    th->setSpacing(4);
    for (const Theme &t : kThemes) {
        auto *b = new QPushButton(tr(t.name));
        QPixmap sw(14, 14);
        sw.fill(Qt::transparent);
        {
            QPainter p(&sw);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(t.tree.darker(160));
            p.setBrush(t.tree);
            p.drawEllipse(QRectF(1, 1, 12, 12));
        }
        b->setIcon(QIcon(sw));
        connect(b, &QPushButton::clicked, this, [this, t] {
            m_s.treeColor = t.tree;
            m_s.starColor = t.star;
            m_s.textColor = t.text;
            m_s.lightMode = t.lightMode;
            syncWidgets();
            changed();
        });
        th->addWidget(b);
    }
    auto *model = new QComboBox;
    model->addItems(TreeSettings::modelNames());
    connect(model, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_syncing)
            return;
        m_s.setModel(i);   // guarda la decoración del modelo anterior y trae la de este
        syncWidgets();
        changed();
    });
    m_syncers << [this, model] { model->setCurrentIndex(m_s.treeModel); };
    f1->addRow(tr("Modelo"), model);
    auto *hint = new DLabel(tr("Cada modelo guarda su propia decoración: lo que cambies aquí "
                                           "y en las demás pestañas es solo para este árbol."));
    hint->setWordWrap(true);
    DFontSizeManager::instance()->bind(hint, DFontSizeManager::T8);
    hint->setForegroundRole(DPalette::TextTips);
    f1->addRow(hint);
    f1->addRow(tr("Temas rápidos"), themes);
    f1->addRow(tr("Color del árbol"), makeColorButton(&TreeSettings::treeColor));
    f1->addRow(tr("Color del tronco"), makeColorButton(&TreeSettings::trunkColor));

    // Opciones propias de cada modelo (solo se muestran las del modelo elegido)
    QWidget *branchSnow = makeSwitch(&TreeSettings::branchSnow);
    f1->addRow(tr("Nieve en las ramas"), branchSnow);
    QWidget *spin = makeSlider(&TreeSettings::spiralSpeed, 0, 10, 1);
    f1->addRow(tr("Velocidad de giro"), spin);
    QWidget *pixel = makeSlider(&TreeSettings::pixelSize, 3, 8, 1);
    f1->addRow(tr("Tamaño del píxel"), pixel);
    QWidget *needles = makeSlider(&TreeSettings::needleDensity, 50, 150, 10);
    f1->addRow(tr("Densidad de ramas (%)"), needles);
    m_syncers << [this, f1, branchSnow, spin, pixel, needles] {
        f1->setRowVisible(branchSnow, m_s.isTierModel());
        f1->setRowVisible(spin, m_s.treeModel == TreeSettings::ModeloEspiral);
        f1->setRowVisible(pixel, m_s.treeModel == TreeSettings::ModeloPixel);
        f1->setRowVisible(needles, m_s.treeModel == TreeSettings::ModeloRealista);
    };

    // ── Página 2: Adornos ───────────────────────────
    QFormLayout *fa = newPage();
    fa->addRow(tr("Adorno de la punta"), makeSwitch(&TreeSettings::showStar));
    auto *topper = new QComboBox;
    topper->addItems({ tr("Estrella"), tr("Logo de Deepin") });
    connect(topper, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_syncing)
            return;
        m_s.topper = i;
        changed();
    });
    m_syncers << [this, topper] { topper->setCurrentIndex(m_s.topper); };
    fa->addRow(tr("Tipo de punta"), topper);
    fa->addRow(tr("Color de la punta"), makeColorButton(&TreeSettings::starColor));
    fa->addRow(tr("Guirnalda"), makeSwitch(&TreeSettings::showGarland));
    fa->addRow(tr("Color de la guirnalda"), makeColorButton(&TreeSettings::garlandColor));
    fa->addRow(tr("Regalos"), makeSwitch(&TreeSettings::showGifts));
    auto *giftMode = new QComboBox;
    giftMode->addItems({ tr("Multicolor"), tr("Un solo color") });
    fa->addRow(tr("Colores de los regalos"), giftMode);
    QPushButton *giftColor = makeColorButton(&TreeSettings::giftColor);
    fa->addRow(tr("Color de los regalos"), giftColor);
    connect(giftMode, &QComboBox::currentIndexChanged, this, [this, giftColor](int i) {
        giftColor->setEnabled(i == 1);
        if (m_syncing)
            return;
        m_s.giftsMulticolor = (i == 0);
        changed();
    });
    m_syncers << [this, giftMode, giftColor] {
        giftMode->setCurrentIndex(m_s.giftsMulticolor ? 0 : 1);
        giftColor->setEnabled(!m_s.giftsMulticolor);
    };
    fa->addRow(tr("Nieve en el suelo"), makeSwitch(&TreeSettings::groundSnow));
    fa->addRow(tr("Mapache de Deepin al pie"), makeSwitch(&TreeSettings::showRaccoon));

    // ── Página 3: Bolas ─────────────────────────────
    QFormLayout *fb = newPage();
    fb->addRow(tr("Mostrar bolas"), makeSwitch(&TreeSettings::showOrnaments));
    auto *style = new QComboBox;
    style->addItems({ tr("Deepin: logo + mapache + clásicas"), tr("Logo de Deepin"),
                      tr("Mapache de Deepin"), tr("Clásicas de colores"),
                      tr("Mi propia imagen") });
    fb->addRow(tr("Estilo"), style);
    fb->addRow(tr("Cantidad"), makeSlider(&TreeSettings::ornamentCount, 0, 30, 1));
    fb->addRow(tr("Tamaño (%)"), makeSlider(&TreeSettings::ornamentSize, 60, 180, 10));

    auto *colorMode = new QComboBox;
    colorMode->addItems({ tr("Multicolor"), tr("Un solo color") });
    fb->addRow(tr("Bolas clásicas"), colorMode);
    QPushButton *ornColor = makeColorButton(&TreeSettings::ornamentColor);
    fb->addRow(tr("Color de las clásicas"), ornColor);

    auto *imgRow = new QWidget;
    auto *ih = new QHBoxLayout(imgRow);
    ih->setContentsMargins(0, 0, 0, 0);
    auto *pickImg = new QPushButton(tr("Elegir imagen…"));
    auto *clearImg = new QPushButton(tr("Quitar"));
    auto *imgName = new DLabel;
    imgName->setElideMode(Qt::ElideMiddle);
    imgName->setMinimumWidth(80);
    ih->addWidget(pickImg);
    ih->addWidget(clearImg);
    ih->addWidget(imgName, 1);
    fb->addRow(tr("Imagen propia"), imgRow);

    connect(style, &QComboBox::currentIndexChanged, this, [this, pickImg](int i) {
        if (m_syncing)
            return;
        m_s.ornamentStyle = i;
        changed();
        if (i == TreeSettings::BolasImagen && m_s.ornamentImage.isEmpty())
            pickImg->click();   // sin imagen todavía: pedirla
    });
    connect(colorMode, &QComboBox::currentIndexChanged, this, [this, ornColor](int i) {
        ornColor->setEnabled(i == 1);
        if (m_syncing)
            return;
        m_s.ornamentMulticolor = (i == 0);
        changed();
    });
    connect(pickImg, &QPushButton::clicked, this, [this] {
        const QString start = m_s.ornamentImage.isEmpty() ? QDir::homePath() : QFileInfo(m_s.ornamentImage).absolutePath();
        const QString file = QFileDialog::getOpenFileName(this, tr("Elige una imagen para las bolas"), start,
                                                          tr("Imágenes (*.png *.jpg *.jpeg *.webp *.bmp *.svg)"));
        if (file.isEmpty())
            return;
        m_s.ornamentImage = file;
        m_s.ornamentStyle = TreeSettings::BolasImagen;
        syncWidgets();
        changed();
    });
    connect(clearImg, &QPushButton::clicked, this, [this] {
        m_s.ornamentImage.clear();
        if (m_s.ornamentStyle == TreeSettings::BolasImagen)
            m_s.ornamentStyle = TreeSettings::BolasMezcla;
        syncWidgets();
        changed();
    });
    m_syncers << [this, style, colorMode, ornColor, imgName, clearImg] {
        style->setCurrentIndex(m_s.ornamentStyle);
        colorMode->setCurrentIndex(m_s.ornamentMulticolor ? 0 : 1);
        ornColor->setEnabled(!m_s.ornamentMulticolor);
        imgName->setText(m_s.ornamentImage.isEmpty() ? tr("(ninguna)")
                                                     : QFileInfo(m_s.ornamentImage).fileName());
        clearImg->setEnabled(!m_s.ornamentImage.isEmpty());
    };

    // ── Página 4: Luces y nieve ─────────────────────
    QFormLayout *f2 = newPage();
    f2->addRow(tr("Luces encendidas"), makeSwitch(&TreeSettings::lightsOn));
    m_lightMode = new QComboBox;
    m_lightMode->addItems({ tr("Multicolor"), tr("Cálidas"),
                            tr("Frías"), tr("Un solo color") });
    connect(m_lightMode, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_syncing)
            return;
        m_s.lightMode = i;
        m_lightColorBtn->setEnabled(i == TreeSettings::ColorUnico);
        changed();
    });
    m_syncers << [this] {
        m_lightMode->setCurrentIndex(m_s.lightMode);
        m_lightColorBtn->setEnabled(m_s.lightMode == TreeSettings::ColorUnico);
    };
    f2->addRow(tr("Tipo de luces"), m_lightMode);
    m_lightColorBtn = makeColorButton(&TreeSettings::lightColor);
    f2->addRow(tr("Color de las luces"), m_lightColorBtn);
    f2->addRow(tr("Cantidad de luces"), makeSlider(&TreeSettings::lightCount, 0, 120, 5));
    f2->addRow(tr("Velocidad de parpadeo"), makeSlider(&TreeSettings::blinkSpeed, 1, 10, 1));
    f2->addRow(tr("Nieve"), makeSwitch(&TreeSettings::showSnow));
    auto *snowMode = new QComboBox;
    snowMode->addItems({ tr("Solo en el arbolito"), tr("En toda la pantalla"),
                         tr("En el arbolito y la pantalla") });
    connect(snowMode, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_syncing)
            return;
        m_s.snowMode = i;
        changed();
    });
    m_syncers << [this, snowMode] { snowMode->setCurrentIndex(m_s.snowMode); };
    f2->addRow(tr("Dónde cae la nieve"), snowMode);
    f2->addRow(tr("Cantidad de nieve"), makeSlider(&TreeSettings::snowAmount, 0, 200, 10));

    // ── Página 5: Texto y ventana ───────────────────
    QFormLayout *f3 = newPage();
    m_message = new DLineEdit;
    m_message->setPlaceholderText(tr("Escribe tu mensaje navideño"));
    m_message->lineEdit()->setMaxLength(40);
    m_message->setClearButtonEnabled(true);
    connect(m_message, &DLineEdit::textChanged, this, [this](const QString &t) {
        if (m_syncing)
            return;
        m_s.message = t;
        changed();
    });
    m_syncers << [this] {
        if (m_message->text() != m_s.message)
            m_message->setText(m_s.message);
    };
    f3->addRow(tr("Mensaje"), m_message);
    f3->addRow(tr("Color del mensaje"), makeColorButton(&TreeSettings::textColor));
    f3->addRow(tr("Cuenta regresiva"), makeSwitch(&TreeSettings::showCountdown));
    f3->addRow(tr("Tamaño (%)"), makeSlider(&TreeSettings::scale, 50, 250, 10));
    f3->addRow(tr("Opacidad (%)"), makeSlider(&TreeSettings::opacity, 20, 100, 5));
    f3->addRow(tr("Siempre encima"), makeSwitch(&TreeSettings::alwaysOnTop));
    f3->addRow(tr("Bloquear posición"), makeSwitch(&TreeSettings::locked));
    f3->addRow(tr("Iniciar con el sistema"), makeSwitch(&TreeSettings::autostart));

    // ── Página 6: Fiestas ───────────────────────────
    QFormLayout *f4 = newPage();
    f4->addRow(tr("Año Nuevo y Reyes"), makeSwitch(&TreeSettings::seasonal));
    auto *seasonHint = new DLabel(tr("Fuegos artificiales el 1 de enero y, del 2 al 6, la estrella de Belén "
                                     "y las coronas de los Reyes Magos."));
    seasonHint->setWordWrap(true);
    DFontSizeManager::instance()->bind(seasonHint, DFontSizeManager::T8);
    f4->addRow(seasonHint);
    f4->addRow(tr("Calendario de adviento"), makeSwitch(&TreeSettings::adventCalendar));
    auto *adventHint = new DLabel(tr("En diciembre aparece una bola nueva cada día hasta Nochebuena."));
    adventHint->setWordWrap(true);
    DFontSizeManager::instance()->bind(adventHint, DFontSizeManager::T8);
    f4->addRow(adventHint);
    f4->addRow(tr("Caja de música"), makeSwitch(&TreeSettings::music));
    auto *melody = new QComboBox;
    melody->addItems(MusicBox::melodyNames());
    connect(melody, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_syncing)
            return;
        m_s.melody = i;
        changed();
    });
    m_syncers << [this, melody] { melody->setCurrentIndex(m_s.melody); };
    f4->addRow(tr("Villancico"), melody);
    f4->addRow(tr("Volumen"), makeSlider(&TreeSettings::musicVolume, 0, 100, 5));

    auto *actions = new QWidget;
    auto *ah = new QHBoxLayout(actions);
    ah->setContentsMargins(0, 6, 0, 0);
    auto addAction = [this, ah](const QString &text, void (SettingsDialog::*signal)()) {
        auto *b = new QPushButton(text);
        connect(b, &QPushButton::clicked, this, signal);
        ah->addWidget(b);
    };
    addAction(tr("Fuegos artificiales"), &SettingsDialog::fireworksRequested);
    addAction(tr("Guardar postal…"), &SettingsDialog::postcardRequested);
    addAction(tr("Exportar…"), &SettingsDialog::exportRequested);
    addAction(tr("Importar…"), &SettingsDialog::importRequested);
    f4->addRow(actions);

    addContent(content);
    addButton(tr("Restablecer este árbol"));
    addButton(tr("Listo"), true, DDialog::ButtonRecommend);
    connect(this, &DDialog::buttonClicked, this, [this](int index, const QString &) {
        if (index == 0) {
            m_s.resetDecoration();
            syncWidgets();
            changed();
        } else {
            close();
        }
    });

    syncWidgets();
}

void SettingsDialog::setSettings(const TreeSettings &s)
{
    m_s = s;
    syncWidgets();
}

void SettingsDialog::syncWidgets()
{
    m_syncing = true;
    for (const auto &f : std::as_const(m_syncers))
        f();
    m_syncing = false;
}

void SettingsDialog::changed()
{
    if (!m_syncing)
        emit settingsChanged(m_s);
}

void SettingsDialog::refreshColorButton(QPushButton *b, const QColor &c)
{
    QPixmap pm(28, 16);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(c.darker(170));
    p.setBrush(c);
    p.drawRoundedRect(QRectF(0.5, 0.5, 27, 15), 4, 4);
    p.end();
    b->setIcon(QIcon(pm));
    b->setIconSize(pm.size());
    b->setText(c.name().toUpper());
}

QPushButton *SettingsDialog::makeColorButton(QColor TreeSettings::*member)
{
    auto *b = new QPushButton;
    b->setMinimumWidth(130);
    connect(b, &QPushButton::clicked, this, [this, b, member] {
        const QColor original = m_s.*member;
        auto *dlg = new QColorDialog(original, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->setWindowTitle(tr("Elige un color"));
        connect(dlg, &QColorDialog::currentColorChanged, this, [this, b, member](const QColor &c) {
            if (!c.isValid())
                return;
            m_s.*member = c;
            refreshColorButton(b, c);
            changed();
        });
        connect(dlg, &QDialog::rejected, this, [this, b, member, original] {
            m_s.*member = original;
            refreshColorButton(b, original);
            changed();
        });
        dlg->open();
    });
    m_syncers << [this, b, member] { refreshColorButton(b, m_s.*member); };
    return b;
}

DSwitchButton *SettingsDialog::makeSwitch(bool TreeSettings::*member)
{
    auto *sw = new DSwitchButton;
    connect(sw, &DSwitchButton::checkedChanged, this, [this, member](bool on) {
        if (m_syncing)
            return;
        m_s.*member = on;
        changed();
    });
    m_syncers << [this, sw, member] { sw->setChecked(m_s.*member); };
    return sw;
}

QWidget *SettingsDialog::makeSlider(int TreeSettings::*member, int min, int max, int step)
{
    auto *w = new QWidget;
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    auto *slider = new DSlider(Qt::Horizontal);
    slider->setMinimum(min);
    slider->setMaximum(max);
    slider->setPageStep(step);
    slider->slider()->setSingleStep(step);
    auto *label = new DLabel;
    label->setMinimumWidth(34);
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    h->addWidget(slider, 1);
    h->addWidget(label);

    connect(slider, &DSlider::valueChanged, this, [this, label, member](int value) {
        label->setText(QString::number(value));
        if (m_syncing)
            return;
        m_s.*member = value;
        changed();
    });
    m_syncers << [this, slider, label, member] {
        slider->setValue(m_s.*member);
        label->setText(QString::number(m_s.*member));
    };
    return w;
}
