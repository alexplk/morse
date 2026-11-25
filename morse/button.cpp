#include "button.h"
#include "pins.h"
#include "constants.h"

// PWM for the LED, on its own timer (channels 2-3) away from the buzzer
static const uint8_t LED_CHANNEL = 2;
static const uint8_t LED_RESOLUTION = 10;

static bool stable, lastRaw, pressed, released;
static uint32_t changedAt, downAt, pressMs;

bool buttonModuleHeld() { return digitalRead(BUTTON_PIN) == LOW; }
bool buttonOnboardHeld() { return digitalRead(USER_BUTTON_PIN) == LOW; }

// Either the module button or the onboard user button counts as the key
static bool readKey() { return buttonModuleHeld() || buttonOnboardHeld(); }

void buttonBegin() {
  // The module has its own pull-up; the internal one keeps the pin from
  // floating to "pressed" when the module is unplugged
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(USER_BUTTON_PIN, INPUT_PULLUP);
  ledcAttachChannel(BUTTON_LED_PIN, 5000, LED_RESOLUTION, LED_CHANNEL);
  buttonLed(0);
  stable = lastRaw = readKey();
}

void buttonUpdate() {
  uint32_t now = millis();
  bool raw = readKey();
  pressed = released = false;

  if (raw != lastRaw) {
    lastRaw = raw;
    changedAt = now;
  }
  if (raw != stable && now - changedAt >= DEBOUNCE_MS) {
    stable = raw;
    if (stable) {
      pressed = true;
      downAt = changedAt;
    } else {
      released = true;
      pressMs = changedAt - downAt;
    }
  }
}

bool buttonDown() { return stable; }
bool buttonPressed() { return pressed; }
bool buttonReleased() { return released; }
uint32_t buttonPressMs() { return pressMs; }
uint32_t buttonHeldMs() {
  if (!stable) return 0;
  // A release still being debounced stops the clock at the raw edge, so held
  // time never runs past what buttonPressMs() will report for this press
  uint32_t end = lastRaw ? millis() : changedAt;
  return end - downAt;
}

void buttonLed(float level) {
  float power = powf(constrain(level, 0.0f, 1.0f), KEY_LED_GAMMA);
  ledcWrite(BUTTON_LED_PIN, power * ((1 << LED_RESOLUTION) - 1));
}
