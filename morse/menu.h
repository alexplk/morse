#pragma once
#include "sequence.h"

// Settings menu on the display. A dot moves down, a dash moves up, a command
// selects. Every menu starts with a Back item. Choosing an option in a submenu
// applies it and closes the whole menu, as does toggling the chart.

enum MenuResult { MENU_OPEN, MENU_CLOSED, MENU_READ };

// conflict marks the ID as used by someone else too
void menuOpen(bool conflict);
// Act on one signal. MENU_READ closes the menu to read past messages.
MenuResult menuInput(Signal s);
