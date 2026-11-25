#pragma once
#include <Arduino.h>

// Morse chart of the letters A-Z in columns, drawn on the canvas within
// rows y..y+h. Each dot or dash takes the same width, so codes line up.
// Letters whose code doesn't start with prefix are greyed out (hidden on a
// one-colour screen).
void chartDraw(int y, int h, const char *prefix);
