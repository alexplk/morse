#pragma once
#include "drivers/keys.h"

// Turns key presses into gestures. A press on its own gives:
//   DOWN   as it starts, for keying
//   LONG   once it's been held LONG_PRESS_MS
//   UP     as it ends, with how long it lasted
//   CLICK  as well as UP, if it ended before LONG
// Pressing the other key while one is held gives BOTH instead, for the key
// pressed second, and nothing else from either key until both are up. A key
// held to LONG can't be part of BOTH.
// What each gesture does is up to the screen, see controls.h.

enum GestureType { GESTURE_DOWN, GESTURE_UP, GESTURE_CLICK, GESTURE_LONG, GESTURE_BOTH };

struct Gesture {
  GestureType type;
  Key key;
  uint32_t ms;  // how long the press lasted, for UP and CLICK
};

// Call once per loop, then take the gestures with gestureNext()
void gestureUpdate();
// The next gesture, in order; false when there are none
bool gestureNext(Gesture &g);
