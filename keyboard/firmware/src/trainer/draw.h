// Draws a trainer view into a frame in memory. No screen access, so the host tests
// can save the frames as pictures.

#pragma once
#include <stdint.h>

#include "trainer.h"

namespace trainer {

// The screen in landscape. Its glass has rounded corners of about 40 px.
static const int16_t WIDTH = 280;
static const int16_t HEIGHT = 240;

// frame: WIDTH × HEIGHT RGB565 pixels, high byte first (as the screen takes them).
void draw(const View &view, const kb::Layout &layout, uint16_t *frame);

}  // namespace trainer
