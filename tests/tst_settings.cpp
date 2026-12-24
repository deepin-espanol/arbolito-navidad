#include "treesettings.h"

#include <QTest>

// La decoración se guarda por modelo y cada modelo arranca con su preset.
class TestSettings : public QObject
{
    Q_OBJECT
private slots:
    void presets()
    {
        TreeSettings s;
        s.setModel(TreeSettings::ModeloDeepin);
        QCOMPARE(s.topper, int(TreeSettings::PuntaLogoDeepin));
        QVERIFY(s.showRaccoon);
        s.setModel(TreeSettings::ModeloNevado);
        QVERIFY(s.branchSnow);
        QVERIFY(s.groundSnow);
    }

    void profilePerModel()
    {
        TreeSettings s;
        s.treeColor = QColor("#123456");
        s.ornamentCount = 7;
        s.setModel(TreeSettings::ModeloRealista);
        QCOMPARE(s.treeColor, QColor("#2e5e3e"));       // preset del Realista
        s.ornamentCount = 20;
        s.setModel(TreeSettings::ModeloClasico);
        QCOMPARE(s.treeColor, QColor("#123456"));       // vuelve lo que tenía el Clásico
        QCOMPARE(s.ornamentCount, 7);
        s.setModel(TreeSettings::ModeloRealista);
        QCOMPARE(s.ornamentCount, 20);                  // y el Realista conserva lo suyo
    }

    void commonOptionsAreShared()
    {
        TreeSettings s;
        s.message = QStringLiteral("Hola");
        s.snowAmount = 150;
        s.setModel(TreeSettings::ModeloPixel);
        QCOMPARE(s.message, QStringLiteral("Hola"));
        QCOMPARE(s.snowAmount, 150);
    }

    void resetOnlyTouchesCurrentModel()
    {
        TreeSettings s;
        s.setModel(TreeSettings::ModeloDeepin);
        s.textColor = Qt::red;
        s.message = QStringLiteral("Hola");
        s.resetDecoration();
        QCOMPARE(s.textColor, QColor("#42a5f5"));       // preset del Deepin
        QCOMPARE(s.message, QStringLiteral("Hola"));    // lo común no se toca
    }
};

QTEST_GUILESS_MAIN(TestSettings)
#include "tst_settings.moc"
