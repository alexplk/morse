// The config file: a list of commands, each under the key that runs it.
//
//   /t
//   trainer
//   param1: string value
//   param2: 42
//
// "/key" starts an entry, the next line is its command, and the lines after that
// are "name: value". An entry with only those (a layout, say) has no command. Blank lines, extra spaces and anything before the first entry
// don't matter. Values are plain text to the end of the line.

#pragma once
#include <stdint.h>

namespace config {

static const uint16_t MAX_TEXT = 4096;
static const uint8_t MAX_ENTRIES = 64;
static const uint8_t MAX_PARAMS = 128;

struct Param {
  const char *name;
  const char *value;
};

struct Entry {
  const char *key;
  const char *command;  // or nullptr
  uint8_t firstParam, paramCount;
};

class Config {
 public:
  // Fill text() with up to MAX_TEXT characters, then parse(). The entries point into it.
  char *text() { return text_; }
  // False if there is a mistake: see error() and errorLine() (from 1).
  bool parse(uint16_t len);
  const char *error() const { return error_; }
  uint16_t errorLine() const { return errorLine_; }

  uint8_t count() const { return entryCount_; }
  const Entry &entry(uint8_t i) const { return entries_[i]; }
  // The entry with this key (any case), or nullptr.
  const Entry *find(const char *key) const;
  // An entry's parameter, or nullptr.
  const char *param(const Entry &entry, const char *name) const;
  const Param &param(const Entry &entry, uint8_t i) const { return params_[entry.firstParam + i]; }

 private:
  bool fail(uint16_t line, const char *what);

  char text_[MAX_TEXT + 1];
  Entry entries_[MAX_ENTRIES];
  Param params_[MAX_PARAMS];
  uint8_t entryCount_ = 0, paramCount_ = 0;
  const char *error_ = nullptr;
  uint16_t errorLine_ = 0;
};

}  // namespace config
