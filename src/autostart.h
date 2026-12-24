#pragma once

// Arranque automático con la sesión: un lanzador en ~/.config/autostart.
// El lanzador pasa --autostart, para saber que no lo abrió la persona
// (así el arbolito puede quedarse guardado hasta diciembre).
namespace Autostart {
constexpr auto kArgument = "--autostart";
bool isEnabled();
bool setEnabled(bool enabled);
// Rehace el lanzador si es de una versión anterior (sin --autostart).
void refresh();
}
