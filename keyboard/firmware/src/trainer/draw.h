// Draws a trainer view into a frame in memory. No screen access, so the host tests
// can save the frames as pictures.

#pragma once
#include <stdint.h>

#include "../battery/battery.h"
#include "../shell/pairs.h"
#include "../shell/reader.h"
#include "trainer.h"

namespace trainer {

// The screen in landscape. Its glass has rounded corners of about 40 px.
static const int16_t WIDTH = 280;
static const int16_t HEIGHT = 240;

// frame: WIDTH × HEIGHT RGB565 pixels, high byte first (as the screen takes them).
// With a title, that and a line and a hint under it stand where the text goes.
void draw(const View &view, const kb::Layout &layout, uint16_t *frame, const char *title = "", const char *detail = "",
          const char *hint = "");
// One of three pages of Morse code: letters, numbers and symbols, more symbols.
void drawChart(uint8_t page, uint16_t *frame);
// Only a title and a line under it.
void drawMessage(const char *title, const char *detail, uint16_t *frame);
void drawBattery(const battery::Reading &reading, uint16_t *frame);
// The config app. Its text is wrapped to ROW_WIDTH by charWidth().
static const float ROW_WIDTH = 236;
float charWidth(char c);
void drawText(const reader::View &view, uint16_t *frame);
// Media keys or a MIDI pad: a title, and the keys with what they do (media: drawn).
void drawKeys(const char *title, const char *detail, const char *hint, const char (*keys)[24], bool media, uint8_t held,
              const kb::Layout &layout, uint16_t *frame);
// The pair app: the devices or a question, and what the keys do.
void drawPairs(const pairs::View &view, const kb::Layout &layout, uint16_t *frame);

}  // namespace trainer
