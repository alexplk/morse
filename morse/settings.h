#pragma once
#include <Arduino.h>

// User settings, saved to flash, and the timings derived from them

// What the footer line shows
enum Extras { EXTRAS_OFF, EXTRAS_MNEMONICS, EXTRAS_STATS };

struct Settings {
  float volume;  // key beep loudness 0..1, 0 = off
  float keyLed;  // button module LED brightness 0..1, 0 = off
  float speed;   // multiplies every unit-based duration: 2 = everything twice as long
  Extras extras; // footer line on the main screen
  bool chart;    // Morse chart on the main screen
};

// Unit-based durations from constants.h, scaled by the speed setting
struct Timing {
  uint32_t unit, dash, command, letterGap, wordGap, lineBreak;
  float fillRate, colorShiftRate;  // per ms
};

extern Settings settings;
extern Timing timing;

// Load saved settings, or defaults on first boot
void settingsBegin();
void settingsSetVolume(float level);
void settingsSetKeyLed(float level);
void settingsSetSpeed(float factor);
void settingsSetExtras(Extras e);
void settingsSetChart(bool on);
