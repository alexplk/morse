#pragma once
#include "input/gesture.h"

// What gestures do on each screen. Each control scheme is one file, picked by
// CONTROLS_TWO_KEYS in device.h:
//   controls_one_key.cpp   the key keys Morse; in the menu a dot moves down, a
//                          dash up and a command selects
//   controls_two_keys.cpp  the primary key keys Morse, the secondary opens the
//                          menu; in the menu primary moves down and secondary
//                          up, both select, and long presses select or go back
// On the main screen the primary key always keys Morse, and a command opens
// the menu; the scheme adds to that.

enum Action { ACT_NONE, ACT_NEXT, ACT_PREV, ACT_SELECT, ACT_BACK, ACT_MENU };

// Main screen: ACT_MENU or nothing
Action controlsText(const Gesture &g);
// Menu: next or previous item, select, back
Action controlsMenu(const Gesture &g);
// Reading: scroll down (next) or up (previous), or back to the main screen
Action controlsRead(const Gesture &g);

// Menu input is Morse signals, drawn on the matrix as they're held
extern const bool CONTROLS_MENU_SIGNALS;
// Holding the primary key while reading scrolls down from this long, then
// every dash threshold
uint32_t controlsReadRepeatMs();
// A hold that starts at the end of reading goes back to the main screen
extern const bool CONTROLS_READ_HOLD_EXITS;
