#include "input/controls.h"
#include "device.h"
#if CONTROLS_TWO_KEYS
#include "config/constants.h"

const bool CONTROLS_MENU_SIGNALS = false;
const bool CONTROLS_READ_HOLD_EXITS = false;

// The secondary key is meant to become backspace
Action controlsText(const Gesture &g) {
  if (g.type == GESTURE_BOTH) return ACT_MENU;
  if (g.key == KEY_SECONDARY && (g.type == GESTURE_CLICK || g.type == GESTURE_LONG)) return ACT_MENU;
  return ACT_NONE;
}

Action controlsMenu(const Gesture &g) {
  bool primary = g.key == KEY_PRIMARY;
  switch (g.type) {
    case GESTURE_CLICK: return primary ? ACT_NEXT : ACT_PREV;
    case GESTURE_LONG: return primary ? ACT_SELECT : ACT_BACK;
    case GESTURE_BOTH: return ACT_SELECT;
    default: return ACT_NONE;
  }
}

// Primary scrolls down, and keeps going while held
Action controlsRead(const Gesture &g) {
  bool primary = g.key == KEY_PRIMARY;
  switch (g.type) {
    case GESTURE_CLICK: return primary ? ACT_NEXT : ACT_PREV;
    case GESTURE_LONG: return primary ? ACT_NONE : ACT_BACK;
    case GESTURE_BOTH: return ACT_BACK;
    default: return ACT_NONE;
  }
}

uint32_t controlsReadRepeatMs() { return LONG_PRESS_MS; }

#endif
