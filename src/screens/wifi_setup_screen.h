#pragma once
namespace wifi_setup_screen {
// Full redraw. Call when switching to this screen.
void enter();
// Process a tap (screen-local coordinates). Returns true if the user action
// implies we should auto-advance to the clock screen (e.g. after a
// successful connect). Otherwise the caller keeps the user on this screen.
bool handleTap(int x, int y);
}
