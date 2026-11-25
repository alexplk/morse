#include "mnemonics.h"
#include <string.h>

struct Mnemonic {
  const char *pattern;
  const char *phrase;
};

// Width limits, spaces included. The bars below mark the last character that
// fits: 26 at normal spacing, then 28 tightened (four words). Past 28, every
// three i's or l's make room for one more; otherwise leading words are dropped.
static const Mnemonic MNEMONICS[] = {
  //       |-------------------------|-|
  {".",    "eh"},                              // E
  {"..",   "and I"},                           // I
  {"...",  "and I sit"},                       // S
  {"....", "and I sit here"},                  // H
  {"...-", "and I sit voluntarily"},           // V
  {"..-",  "and I urinate"},                   // U
  {"..-.", "and I urinate fast"},              // F
  {".-",   "an animal"},                       // A
  {".-.",  "an animal runs"},                  // R
  {".-..", "an animal runs late"},             // L
  {".--",  "an animal wandering"},             // W
  {".--.", "an animal wandering past"},        // P
  {".---", "an animal wandering jauntily"},    // J
  {"-",    "trillion"},                        // T
  {"--",   "trillion million"},                // M
  {"---",  "trillion million oboes"},          // O
  {"--.",  "trillion million greats"},         // G
  {"--..", "trillion million great zoos"},     // Z
  {"--.-", "trilln mln great quarterbacks"},   // Q
  {"-.",   "trillion news"},                   // N
  {"-..",  "trillion new ducks"},              // D
  {"-...", "trillion new duck bills"},         // B
  {"-..-", "trillion new duck x-rays"},        // X
  {"-.-",  "trillion new kangaroos"},          // K
  {"-.--", "trilln new kangaroos yodelling"},  // Y
  {"-.-.", "trillion new kangaroos caught"},   // C
  //       |-------------------------|-|
};

const char *mnemonicFor(const char *pattern) {
  for (const Mnemonic &m : MNEMONICS) {
    if (strcmp(m.pattern, pattern) == 0) return m.phrase;
  }
  return nullptr;
}
