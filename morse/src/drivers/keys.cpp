#include "drivers/keys.h"
#include "device.h"

struct State {
  bool stable, lastRaw, pressed, released;
  uint32_t changedAt, downAt, pressMs;
};
static State keys[KEY_COUNT];

static bool pinHeld(const KeyPin &p) { return digitalRead(p.pin) == LOW; }

static bool readKey(Key k) {
  for (const KeyPin &p : KEYS) {
    if (p.key == k && pinHeld(p)) return true;
  }
  return false;
}

void keysBegin() {
  // A key module may have its own pull-up; the internal one keeps the pin from
  // floating to "pressed" when it's unplugged
  for (const KeyPin &p : KEYS) pinMode(p.pin, INPUT_PULLUP);
  for (int k = 0; k < KEY_COUNT; k++) keys[k].stable = keys[k].lastRaw = readKey((Key)k);
}

void keysUpdate() {
  uint32_t now = millis();
  for (int k = 0; k < KEY_COUNT; k++) {
    State &s = keys[k];
    bool raw = readKey((Key)k);
    s.pressed = s.released = false;
    if (raw != s.lastRaw) {
      s.lastRaw = raw;
      s.changedAt = now;
    }
    if (raw != s.stable && now - s.changedAt >= DEBOUNCE_MS) {
      s.stable = raw;
      if (s.stable) {
        s.pressed = true;
        s.downAt = s.changedAt;
      } else {
        s.released = true;
        s.pressMs = s.changedAt - s.downAt;
      }
    }
  }
}

bool keyDown(Key k) { return keys[k].stable; }
bool keyPressed(Key k) { return keys[k].pressed; }
bool keyReleased(Key k) { return keys[k].released; }
uint32_t keyPressMs(Key k) { return keys[k].pressMs; }

uint32_t keyHeldMs(Key k) {
  const State &s = keys[k];
  if (!s.stable) return 0;
  // A release still being debounced stops the clock at the raw edge, so held
  // time never runs past what keyPressMs() will report for this press
  uint32_t end = s.lastRaw ? millis() : s.changedAt;
  return end - s.downAt;
}

float keyVolume(Key k) {
  float v = 0;
  for (const KeyPin &p : KEYS) {
    if (p.key == k && pinHeld(p)) v = max(v, p.volume);
  }
  return v;
}
