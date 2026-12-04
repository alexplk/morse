#include "input/gesture.h"
#include "config/constants.h"

static const int QUEUE = 8;
static Gesture queue[QUEUE];
static int queued = 0, taken = 0;

static bool longFired[KEY_COUNT];
static bool chord = false;  // BOTH fired; quiet until both keys are up

static void push(GestureType type, Key key, uint32_t ms = 0) {
  if (queued < QUEUE) queue[queued++] = {type, key, ms};
}

static Key other(Key k) { return k == KEY_PRIMARY ? KEY_SECONDARY : KEY_PRIMARY; }

void gestureUpdate() {
  keysUpdate();
  queued = taken = 0;

  for (int i = 0; i < KEY_COUNT; i++) {
    Key k = (Key)i;
    if (!keyPressed(k) || chord) continue;
    longFired[k] = false;
    if (keyDown(other(k)) && !longFired[other(k)]) {
      chord = true;
      push(GESTURE_BOTH, k);
    } else {
      push(GESTURE_DOWN, k);
    }
  }

  for (int i = 0; i < KEY_COUNT; i++) {
    Key k = (Key)i;
    if (!chord && keyDown(k) && !longFired[k] && keyHeldMs(k) >= LONG_PRESS_MS) {
      longFired[k] = true;
      push(GESTURE_LONG, k);
    }
    if (keyReleased(k) && !chord) {
      push(GESTURE_UP, k, keyPressMs(k));
      if (!longFired[k]) push(GESTURE_CLICK, k, keyPressMs(k));
    }
  }

  bool anyDown = false;
  for (int i = 0; i < KEY_COUNT; i++) anyDown |= keyDown((Key)i);
  if (!anyDown) chord = false;
}

bool gestureNext(Gesture &g) {
  if (taken == queued) return false;
  g = queue[taken++];
  return true;
}
