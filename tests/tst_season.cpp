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

    void lastMinute()
    {
        const QDate eve(2026, 12, 31);
        QCOMPARE(Season::countdownText(QDateTime(eve, QTime(23, 58, 59))), QStringLiteral("¡Mañana es Año Nuevo!"));
        QCOMPARE(Season::countdownText(QDateTime(eve, QTime(23, 59, 0))), QStringLiteral("¡60 segundos para Año Nuevo!"));
        QCOMPARE(Season::countdownText(QDateTime(eve, QTime(23, 59, 50))), QStringLiteral("¡10 segundos para Año Nuevo!"));
        QCOMPARE(Season::countdownText(QDateTime(eve, QTime(23, 59, 59))), QStringLiteral("¡1 segundo para Año Nuevo!"));
        QCOMPARE(Season::countdownText(QDateTime(QDate(2027, 1, 1), QTime(0, 0, 0))), QStringLiteral("¡Feliz Año Nuevo 2027!"));
        QCOMPARE(Season::newYearSecondsLeft(QDateTime(QDate(2026, 6, 30), QTime(23, 59, 30))), -1);
    }

    void fireworks()
    {
        QVERIFY(!Season::isNewYear(QDateTime(QDate(2026, 12, 31), QTime(23, 58, 59))));
        QVERIFY(Season::isNewYear(QDateTime(QDate(2026, 12, 31), QTime(23, 59, 0))));
        QVERIFY(Season::isNewYear(QDateTime(QDate(2027, 1, 1), QTime(0, 0))));
        QVERIFY(Season::isNewYear(QDateTime(QDate(2027, 1, 1), QTime(23, 59, 59))));
        QVERIFY(!Season::isNewYear(QDateTime(QDate(2027, 1, 2), QTime(0, 0))));
    }

    void kings()
    {
        QVERIFY(!Season::isKingsSeason(QDate(2027, 1, 1)));
        QVERIFY(Season::isKingsSeason(QDate(2027, 1, 2)));
        QVERIFY(Season::isKingsSeason(QDate(2027, 1, 6)));
        QVERIFY(!Season::isKingsSeason(QDate(2027, 1, 7)));
        QVERIFY(!Season::isKingsSeason(QDate(2026, 12, 6)));
    }

    void advent()
    {
        QCOMPARE(Season::adventDay(QDate(2026, 11, 30)), 0);
        QCOMPARE(Season::adventDay(QDate(2026, 12, 1)), 1);
        QCOMPARE(Season::adventDay(QDate(2026, 12, 31)), 25);
        QCOMPARE(Season::adventOrnaments(QDate(2026, 12, 1), 14), 1);
        QCOMPARE(Season::adventOrnaments(QDate(2026, 12, 12), 14), 7);
        QCOMPARE(Season::adventOrnaments(QDate(2026, 12, 24), 14), 14);
        QCOMPARE(Season::adventOrnaments(QDate(2026, 12, 30), 14), 14);
        QCOMPARE(Season::adventOrnaments(QDate(2026, 7, 1), 14), 14);
        QCOMPARE(Season::adventOrnaments(QDate(2026, 12, 3), 0), 0);
        // Cada día hay al menos tantas bolas como el anterior
        int prev = 0;
        for (int d = 1; d <= 31; ++d) {
            const int n = Season::adventOrnaments(QDate(2026, 12, d), 30);
            QVERIFY(n >= prev);
            prev = n;
        }
    }

    void packAway()
    {
        QVERIFY(!Season::isPackAwayTime(QDate(2027, 1, 6)));
        QVERIFY(Season::isPackAwayTime(QDate(2027, 1, 7)));
        QVERIFY(Season::isPackAwayTime(QDate(2027, 11, 30)));
        QVERIFY(!Season::isPackAwayTime(QDate(2026, 12, 1)));
        QVERIFY(!Season::isPackAwayTime(QDate(2026, 12, 31)));
        QCOMPARE(Season::unpackDate(QDate(2027, 1, 7)), QDate(2027, 12, 1));
        QCOMPARE(Season::unpackDate(QDate(2026, 12, 20)), QDate(2027, 12, 1));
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
