#include "code/mnemonics.h"
#include <string.h>

struct Mnemonic {
  const char *pattern;
  const char *phrase;
};

// Any length works: a phrase too wide for the footer shows its end and clips
// the start. The bars mark the last character that fits whole, spaces included:
// 21 on elegoo_oled, 26 on genesis_mini.
static const Mnemonic MNEMONICS[] = {
  //       |--------------------|----|
  {".",    "eh"},                                    // E
  {"..",   "and I"},                                 // I
  {"...",  "and I sit"},                             // S
  {"....", "and I sit here"},                        // H
  {"...-", "and I sit voluntarily"},                 // V
  {"..-",  "and I urinate"},                         // U
  {"..-.", "and I urinate fast"},                    // F
  {".-",   "an animal"},                             // A
  {".-.",  "an animal runs"},                        // R
  {".-..", "an animal runs late"},                   // L
  {".--",  "an animal wandering"},                   // W
  {".--.", "an animal wandering past"},              // P
  {".---", "an animal wandering jauntily"},          // J
  {"-",    "trillion"},                              // T
  {"--",   "trillion million"},                      // M
  {"---",  "trillion million oboes"},                // O
  {"--.",  "trillion million greats"},               // G
  {"--..", "trillion million great zoos"},           // Z
  {"--.-", "trillion million great quarterbacks"},   // Q
  {"-.",   "trillion news"},                         // N
  {"-..",  "trillion new ducks"},                    // D
  {"-...", "trillion new duck bills"},               // B
  {"-..-", "trillion new duck x-rays"},              // X
  {"-.-",  "trillion new kangaroos"},                // K
  {"-.--", "trillion new kangaroos yodelling"},      // Y
  {"-.-.", "trillion new kangaroos caught"},         // C
  //       |--------------------|----|
};

const char *mnemonicFor(const char *pattern) {
  for (const Mnemonic &m : MNEMONICS) {
    if (strcmp(m.pattern, pattern) == 0) return m.phrase;
  }
  return nullptr;
}
