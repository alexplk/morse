#pragma once
#include "input/controls.h"

// Settings menu on the display, driven by actions from controls.h: next and
// previous item, select, and back, which leaves a submenu or the menu. Every
// menu starts with a Back item. Choosing an option in a submenu
// applies it and closes the whole menu, as does toggling the chart.

enum MenuResult { MENU_OPEN, MENU_CLOSED, MENU_READ };

// conflict marks the ID as used by someone else too
void menuOpen(bool conflict);
// Act on one action. MENU_READ closes the menu to read past messages.
MenuResult menuInput(Action a);
