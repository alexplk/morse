#pragma once
#include "link/link.h"

// Everyone's keying over the last TIMELINE_MS, scrolling from right to left in
// real time: a lane per user keying in that time, in their colour, with this
// device's at the bottom and others above in order of their letters.

// Others' keying is read from here
void timelineBegin(const Link &link);
// This device's key
void timelineKey(bool on, uint32_t at);
// Whether it has moved since it was last drawn
bool timelineDue();
// Draws on the canvas within rows y..y+h-1, which are blank
void timelineDraw(int y, int h);
