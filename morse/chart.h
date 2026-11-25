#pragma once
#include <Arduino.h>

// Morse chart of the letters A-Z in four columns, drawn on the canvas within
// rows y..y+h. Each dot or dash takes the same width, so codes line up.
// Letters whose code doesn't start with prefix are greyed out.
void chartDraw(int y, int h, const char *prefix);
