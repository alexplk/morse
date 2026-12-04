#pragma once
#include <Arduino.h>
#include "drivers/key_pins.h"

// ELEGOO ESP32 dev board (ESP-WROOM-32, 30 pins) on a breadboard: SPI OLED
// and one button.
// Wiring is in README.md next to this file; keep the two in step.

#define HAS_MATRIX  0
#define HAS_KEY_LED 0
#define HAS_BUZZER  0
#define HAS_ONBOARD_LED 1

// --- Display: 0.96" SSD1306 128x64 OLED, 4-wire SPI ---
#define DISPLAY_SSD1306
#define DISPLAY_MONO 1
static const int DISPLAY_W = 128, DISPLAY_H = 64;
static const uint8_t DISPLAY_ROTATION = 0;  // 2 = upside down
#define DISPLAY_SPI_BUS VSPI  // FSPI is the flash chip's bus on this ESP32
// In the order of the module's header, skipping D5 (a boot-mode pin)
#define DISPLAY_SCK  16  // D0 / CLK, board label RX2
#define DISPLAY_MOSI 17  // D1 / DIN, board label TX2
#define OLED_RST     18  // RES
#define OLED_DC      19  // DC
#define OLED_CS      21  // CS

// GFX font scale: 1 = 6x8 px per character, 2 = 12x16
static const uint8_t TERM_TEXT_SIZE = 2;    // newest text
static const uint8_t TERM_SMALL_TEXT_SIZE = 1;  // older text
static const uint8_t FOOTER_TEXT_SIZE = 1;  // footer strip at the bottom
static const uint8_t MENU_TEXT_SIZE = 1;    // settings menu

// Morse chart layout, px
static const int CHART_COLS = 5;
static const int CHART_CODE_X = 7;    // code starts this far right of the letter
static const int CHART_SYMBOL_W = 4;  // monospace cell for a dot or a dash
static const int CHART_DASH_W = 3, CHART_DOT_W = 1;

// --- Onboard LED, shows signals ---
#define ONBOARD_LED_RGB 0
#define ONBOARD_LED_PIN 2  // usual place for the blue LED, HIGH = on

// --- Keys, LOW when pressed (see controls.h) ---
#define CONTROLS_TWO_KEYS 0
static const KeyPin KEYS[] = {
  {4, KEY_PRIMARY, 1.0},  // breadboard button to GND, board label D4
  {0, KEY_PRIMARY, 1.0},  // the board's BOOT button, the same key
};
// Bare buttons bounce more than the Axiometa module
static const uint32_t DEBOUNCE_MS = 15;
