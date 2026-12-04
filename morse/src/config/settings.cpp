#include "config/settings.h"
#include "config/constants.h"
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

// Different on most boards; change it in the menu if two clash
static int defaultUserId() {
  uint64_t mac = ESP.getEfuseMac();
  uint32_t sum = 0;
  for (int i = 0; i < 6; i++) sum = sum * 31 + (uint8_t)(mac >> (8 * i));
  return 1 + sum % USER_COUNT;
}

static Who whoFrom(int v, int fallback) { return (Who)(v >= WHO_OFF && v <= WHO_BOTH ? v : fallback); }

void settingsBegin() {
  prefs.begin("morse");
  settings.userId = prefs.getUChar("userid", 0);
  if (settings.userId < 1 || settings.userId > USER_COUNT) settings.userId = defaultUserId();
  // Off used to be a volume or LED level of 0; now it's part of Beeps and LED
  settings.volume = prefs.getFloat("volume", DEFAULT_VOLUME);
  settings.beeps = whoFrom(prefs.getUChar("beeps", settings.volume > 0 ? DEFAULT_BEEPS : WHO_OFF), DEFAULT_BEEPS);
  if (!(settings.volume > 0)) settings.volume = DEFAULT_VOLUME;
  settings.ledLevel = prefs.getFloat("keyled", DEFAULT_LED_LEVEL);
  settings.led = whoFrom(prefs.getUChar("led", settings.ledLevel > 0 ? DEFAULT_LED : WHO_OFF), DEFAULT_LED);
  if (!(settings.ledLevel > 0)) settings.ledLevel = DEFAULT_LED_LEVEL;
  settings.speed = prefs.getFloat("speed", DEFAULT_SPEED);
  // Before Extras there was an on/off Stats setting; carry it over
  int extras = DEFAULT_EXTRAS;
  if (prefs.isKey("stats")) extras = prefs.getBool("stats") ? EXTRAS_STATS : EXTRAS_OFF;
  extras = prefs.getUChar("extras", extras);
  settings.extras = extras <= EXTRAS_TIMELINE ? (Extras)extras : (Extras)DEFAULT_EXTRAS;
  settings.radio = prefs.getBool("radio", DEFAULT_RADIO);
  settings.chart = prefs.getBool("chart", DEFAULT_CHART);
  if (!(settings.speed > 0)) settings.speed = DEFAULT_SPEED;
  updateTiming();
}

void settingsSetVolume(float level) {
  settings.volume = level;
  prefs.putFloat("volume", level);
}

void settingsSetUserId(int id) {
  settings.userId = id;
  prefs.putUChar("userid", id);
}

void settingsSetBeeps(Who w) {
  settings.beeps = w;
  prefs.putUChar("beeps", w);
}

void settingsSetLed(Who w) {
  settings.led = w;
  prefs.putUChar("led", w);
}

void settingsSetLedLevel(float level) {
  settings.ledLevel = level;
  prefs.putFloat("keyled", level);
}

void settingsSetExtras(Extras e) {
  settings.extras = e;
  prefs.putUChar("extras", e);
}

void settingsSetRadio(bool on) {
  settings.radio = on;
  prefs.putBool("radio", on);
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
