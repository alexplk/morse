#pragma once
#include <Arduino.h>

// User settings, saved to flash, and the timings derived from them

// What the footer line shows
enum Extras { EXTRAS_OFF, EXTRAS_MNEMONICS, EXTRAS_STATS, EXTRAS_TIMELINE };

// Whose keying something responds to
enum Who { WHO_OFF = 0, WHO_OTHERS = 1, WHO_ME = 2, WHO_BOTH = 3 };

struct Settings {
  int userId;    // 1..USER_COUNT
  Who beeps;     // whose keying beeps
  float volume;  // beep loudness 0..1
  Who led;       // whose keying lights the LEDs
  float ledLevel;  // LED brightness 0..1
  float speed;   // multiplies every unit-based duration: 2 = everything twice as long
  Extras extras; // footer line on the main screen
  bool radio;    // off is practice mode: nothing sent or heard, and no user letters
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
void settingsSetUserId(int id);
void settingsSetBeeps(Who w);
void settingsSetVolume(float level);
void settingsSetLed(Who w);
void settingsSetLedLevel(float level);
void settingsSetSpeed(float factor);
void settingsSetExtras(Extras e);
void settingsSetRadio(bool on);
void settingsSetChart(bool on);
