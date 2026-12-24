#pragma once

#include "treesettings.h"

#include <DDialog>

#include <functional>

DWIDGET_BEGIN_NAMESPACE
class DSwitchButton;
class DSlider;
class DLineEdit;
DWIDGET_END_NAMESPACE

class QComboBox;
class QPushButton;
class QStackedWidget;
class QFormLayout;

class SettingsDialog : public DTK_WIDGET_NAMESPACE::DDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget *parent = nullptr);
    void setSettings(const TreeSettings &s);

signals:
    void settingsChanged(const TreeSettings &s);
    void fireworksRequested();
    void postcardRequested();
    void exportRequested();
    void importRequested();

private:
    QPushButton *makeColorButton(QColor TreeSettings::*member);
    DTK_WIDGET_NAMESPACE::DSwitchButton *makeSwitch(bool TreeSettings::*member);
    QWidget *makeSlider(int TreeSettings::*member, int min, int max, int step);
    void refreshColorButton(QPushButton *b, const QColor &c);
    void syncWidgets();
    void changed();

    TreeSettings m_s;
    bool m_syncing = false;

    QList<std::function<void()>> m_syncers;   // copian m_s → widgets
    QComboBox *m_lightMode = nullptr;
    QPushButton *m_lightColorBtn = nullptr;
    DTK_WIDGET_NAMESPACE::DLineEdit *m_message = nullptr;
};
