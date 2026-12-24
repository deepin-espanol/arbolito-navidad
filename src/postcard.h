#pragma once

#include "treesettings.h"

#include <QDateTime>
#include <QImage>

// Postal navideña: el arbolito tal como está decorado, sobre un paisaje
// nevado de noche, lista para guardar como PNG y compartir.
namespace Postcard {

QImage render(const TreeSettings &s, const QDateTime &when, int width = 1200);
bool save(const TreeSettings &s, const QString &path);

} // namespace Postcard
