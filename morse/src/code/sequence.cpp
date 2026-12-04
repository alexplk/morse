#include "code/sequence.h"
#include "drivers/matrix.h"
#include "config/settings.h"

static int row, col;
static int wraps;
static int previewLeds;  // LEDs the live view has lit for the current signal

// Threshold each LED of a signal starts at: dot, dash, command
static uint32_t ledStart(int i) {
  return i == 0 ? 0 : i == 1 ? timing.dash : timing.command;
}

// Green (dot) -> red (dash) -> yellow (command), at brightness level 0..1
static uint32_t signalColor(float dashShift, float commandShift, float level) {
  float r = dashShift, g = 1 - dashShift;
  r += (1 - r) * commandShift;
  g += (1 - g) * commandShift;
  return mxColor(255 * r * level, 255 * g * level, 0);
}

// Finished signals dim on the LEDs but stay full brightness on the screen cursor
static uint32_t settledColor(Signal s, float level) {
  return signalColor(s >= DASH, s >= COMMAND, level);
}

static float fill(uint32_t ms) { return min(1.0f, FILL_START + timing.fillRate * ms); }
static float shift(uint32_t ms) { return min(1.0f, timing.colorShiftRate * ms); }

Signal classify(uint32_t heldMs, bool commandAllowed) {
  if (commandAllowed && heldMs >= timing.command) return COMMAND;
  if (heldMs >= timing.dash) return DASH;
  return DOT;
}

void seqStart() {
  row = 1;
  col = 1;
  wraps = 0;
  mxClear();
  mxShow();
}

void seqDrawHeld(uint32_t heldMs, bool commandAllowed) {
  Signal s = classify(heldMs, commandAllowed);
  float dashShift = s >= DASH ? shift(heldMs - timing.dash) : 0;
  float commandShift = s >= COMMAND ? shift(heldMs - timing.command) : 0;

  // Each LED fills from its own threshold; all share the current colour
  for (int i = 0; i < s; i++) {
    mxSet(row, col + i, signalColor(dashShift, commandShift, fill(heldMs - ledStart(i))));
  }
  previewLeds = s;
  mxShow();
}

void seqCommit(Signal s) {
  for (int i = 0; i < s; i++) mxSet(row, col + i, settledColor(s, SETTLED_LEVEL), settledColor(s, 1));
  // A release can settle on fewer LEDs than the live view drew
  for (int i = s; i < previewLeds; i++) mxSet(row, col + i, 0);
  mxShow();

  if (s == COMMAND) return;  // stands alone, no cursor movement

  if (s == DASH) col++;
  // Wrap to the top, alternating start columns: C1, C3, C1, ...
  row++;
  if (row > 5) {
    wraps++;
    row = 1;
    col = wraps % 2 ? 3 : 1;
  }
}
