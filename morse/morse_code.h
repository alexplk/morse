#pragma once

// Character for a pattern of '.' and '-', or 0 if it isn't valid Morse
char morseDecode(const char *pattern);
// Pattern for a character (case-insensitive), or nullptr if it has none
const char *morseEncode(char c);
