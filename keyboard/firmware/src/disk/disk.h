// The USB disk: 128 KB of the chip's own flash, right below the space the core
// keeps for itself. Firmware updates leave it alone.

#pragma once
#include <stdint.h>

namespace disk {

// Call before USB connects. Makes the disk with this file on it if there is none.
// False if the firmware has grown into its space.
bool begin(const char *fileName, const char *text);
// Call often. True once after the computer changed something and has stopped writing.
bool changed();
// fat::readFile on the disk.
int32_t readFile(const char *name, char *data, uint32_t size);
// fat::writeFile on the disk. A computer doesn't notice changes under it, so this
// disconnects USB while it writes: takes about a second.
bool writeFile(const char *name, const char *data, uint32_t len);

}  // namespace disk
