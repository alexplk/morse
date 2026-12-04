#pragma once
#include <Arduino.h>

// System-wide settings for the Morse trainer, shared by every device. Pins,
// screen and other hardware settings are in devices/<name>/device.h.

// --- Perception curves ---
// Colour levels are perceived brightness; this maps them to LED power.
// 1.0 = linear, 2.2 = standard, higher = darker low end.
static const float MATRIX_GAMMA = 2.2;
// LED level setting is perceived brightness; this maps it to LED power
static const float KEY_LED_GAMMA = 2.2;
// Maps loudness to signal amplitude. 1.0 = linear, ~1.7 = textbook loudness
// curve, higher = quieter low end.
static const float VOLUME_GAMMA = 2.0;

// --- Signal brightness ---
// Brightness a signal starts at when the key goes down, 0..1 of 100%
static const float FILL_START = 0.5;
// Brightness a finished signal is left at, 0..1 of 100%
static const float SETTLED_LEVEL = 0.5;

// --- Timeout indicators ---
// Short white blink on the matrix when a timeout elapses
static const bool BLINK_WORD_GAP = true;    // R1C1, space added
static const bool BLINK_LINE_BREAK = true;  // R5C1, line break reached
static const float BLINK_LEVEL = 0.2;       // brightness, 0..1 of 100%
static const uint32_t BLINK_MS = 40;

// --- Boot ---
// Greeting blinked in Morse on R1C1 at startup, at the current speed
static const char BOOT_GREETING[] = "";
static const float BOOT_GREETING_LEVEL = 0.2;  // white, 0..1 of 100%

// --- Saved settings: defaults until changed in the menu ---
static const float DEFAULT_VOLUME = 0.15;  // Volume: medium
static const float DEFAULT_LED_LEVEL = 1.0;  // LED level: high
static const int DEFAULT_BEEPS = 3;        // whose keying beeps: 0 off, 1 others, 2 me, 3 both
static const int DEFAULT_LED = 3;          // whose keying lights the LEDs, same values
static const float DEFAULT_SPEED = 1.0;    // see Morse timing
static const int DEFAULT_EXTRAS = 2;       // footer line: 0 off, 1 mnemonics, 2 stats, 3 timeline
static const bool DEFAULT_RADIO = true;   // off is practice mode
static const bool DEFAULT_CHART = false;   // Morse chart on the main screen

// --- Morse timing (everything based on the time unit) ---
// Every Morse duration is a multiple of one unit: dot 1, dash 3, gap inside
// a letter 1, gap between letters 3. Speed in words per minute = 1200 / unit.
// These are the values at normal speed; the speed setting multiplies all of
// them at runtime (see settings.h), e.g. 2 = everything twice as long.
static const uint32_t UNIT_MS = 120;  // 10 wpm at normal speed

// Thresholds sit halfway between the two things they separate
static const uint32_t DASH_THRESHOLD_MS = 2 * UNIT_MS;  // shorter press is a dot, this long or longer a dash
static const uint32_t COMMAND_THRESHOLD_MS = 6 * UNIT_MS;  // special command, first signal of a letter only
static const uint32_t LETTER_GAP_MS = 2 * UNIT_MS;      // silence after a release that ends the letter
static const uint32_t WORD_GAP_MS = 10 * UNIT_MS;      // silence that adds a space (standard word gap is 7)
static const uint32_t LINE_BREAK_MS = 30 * UNIT_MS;    // silence after which the next character starts a new line

// Linear fill, per ms, so a dot reaches 100% exactly at the dash threshold.
// A dash's second LED starts at FILL_START and fills at the same rate.
static const float FILL_RATE = (1.0 - FILL_START) / DASH_THRESHOLD_MS;
// Colour shift once a signal becomes a dash (green -> red) or a command
// (-> yellow), 0..1 per ms. All LEDs of the signal shift together.
static const float COLOR_SHIFT_RATE = 2 * FILL_RATE;

// --- Text on screen ---
// A finished message turns from large to small text this long after its last
// character, or sooner if someone keys another
static const uint32_t LARGE_TEXT_MS = 10000;
// Messages kept, reboots included, and characters in all of them; the oldest go
static const int HISTORY_LINES = 100;
static const int HISTORY_CHARS = 4000;
// New text is saved once nobody has keyed for this long, as saving pauses the
// device for a moment. Text newer than that is lost with the power.
static const uint32_t HISTORY_SAVE_MS = 4000;
// Rows each step scrolls while reading back
static const int READ_SCROLL_ROWS = 3;
// Time across the width of the screen in the footer's timeline
static const uint32_t TIMELINE_MS = 5000;

// --- Radio (see docs/protocol.md) ---
// A line that has only a user's cursor goes away after this long without keying
static const uint32_t EMPTY_LINE_MS = 5000;

// --- Users ---
// Users are letters, picked in the menu under ID. Each has a colour. Pure red is
// left out, as it marks unreadable letters.
struct Rgb { uint8_t r, g, b; };
static const Rgb USER_COLORS[] = {
  {0, 240, 255},      // A cyan
  {70, 130, 255},     // B blue
  {255, 235, 0},      // C yellow
  {130, 170, 255},    // D periwinkle
  {0, 200, 90},       // E emerald
  {255, 60, 230},     // F fuchsia
  {60, 255, 60},      // G green
  {255, 110, 180},    // H hot pink
  {130, 90, 255},     // I indigo
  {0, 220, 160},      // J jade
  {200, 180, 100},    // K khaki
  {200, 160, 255},    // L lavender
  {160, 255, 0},      // M lime green
  {255, 140, 0},      // N orange
  {160, 170, 40},     // O olive
  {190, 70, 255},     // P purple
  {130, 255, 210},    // Q aquamarine
  {255, 160, 170},    // R rose
  {100, 200, 255},    // S sky
  {0, 180, 180},      // T teal
  {60, 90, 255},      // U ultramarine
  {225, 120, 255},    // V violet
  {255, 255, 255},    // W white
  {180, 190, 200},    // X silver
  {225, 190, 60},     // Y gold
  {215, 125, 70},     // Z copper
};
static const int USER_COUNT = sizeof(USER_COLORS) / sizeof(USER_COLORS[0]);

// --- Keys ---
// How often the primary key's hold is checked while it's down
static const uint32_t KEY_TICK_MS = 10;
// A press this long is a long press, on devices with two keys (see controls.h)
static const uint32_t LONG_PRESS_MS = 500;
