#pragma once

#include <QDate>
#include <QDateTime>
#include <QString>

// Fechas de las fiestas: cuenta regresiva, fuegos artificiales, Reyes,
// calendario de adviento y cuándo guardar el arbolito.
namespace Season {

// Fecha y hora actuales. Para probar otras fechas se puede arrancar con
// ARBOLITO_FECHA=2026-12-31T23:59:30 (el reloj sigue corriendo desde ahí).
QDateTime now();

QString countdownText(const QDate &today);
// Igual, pero en el último minuto del año cuenta los segundos.
QString countdownText(const QDateTime &now);

// Segundos que faltan para Año Nuevo si queda menos de un minuto; si no, -1.
int newYearSecondsLeft(const QDateTime &now);
// Hay fuegos artificiales desde el último minuto del año y durante todo el 1 de enero.
bool isNewYear(const QDateTime &now);
// Del 2 al 6 de enero el árbol lleva la estrella de Belén y las coronas de los Reyes.
bool isKingsSeason(const QDate &d);
// Calendario de adviento: día 1..24 de diciembre (25 desde Navidad); 0 fuera de diciembre.
int adventDay(const QDate &d);
// Bolas que se ven según el calendario de adviento (todas fuera de diciembre).
int adventOrnaments(const QDate &d, int total);
// Pasado el Día de Reyes (del 7 de enero al 30 de noviembre) se ofrece guardar el árbol.
bool isPackAwayTime(const QDate &d);
// Día en que el arbolito vuelve a salir: el próximo 1 de diciembre.
QDate unpackDate(const QDate &d);

} // namespace Season
