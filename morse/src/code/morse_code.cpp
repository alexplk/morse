#include "code/morse_code.h"
#include <ctype.h>
#include <string.h>

struct Code {
  const char *pattern;
  char ch;
};

// International Morse: letters, digits, common punctuation
static const Code CODES[] = {
  {".-", 'A'},     {"-...", 'B'},   {"-.-.", 'C'},   {"-..", 'D'},    {".", 'E'},
  {"..-.", 'F'},   {"--.", 'G'},    {"....", 'H'},   {"..", 'I'},     {".---", 'J'},
  {"-.-", 'K'},    {".-..", 'L'},   {"--", 'M'},     {"-.", 'N'},     {"---", 'O'},
  {".--.", 'P'},   {"--.-", 'Q'},   {".-.", 'R'},    {"...", 'S'},    {"-", 'T'},
  {"..-", 'U'},    {"...-", 'V'},   {".--", 'W'},    {"-..-", 'X'},   {"-.--", 'Y'},
  {"--..", 'Z'},

  {"-----", '0'},  {".----", '1'},  {"..---", '2'},  {"...--", '3'},  {"....-", '4'},
  {".....", '5'},  {"-....", '6'},  {"--...", '7'},  {"---..", '8'},  {"----.", '9'},

  {".-.-.-", '.'}, {"--..--", ','}, {"..--..", '?'}, {".----.", '\''}, {"-.-.--", '!'},
  {"-..-.", '/'},  {"-.--.", '('},  {"-.--.-", ')'}, {".-...", '&'},  {"---...", ':'},
  {"-.-.-.", ';'}, {"-...-", '='},  {".-.-.", '+'},  {"-....-", '-'}, {"..--.-", '_'},
  {".-..-.", '"'}, {"...-..-", '$'}, {".--.-.", '@'},
};

char morseDecode(const char *pattern) {
  for (const Code &code : CODES) {
    if (strcmp(code.pattern, pattern) == 0) return code.ch;
  }
  return 0;
}

const char *morseEncode(char c) {
  c = toupper(c);
  for (const Code &code : CODES) {
    if (code.ch == c) return code.pattern;
  }
  return nullptr;
}
