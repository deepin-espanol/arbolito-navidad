#include "season.h"

#include <QCoreApplication>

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
