#pragma once

// Arranque automático con la sesión: un lanzador en ~/.config/autostart.
namespace Autostart {
bool isEnabled();
bool setEnabled(bool enabled);
}
