#pragma once
#include <Arduino.h>

// System-wide settings for the Morse trainer

// --- Matrix ---
// Global LED brightness, 0..255. This is "100%": colours at 255 show at this level.
static const uint8_t MATRIX_MAX_BRIGHTNESS = 30;
// Colour levels are perceived brightness; this maps them to LED power.
// 1.0 = linear, 2.2 = standard, higher = darker low end.
static const float MATRIX_GAMMA = 2.2;

// --- Display ---
// 3 reads the right way up relative to the PCB print; the module is mounted upside down
static const uint8_t DISPLAY_ROTATION = 1;
// GFX font scale: 1 = 6x8 px per character, 2 = 12x16
static const uint8_t TERM_TEXT_SIZE = 2;    // decoded text window
static const uint8_t FOOTER_TEXT_SIZE = 1;  // footer strip at the bottom
static const uint8_t MENU_TEXT_SIZE = 1;    // settings menu

// --- Sound ---
static const uint32_t TONE_HZ = 440;  // buzzer resonance is ~2700
// Per-key volume, 0..1, multiplied by the Beeps setting (perceived loudness)
static const float VOLUME_MODULE_KEY = 1.0;   // LED button on P3
static const float VOLUME_ONBOARD_KEY = 0.0;  // user button on the board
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
static const char BOOT_GREETING[] = "HI";
static const float BOOT_GREETING_LEVEL = 0.2;  // white, 0..1 of 100%

// --- Saved settings: defaults until changed in the menu ---
static const float DEFAULT_VOLUME = 0.15;  // Beeps: medium
static const float DEFAULT_KEY_LED = 1.0;  // LED: high
static const float DEFAULT_SPEED = 1.0;    // see Morse timing
static const int DEFAULT_EXTRAS = 2;       // footer line: 0 off, 1 mnemonics, 2 stats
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

// --- Key ---
// How often onKeyHeld() runs while the key is down
static const uint32_t KEY_TICK_MS = 10;
// The button module filters bounce in hardware (1ms RC); this catches anything left
static const uint32_t DEBOUNCE_MS = 10;
// Button LED brightness setting is perceived; this maps it to LED power
static const float KEY_LED_GAMMA = 2.2;
