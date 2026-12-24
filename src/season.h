#pragma once

#include <QDate>
#include <QString>

// Texto de la cuenta regresiva según la fecha: Navidad, después Año Nuevo y
// Reyes (lo que dura la temporada) y, a partir del 7 de enero, la próxima Navidad.
namespace Season {
QString countdownText(const QDate &today);
}
