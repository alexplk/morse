#include "config.h"

#include <string.h>

namespace config {

static bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r'; }

// Cuts the spaces off both ends, in place.
static char *trim(char *s) {
  while (isSpace(*s)) s++;
  char *end = s + strlen(s);
  while (end > s && isSpace(end[-1])) end--;
  *end = 0;
  return s;
}

static char lower(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }

static bool same(const char *a, const char *b) {
  for (; *a && *b; a++, b++)
    if (lower(*a) != lower(*b)) return false;
  return *a == *b;
}

bool Config::fail(uint16_t line, const char *what) {
  error_ = what;
  errorLine_ = line;
  return false;
}

bool Config::parse(uint16_t len) {
  entryCount_ = paramCount_ = 0;
  error_ = nullptr;
  errorLine_ = 0;
  text_[len] = 0;
  uint16_t line = 0, keyLine = 0;
  for (char *next = text_; next;) {
    char *s = next;
    next = strchr(s, '\n');
    if (next) *next++ = 0;
    line++;
    s = trim(s);
    if (!*s) continue;
    Entry *entry = entryCount_ ? &entries_[entryCount_ - 1] : nullptr;
    if (*s == '/') {
      if (entry && !entry->command && !entry->paramCount) return fail(keyLine, "no command");
      const char *key = trim(s + 1);
      if (!*key) return fail(line, "no key");
      if (find(key)) return fail(line, "key used twice");
      if (entryCount_ == MAX_ENTRIES) return fail(line, "too many entries");
      entries_[entryCount_++] = Entry{key, nullptr, paramCount_, 0};
      keyLine = line;
      continue;
    }
    if (!entry) continue;  // notes before the first entry
    char *colon = strchr(s, ':');
    if (!entry->command && !entry->paramCount && !colon) {
      entry->command = s;
      continue;
    }
    if (!colon) return fail(line, "no colon");
    *colon = 0;
    const char *name = trim(s);
    if (!*name) return fail(line, "no name");
    if (paramCount_ == MAX_PARAMS) return fail(line, "too many params");
    params_[paramCount_++] = Param{name, trim(colon + 1)};
    entry->paramCount++;
  }
  if (entryCount_ && !entries_[entryCount_ - 1].command && !entries_[entryCount_ - 1].paramCount) return fail(keyLine, "no command");
  return true;
}

const Entry *Config::find(const char *key) const {
  for (uint8_t i = 0; i < entryCount_; i++)
    if (same(entries_[i].key, key)) return &entries_[i];
  return nullptr;
}

const char *Config::param(const Entry &entry, const char *name) const {
  for (uint8_t i = 0; i < entry.paramCount; i++)
    if (same(param(entry, i).name, name)) return param(entry, i).value;
  return nullptr;
}

}  // namespace config
