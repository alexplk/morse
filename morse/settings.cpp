#include "settings.h"
#include "constants.h"
#include <Preferences.h>

Settings settings;
Timing timing;

static Preferences prefs;

static uint32_t scaled(uint32_t ms) { return lroundf(ms * settings.speed); }

static void updateTiming() {
  timing.unit = scaled(UNIT_MS);
  timing.dash = scaled(DASH_THRESHOLD_MS);
  timing.command = scaled(COMMAND_THRESHOLD_MS);
  timing.letterGap = scaled(LETTER_GAP_MS);
  timing.wordGap = scaled(WORD_GAP_MS);
  timing.lineBreak = scaled(LINE_BREAK_MS);
  timing.fillRate = FILL_RATE / settings.speed;
  timing.colorShiftRate = COLOR_SHIFT_RATE / settings.speed;
}

void settingsBegin() {
  prefs.begin("morse");
  settings.volume = prefs.getFloat("volume", DEFAULT_VOLUME);
  settings.keyLed = prefs.getFloat("keyled", DEFAULT_KEY_LED);
  settings.speed = prefs.getFloat("speed", DEFAULT_SPEED);
  // Before Extras there was an on/off Stats setting; carry it over
  int extras = DEFAULT_EXTRAS;
  if (prefs.isKey("stats")) extras = prefs.getBool("stats") ? EXTRAS_STATS : EXTRAS_OFF;
  extras = prefs.getUChar("extras", extras);
  settings.extras = extras <= EXTRAS_STATS ? (Extras)extras : (Extras)DEFAULT_EXTRAS;
  settings.chart = prefs.getBool("chart", DEFAULT_CHART);
  if (!(settings.speed > 0)) settings.speed = DEFAULT_SPEED;
  updateTiming();
}

void settingsSetVolume(float level) {
  settings.volume = level;
  prefs.putFloat("volume", level);
}

void settingsSetKeyLed(float level) {
  settings.keyLed = level;
  prefs.putFloat("keyled", level);
}

void settingsSetExtras(Extras e) {
  settings.extras = e;
  prefs.putUChar("extras", e);
}

void settingsSetChart(bool on) {
  settings.chart = on;
  prefs.putBool("chart", on);
}

void settingsSetSpeed(float factor) {
  settings.speed = factor;
  prefs.putFloat("speed", factor);
  updateTiming();
}
