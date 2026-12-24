#include "treesettings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonObject>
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

    void exportImportRoundTrip()
    {
        TreeSettings a;
        a.setModel(TreeSettings::ModeloAlto);
        a.treeColor = QColor("#0a4d2c");
        a.lightMode = TreeSettings::ColorUnico;
        a.lightColor = QColor("#ff00aa");
        a.ornamentCount = 22;
        a.showRaccoon = true;
        a.message = QStringLiteral("¡Hola!");
        const QJsonObject json = a.exportDecoration();

        TreeSettings b;
        b.snowAmount = 123;
        QString error;
        QVERIFY2(b.importDecoration(json, &error), qPrintable(error));
        QCOMPARE(b.treeModel, int(TreeSettings::ModeloAlto));
        QCOMPARE(b.treeColor, QColor("#0a4d2c"));
        QCOMPARE(b.lightMode, int(TreeSettings::ColorUnico));
        QCOMPARE(b.lightColor, QColor("#ff00aa"));
        QCOMPARE(b.ornamentCount, 22);
        QVERIFY(b.showRaccoon);
        QCOMPARE(b.message, QStringLiteral("¡Hola!"));
        QCOMPARE(b.snowAmount, 123);   // lo que no es decoración no cambia
        QCOMPARE(b.decoration(), a.decoration());
    }

    void importRejectsOtherFiles()
    {
        TreeSettings s;
        QString error;
        QVERIFY(!s.importDecoration(QJsonObject { { "foo", 1 } }, &error));
        QVERIFY(!error.isEmpty());
        QJsonObject json = s.exportDecoration();
        json["model"] = 99;
        QVERIFY(!s.importDecoration(json, &error));
        QCOMPARE(s.treeModel, int(TreeSettings::ModeloClasico));
    }

    void importClampsValues()
    {
        TreeSettings s;
        QJsonObject json = s.exportDecoration();
        QJsonObject deco = json["decoration"].toObject();
        deco["lightCount"] = 9999;
        deco["ornamentSize"] = -5;
        deco["treeColor"] = "no es un color";
        deco["showStar"] = "sí";   // tipo equivocado: se ignora
        json["decoration"] = deco;
        QVERIFY(s.importDecoration(json));
        QCOMPARE(s.lightCount, 120);
        QCOMPARE(s.ornamentSize, 60);
        QCOMPARE(s.treeColor, TreeSettings().treeColor);
        QVERIFY(s.showStar);
    }

    void importCarriesTheImage()
    {
        QImage img(64, 48, QImage::Format_RGB32);
        img.fill(QColor("#3366cc"));
        const QString src = QDir::temp().filePath(QStringLiteral("arbolito-test-bola.png"));
        QVERIFY(img.save(src));
        TreeSettings a;
        a.ornamentStyle = TreeSettings::BolasImagen;
        a.ornamentImage = src;
        const QJsonObject json = a.exportDecoration();
        QFile::remove(src);
        QVERIFY(json.contains("ornamentImage"));

        TreeSettings b;
        QVERIFY(b.importDecoration(json));
        QCOMPARE(b.ornamentStyle, int(TreeSettings::BolasImagen));
        QVERIFY(QFileInfo::exists(b.ornamentImage));
        QCOMPARE(QImage(b.ornamentImage).pixelColor(10, 10), QColor("#3366cc"));
    }
};

QTEST_GUILESS_MAIN(TestSettings)
#include "tst_settings.moc"
