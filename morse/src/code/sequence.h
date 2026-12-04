#pragma once
#include <Arduino.h>
#include "config/constants.h"

// Draws one Morse sequence (a letter) on the matrix, one signal per row.
// A dot takes one LED and the next signal goes below it. A dash takes two
// LEDs and the next signal goes below and one column right. Past row 5 the
// cursor wraps to the top, alternating R1C3, R1C1, R1C3, ...
// A command takes three LEDs and is only possible as a letter's first signal.
// Finished signals stay at SETTLED_LEVEL brightness.

// Signal kinds, valued by how many LEDs they take
enum Signal { DOT = 1, DASH = 2, COMMAND = 3 };

Signal classify(uint32_t heldMs, bool commandAllowed);

// Clear the matrix and put the cursor at R1C1
void seqStart();
// Live view of the signal being keyed, held for heldMs so far
void seqDrawHeld(uint32_t heldMs, bool commandAllowed);
// Draw the finished signal at full colour, settled brightness, and move the cursor on
void seqCommit(Signal s);
