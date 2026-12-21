// The 1.69" 280 × 240 screen, drawn by a task of its own so a slow frame never
// holds up reading the keys.

#pragma once
#include "engine/engine.h"
#include "trainer/trainer.h"

namespace screen {

// Starts the screen and its task. Its VCC must be on.
void begin(const kb::Layout &layout);
// Shows this view as soon as the frame being drawn is out. Returns at once; views
// that arrive faster than they can be drawn are skipped, the last one is not.
void show(const trainer::View &view);
// Milliseconds the last frame took to draw and to send.
extern volatile uint16_t drawMs, sendMs;

}  // namespace screen
