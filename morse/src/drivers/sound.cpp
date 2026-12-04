#include "drivers/sound.h"
#include "device.h"
#include "config/constants.h"

#if HAS_BUZZER

static const uint8_t RESOLUTION = 12;  // duty in 0..4095, fine steps for quiet levels
static const uint8_t CHANNEL = 0;      // own timer (channels 0-1), away from the button LED

// Loudness -> amplitude via VOLUME_GAMMA. A square wave's fundamental scales
// with sin(pi * duty), peaking at 50%, so solve for the duty that gives it.
static uint32_t dutyFor(float volume) {
  float amplitude = powf(constrain(volume, 0.0f, 1.0f), VOLUME_GAMMA);
  float d = asinf(amplitude) / PI;
  return d * ((1 << RESOLUTION) - 1);
}

void soundBegin() {
  ledcAttachChannel(BUZZER_PIN, TONE_HZ, RESOLUTION, CHANNEL);
  ledcWrite(BUZZER_PIN, 0);
}

void soundOn(float volume) { ledcWrite(BUZZER_PIN, dutyFor(volume)); }

void soundOff() { ledcWrite(BUZZER_PIN, 0); }

#else

void soundBegin() {}
void soundOn(float) {}
void soundOff() {}

#endif
