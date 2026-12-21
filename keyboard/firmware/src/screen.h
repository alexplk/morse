// The 1.69" 280 × 240 ST7789 screen, drawn by a task of its own so a slow frame
// never holds up reading the keys.

#pragma once
#include "engine/engine.h"
#include "shell/shell.h"

namespace screen {

void begin(const kb::Layout &layout);
// Shows this view as soon as the frame being drawn is out, turning the screen on or
// (asleep) off as needed. Returns at once; views that arrive faster than they can be
// drawn are skipped, the last one is not.
void show(const shell::View &view);
// Milliseconds the last frame took to draw and to send.
extern volatile uint16_t drawMs, sendMs;

}  // namespace screen
