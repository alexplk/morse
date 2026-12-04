#pragma once
#include <Arduino.h>

// Main screen: a text console, the footer line (Extras setting) and the
// Morse chart (Chart setting: console one line, chart below, no footer).
//
// Every user, this device's included, has their own lines, in their colour, with
// their letter in a box in the margin beside the first row: filled, or an
// outline for this device's. With the Radio setting off there's no margin. A
// line stays open until its user's line break, so people keying at the same time
// don't mix. This device's line is at the bottom while it's being keyed, with the
// cursor, a live copy of the 5x5 LED matrix; other lines move below finished ones
// as they're added to.
// Others' cursors are blocks that light while their key is down.
//
// A line being keyed is large. Once finished it turns small, LARGE_TEXT_MS after
// its last character or as soon as anyone keys another. Spaces and line breaks wait for the next character, and take no
// space on screen until its first signal.
//
// With the chart, the console is a single ticker of everyone's characters in
// order of arrival, with the letter wherever the user changes and the first
// one in the margin.
//
// Reading shows all the text kept, small, with how long ago each line was last
// added to on the right, on the top row and where it differs from the line above.
// Text from before a reboot has ? instead.
// Changes are drawn on the next termRefresh().

// Starts empty, and clears
void termBegin();
// Text saved before a reboot, after termBegin()
void termLoad();
// Saves changed text if it's been quiet for HISTORY_SAVE_MS. Call often, but not
// while this device's key is down.
void termSave();
// Add a character to a user's line: printable, or one of the special ones in
// protocol.h. A space or line break with nothing before it is ignored.
void termPut(int user, char c);
// A user's key, for their cursor. The first signal of a letter starts a line if
// the user has none open.
void termKey(int user, bool on);
// The letter in progress wasn't one; undoes its effect on the line's place
void termKeyCancel(int user);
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

// Reading, which starts at the end
void termReadOpen();
// Down, or up if negative
void termReadScroll(int rows);
bool termReadAtEnd();
// In place of termRefresh()
void termReadRefresh();
