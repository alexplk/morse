#include "drivers/led.h"
#include "device.h"
#include "config/constants.h"

// PWM on its own timers, away from the buzzer (channels 0-1)
static const uint8_t KEY_CHANNEL = 2;
static const uint8_t ONBOARD_CHANNEL = 4;
static const uint8_t RESOLUTION = 10;

void ledBegin() {
#if HAS_KEY_LED
  ledcAttachChannel(KEY_LED_PIN, 5000, RESOLUTION, KEY_CHANNEL);
#endif
#if HAS_ONBOARD_LED && !ONBOARD_LED_RGB
  ledcAttachChannel(ONBOARD_LED_PIN, 5000, RESOLUTION, ONBOARD_CHANNEL);
#endif
  ledSet(0);
}

void ledSet(float level) {
  float power = powf(constrain(level, 0.0f, 1.0f), KEY_LED_GAMMA);
#if HAS_KEY_LED
  ledcWrite(KEY_LED_PIN, power * ((1 << RESOLUTION) - 1));
#endif
#if HAS_ONBOARD_LED
#if ONBOARD_LED_RGB
  rgbLedWrite(ONBOARD_LED_PIN, 0, lroundf(power * ONBOARD_LED_MAX), 0);
#else
  ledcWrite(ONBOARD_LED_PIN, power * ((1 << RESOLUTION) - 1));
#endif
#endif
}
