#pragma once
#include <Arduino.h>

// Axiometa Genesis Mini (ESP32-S3-Mini-N4R2) with AX22 modules

#define HAS_MATRIX  1
#define HAS_KEY_LED 1
#define HAS_BUZZER  1
#define HAS_ONBOARD_LED 1

// --- Display: P1, 0.96" IPS ST7735 160x80 ---
#define DISPLAY_ST7735
#define DISPLAY_MONO 0
static const int DISPLAY_W = 160, DISPLAY_H = 80;
// 3 reads the right way up relative to the PCB print; the module is mounted upside down
static const uint8_t DISPLAY_ROTATION = 1;
#define TFT_CS  P1_IO0
#define TFT_RST P1_IO1
#define TFT_DC  P1_IO2
// Shared SPI bus
#define DISPLAY_SPI_BUS FSPI
#define DISPLAY_SCK  SCK
#define DISPLAY_MOSI MOSI

// GFX font scale: 1 = 6x8 px per character, 2 = 12x16
static const uint8_t TERM_TEXT_SIZE = 2;    // newest text
static const uint8_t TERM_SMALL_TEXT_SIZE = 1;  // older text
static const uint8_t FOOTER_TEXT_SIZE = 1;  // footer strip at the bottom
static const uint8_t MENU_TEXT_SIZE = 1;    // settings menu

// Morse chart layout, px
static const int CHART_COLS = 4;
static const int CHART_CODE_X = 9;    // code starts this far right of the letter
static const int CHART_SYMBOL_W = 7;  // monospace cell for a dot or a dash
static const int CHART_DASH_W = 5, CHART_DOT_W = 2;

// --- Matrix: P2, WS2812 5x5 ---
#define MATRIX_PIN P2_IO1
// Global LED brightness, 0..255. This is "100%": colours at 255 show at this level.
static const uint8_t MATRIX_MAX_BRIGHTNESS = 30;
// Every row runs the same direction (no zigzag). With the module upside down
// the strip starts at R5C5 and runs right to left, bottom row first.
static inline int matrixIndex(int row, int col) { return (5 - row) * 5 + (5 - col); }

// --- Keys, LOW when pressed ---
// P3: tactile LED button (AX22-0050), with its own pull-up and RC debounce. Optional.
#define MAIN_KEY_PIN P3_IO1
#define KEY_LED_PIN  P3_IO2  // HIGH = on
// Onboard user button, a second key
#define ONBOARD_KEY_PIN USER_BUTTON
// The module filters bounce in hardware (1ms RC); this catches anything left
static const uint32_t DEBOUNCE_MS = 10;

// --- Onboard LED, shows signals along with the key LED ---
#define ONBOARD_LED_RGB 1  // addressable, lit green
#define ONBOARD_LED_PIN RGB_LED
static const uint8_t ONBOARD_LED_MAX = 60;  // 0..255, what the LED setting's full level gives

// --- Buzzer: P4, passive ---
#define BUZZER_PIN P4_IO1
static const uint32_t TONE_HZ = 440;  // buzzer resonance is ~2700
// Per-key volume, 0..1, multiplied by the Beeps setting (perceived loudness)
static const float VOLUME_MAIN_KEY = 1.0;
static const float VOLUME_ONBOARD_KEY = 0.0;
static const float VOLUME_OTHERS = 1.0;  // other users' keying, by radio
