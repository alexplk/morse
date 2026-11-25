#pragma once
#include <Arduino.h>

// Main screen: a text console, the footer line (Extras setting) and the
// Morse chart (Chart setting: console one line, chart below, no footer).
// The one-line console never breaks lines; it scrolls sideways like a ticker. Characters wrap
// at the right edge; at the bottom everything scrolls up a whole line.
// The cursor cell shows a live copy of the 5x5 LED matrix.
// Changes are drawn on the next termRefresh().

void termBegin();
void termPut(char c, bool bad = false);  // bad characters are drawn in red, or inverted
// A space, unless at the start of a line where the wrap already separates words
void termSpace();
// The next character starts a new line (nothing if already at a line start).
// In the one-line console (chart on) it adds a space instead.
void termNewline();
// Footer text, right corner or (leftAlign) left edge; "" clears it. Text too
// wide for the line shows its end and clips the start.
void termFooter(const char *text, bool leftAlign = false);
// Signals of the letter being keyed; chart letters not matching are greyed
void termChartPrefix(const char *pattern);
// Redraw the screen if anything changed
void termRefresh();
// Redraw on the next termRefresh(), e.g. after something else used the screen
void termRedraw();
