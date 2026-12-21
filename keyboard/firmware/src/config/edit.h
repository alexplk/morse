// Changes one entry in the text of a config file and leaves the rest as typed.
#pragma once
#include <stdint.h>

namespace config {

// Both return the new length, or -1 (no room, or no such key). text isn't terminated.
int32_t addKeyboard(char *text, uint16_t len, uint16_t size, const char *key, const char *device);
int32_t removeEntry(char *text, uint16_t len, const char *key);

}  // namespace config
