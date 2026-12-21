// The pair app: the Bluetooth keyboards in the config, to browse, add and delete.
// No I/O: key() says what has to be done.

#pragma once
#include <stdint.h>

#include "../config/config.h"

namespace pairs {

static const uint8_t ROWS = 4;  // that fit on the screen

struct View {
  struct Row {
    char name[24];
    char key[8];
    bool paired;
    bool selected;
  } rows[ROWS];
  uint8_t count;     // rows used
  bool more[2];      // above, below
  bool asking;       // title is a question: yes or no
  char title[40];    // instead of the rows: a question, or what is wrong
  char detail[40];
  uint8_t held;      // bit i: key i is down
};

enum class Do : uint8_t { Nothing, Exit, Add, Delete };

class Pairs {
 public:
  void open();
  // A key went down or up; held: the keys down now. A key acts when it comes up, and
  // only if it was alone, so a hand put down to sleep doesn't delete anything.
  // seed: any changing number, picks the new name.
  Do key(const config::Config &config, uint8_t key, bool down, uint8_t held, uint32_t seed);
  // For Add and Delete: the entry's key and device.
  const char *entryKey() const { return key_; }
  const char *device() const { return device_; }
  // Shown until the next key.
  void fail(const char *what) { failed_ = what; }
  // paired: whether a device is paired under a name.
  void fill(View &view, const config::Config &config, bool (*paired)(const char *name)) const;

 private:
  enum class Ask : uint8_t { No, Add, Delete };
  bool pickNew(const config::Config &config, uint32_t seed);

  Ask ask_ = Ask::No;
  uint8_t selected_ = 0;
  uint8_t held_ = 0;
  int8_t alone_ = -1;  // the key that went down with no other
  char key_[24] = "";
  char device_[24] = "";
  const char *failed_ = nullptr;
};

// How many Bluetooth keyboards the config has.
uint8_t count(const config::Config &config);
// How many of them have this name (any case).
uint8_t named(const config::Config &config, const char *device);

}  // namespace pairs
