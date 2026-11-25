#pragma once
#include <Arduino.h>

// AX22 module wiring on the Genesis Mini

// P1: 0.96" IPS ST7735 160x80, mounted upside down, on the shared SPI bus
#define TFT_CS  P1_IO0
#define TFT_RST P1_IO1
#define TFT_DC  P1_IO2

// P2: WS2812 5x5 matrix, mounted upside down
#define MATRIX_PIN P2_IO1

// P3: tactile LED button (AX22-0050). Button has its own pull-up and RC debounce.
#define BUTTON_PIN     P3_IO1  // LOW when pressed
#define BUTTON_LED_PIN P3_IO2  // HIGH = on

// Onboard user button, a second key
#define USER_BUTTON_PIN USER_BUTTON  // LOW when pressed

// P4: passive buzzer. Loudest near its 2.7kHz resonance.
#define BUZZER_PIN P4_IO1
