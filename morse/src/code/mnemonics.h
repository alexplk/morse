#pragma once

// Phrase for a Morse pattern like ".-", or nullptr if there isn't one.
// Each word is one signal: short words are dots, long ones dashes.
const char *mnemonicFor(const char *pattern);
