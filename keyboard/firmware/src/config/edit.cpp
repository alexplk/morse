#include "edit.h"

#include <stdio.h>
#include <string.h>

namespace config {

static bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r'; }
static char lower(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }

// If the line at `at` is "/key", where the key is; else -1. end: past the key.
static int32_t keyAt(const char *text, uint16_t len, uint16_t at, uint16_t &end) {
  while (at < len && isSpace(text[at])) at++;
  if (at == len || text[at] != '/') return -1;
  at++;
  while (at < len && isSpace(text[at])) at++;
  end = at;
  while (end < len && text[end] != '\n') end++;
  while (end > at && isSpace(text[end - 1])) end--;
  return at;
}

int32_t addKeyboard(char *text, uint16_t len, uint16_t size, const char *key, const char *device) {
  char entry[80];
  const int n = snprintf(entry, sizeof(entry), "/%s\nkeyboard\nbt: %s\n", key, device);
  // One empty line between it and what is there.
  uint8_t newlines = 0;
  while (newlines < 2 && len > newlines && text[len - 1 - newlines] == '\n') newlines++;
  const uint8_t gap = len ? 2 - newlines : 0;
  if (n < 0 || n >= (int)sizeof(entry) || (uint32_t)len + gap + n > size) return -1;
  memset(text + len, '\n', gap);
  memcpy(text + len + gap, entry, n);
  return len + gap + n;
}

int32_t removeEntry(char *text, uint16_t len, const char *key) {
  int32_t from = -1;
  uint16_t to = len;
  const size_t keyLen = strlen(key);
  for (uint16_t line = 0; line < len;) {
    uint16_t end = 0;
    const int32_t k = keyAt(text, len, line, end);
    if (k >= 0 && from >= 0) {
      to = line;
      break;
    }
    if (k >= 0 && end - k == (int32_t)keyLen) {
      size_t i = 0;
      while (i < keyLen && lower(text[k + i]) == lower(key[i])) i++;
      if (i == keyLen) from = line;
    }
    const char *next = (const char *)memchr(text + line, '\n', len - line);
    line = next ? (uint16_t)(next - text + 1) : len;
  }
  if (from < 0) return -1;
  memmove(text + from, text + to, len - to);
  return len - (to - from);
}

}  // namespace config
