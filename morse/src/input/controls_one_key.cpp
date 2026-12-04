#include "input/controls.h"
#include "device.h"
#if !CONTROLS_TWO_KEYS
#include "code/sequence.h"
#include "config/settings.h"

const bool CONTROLS_MENU_SIGNALS = true;
const bool CONTROLS_READ_HOLD_EXITS = true;

Action controlsText(const Gesture &) { return ACT_NONE; }

Action controlsMenu(const Gesture &g) {
  if (g.type != GESTURE_UP || g.key != KEY_PRIMARY) return ACT_NONE;
  switch (classify(g.ms, true)) {
    case DOT: return ACT_NEXT;
    case DASH: return ACT_PREV;
    default: return ACT_SELECT;
  }
}

// A tap scrolls up; holding scrolls down
Action controlsRead(const Gesture &g) {
  if (g.type == GESTURE_UP && g.key == KEY_PRIMARY && g.ms < timing.dash) return ACT_PREV;
  return ACT_NONE;
}

uint32_t controlsReadRepeatMs() { return timing.dash; }

#endif
