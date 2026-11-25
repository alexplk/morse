#pragma once
#include <Arduino.h>

// Main screen: a text console, the footer line (Extras setting) and the
// Morse chart (Chart setting: console one line, chart below, no footer).
//
// Every user, this device's included, has their own line: their letter in a
// small box, then their text, all in their colour. With the Radio setting off
// there are no letters. A line stays open until its user's line break, so
// people keying at the same time don't mix. This device's line is always at
// the bottom, with the cursor, a live copy of the 5x5 LED matrix. Others'
// cursors are blocks that light while their key is down.
//
// With the chart, the console is a single ticker of everyone's characters in
// order of arrival, with the letter wherever the user changes.
// Changes are drawn on the next termRefresh().

void termBegin();
// Add a character to a user's line: printable, or one of the special ones in
// protocol.h. A space or line break with nothing before it is ignored.
void termPut(int user, char c);
// Another user's key, for their cursor
void termKey(int user, bool on);
// After this device's ID or the Radio setting changes: everyone starts a new line
void termCloseLines();
// Colour of a user's text (USER_COLORS)
uint16_t userColor(int user);

// Footer text, right corner or (leftAlign) left edge; "" clears it. Text too
// wide for the line shows its end and clips the start.
void termFooter(const char *text, bool leftAlign = false);
// Signals of the letter being keyed; chart letters not matching are greyed
void termChartPrefix(const char *pattern);
// Redraw the screen if anything changed
void termRefresh();
// Redraw on the next termRefresh(), e.g. after something else used the screen
void termRedraw();
