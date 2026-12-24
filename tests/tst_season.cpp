#include "season.h"

#include <QRegularExpression>
#include <QTest>

// Cuenta regresiva en español (sin traductor instalado: el texto original).
class TestSeason : public QObject
{
    Q_OBJECT
private slots:
    void countdown_data()
    {
        QTest::addColumn<QDate>("date");
        QTest::addColumn<QString>("expected");
        QTest::newRow("principio de año") << QDate(2027, 1, 7) << "Faltan 352 días para Navidad";
        QTest::newRow("noviembre") << QDate(2026, 11, 30) << "Faltan 25 días para Navidad";
        QTest::newRow("23 dic") << QDate(2026, 12, 23) << "Faltan 2 días para Navidad";
        QTest::newRow("24 dic") << QDate(2026, 12, 24) << "¡Mañana es Navidad!";
        QTest::newRow("25 dic") << QDate(2026, 12, 25) << "¡Hoy es Navidad!";
        QTest::newRow("26 dic") << QDate(2026, 12, 26) << "Faltan 6 días para Año Nuevo";
        QTest::newRow("30 dic") << QDate(2026, 12, 30) << "Faltan 2 días para Año Nuevo";
        QTest::newRow("31 dic") << QDate(2026, 12, 31) << "¡Mañana es Año Nuevo!";
        QTest::newRow("1 ene") << QDate(2027, 1, 1) << "¡Feliz Año Nuevo 2027!";
        QTest::newRow("2 ene") << QDate(2027, 1, 2) << "Faltan 4 días para el Día de Reyes";
        QTest::newRow("5 ene") << QDate(2027, 1, 5) << "¡Mañana es el Día de Reyes!";
        QTest::newRow("6 ene") << QDate(2027, 1, 6) << "¡Feliz Día de Reyes!";
        QTest::newRow("año bisiesto") << QDate(2028, 2, 29) << "Faltan 300 días para Navidad";
    }
    void countdown()
    {
        QFETCH(QDate, date);
        QFETCH(QString, expected);
        QCOMPARE(Season::countdownText(date), expected);
    }

    // Ningún día del año queda sin texto ni con una cuenta negativa o absurda.
    void everyDayOfTheYear()
    {
        for (QDate d(2026, 1, 1); d < QDate(2028, 1, 1); d = d.addDays(1)) {
            const QString t = Season::countdownText(d);
            QVERIFY2(!t.isEmpty(), qPrintable(d.toString(Qt::ISODate)));
            const auto m = QRegularExpression(QStringLiteral("Faltan (\\d+) días")).match(t);
            if (!m.hasMatch())
                continue;
            const int n = m.captured(1).toInt();
            const int max = t.endsWith(QLatin1String("Navidad")) ? 365 : 6;   // Año Nuevo y Reyes: menos de una semana
            QVERIFY2(n >= 2 && n <= max, qPrintable(d.toString(Qt::ISODate) + ": " + t));
        }
    }
};

QTEST_GUILESS_MAIN(TestSeason)
#include "tst_season.moc"
