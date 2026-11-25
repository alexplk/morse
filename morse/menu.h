#pragma once
#include "sequence.h"

// Settings menu on the display. A dot moves down, a dash moves up, a command
// selects. Every menu starts with a Back item. Choosing an option in a submenu
// applies it and closes the whole menu, as does toggling the chart.

// conflict marks the ID as used by someone else too
void menuOpen(bool conflict);
// Act on one signal. Returns false once the menu has closed.
bool menuInput(Signal s);
