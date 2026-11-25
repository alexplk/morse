#pragma once
#include <Arduino.h>

// One block of data kept in flash across reboots. A write replaces the block
// whole: after a power cut it's either the old one or the new one.

void storageBegin();
// Bytes read, 0 if there's nothing or it's longer than size
int storageRead(void *data, int size);
// Holds up the sketch while the flash is busy. False if it failed.
bool storageWrite(const void *data, int size);
