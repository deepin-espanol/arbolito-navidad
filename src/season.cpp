#include "season.h"

#include <QCoreApplication>
#include <QElapsedTimer>

QDateTime Season::now()
{
    static const QDateTime fake = QDateTime::fromString(qEnvironmentVariable("ARBOLITO_FECHA"), Qt::ISODate);
    if (!fake.isValid())
        return QDateTime::currentDateTime();
    static QElapsedTimer clock;
    if (!clock.isValid())
        clock.start();
    return fake.addMSecs(clock.elapsed());
}

// Se usa el contexto "TreeScene" para conservar las traducciones existentes.
QString Season::countdownText(const QDate &today)
{
    const int m = today.month(), d = today.day(), y = today.year();

    // 26–31 de diciembre: Año Nuevo
    if (m == 12 && d > 25) {
        const qint64 days = today.daysTo(QDate(y + 1, 1, 1));
        if (days == 1)
            return QCoreApplication::translate("TreeScene", "¡Mañana es Año Nuevo!");
        return QCoreApplication::translate("TreeScene", "Faltan %1 días para Año Nuevo").arg(days);
    }
    // 1 de enero
    if (m == 1 && d == 1)
        return QCoreApplication::translate("TreeScene", "¡Feliz Año Nuevo %1!").arg(y);
    // 2–6 de enero: Día de Reyes
    if (m == 1 && d <= 6) {
        const qint64 days = today.daysTo(QDate(y, 1, 6));
        if (days == 0)
            return QCoreApplication::translate("TreeScene", "¡Feliz Día de Reyes!");
        if (days == 1)
            return QCoreApplication::translate("TreeScene", "¡Mañana es el Día de Reyes!");
        return QCoreApplication::translate("TreeScene", "Faltan %1 días para el Día de Reyes").arg(days);
    }
    // Resto del año: Navidad
    const qint64 days = today.daysTo(QDate(y, 12, 25));
    if (days == 0)
        return QCoreApplication::translate("TreeScene", "¡Hoy es Navidad!");
    if (days == 1)
        return QCoreApplication::translate("TreeScene", "¡Mañana es Navidad!");
    return QCoreApplication::translate("TreeScene", "Faltan %1 días para Navidad").arg(days);
}

QString Season::countdownText(const QDateTime &now)
{
    const int s = newYearSecondsLeft(now);
    if (s == 1)
        return QCoreApplication::translate("TreeScene", "¡1 segundo para Año Nuevo!");
    if (s > 1)
        return QCoreApplication::translate("TreeScene", "¡%1 segundos para Año Nuevo!").arg(s);
    return countdownText(now.date());
}

int Season::newYearSecondsLeft(const QDateTime &now)
{
    const QDate d = now.date();
    if (d.month() != 12 || d.day() != 31)
        return -1;
    const QTime t = now.time();
    if (t.hour() != 23 || t.minute() != 59)
        return -1;
    return 60 - t.second();   // 60 … 1
}

bool Season::isNewYear(const QDateTime &now)
{
    const QDate d = now.date();
    return (d.month() == 1 && d.day() == 1) || newYearSecondsLeft(now) >= 0;
}

bool Season::isKingsSeason(const QDate &d)
{
    return d.month() == 1 && d.day() >= 2 && d.day() <= 6;
}

int Season::adventDay(const QDate &d)
{
    if (d.month() != 12)
        return 0;
    return qMin(d.day(), 25);
}

int Season::adventOrnaments(const QDate &d, int total)
{
    const int day = adventDay(d);
    if (day == 0 || day >= 24 || total <= 0)
        return total;
    // Repartidas en los 24 días: el día 1 ya hay al menos una bola.
    return qBound(1, (total * day + 23) / 24, total);
}

bool Season::isPackAwayTime(const QDate &d)
{
    if (d.month() == 1)
        return d.day() >= 7;
    return d.month() < 12;
}

QDate Season::unpackDate(const QDate &d)
{
    return QDate(d.month() == 12 ? d.year() + 1 : d.year(), 12, 1);
}
