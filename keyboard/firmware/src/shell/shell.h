// Which app is running, and which one a word typed while asleep starts. No I/O:
// the firmware does what it says, and the host tests type into it.

#pragma once
#include <stdint.h>

#include "../battery/battery.h"
#include "../config/config.h"
#include "../engine/engine.h"
#include "../midi/pad.h"
#include "../trainer/trainer.h"
#include "pairs.h"
#include "reader.h"

namespace shell {

enum class App : uint8_t {
  Asleep,    // screen off; typing a config key starts its app
  Trainer,   // typing only shows on the screen
  Keyboard,  // the same over USB or Bluetooth
  Morse,     // chart of Morse code
  Pair,      // Bluetooth devices: add and delete (pairs.h)
  Battery,   // how full the battery is
  Config,    // the config file, to read
  Midi,      // a MIDI controller, over USB or Bluetooth (midi/pad.h)
  Message,   // a command that can't run: says why, then back to sleep
};

static const uint8_t CHART_PAGES = 3;

// How the keyboard is connected now.
// BtConnected: for MIDI, also listening.
enum class Link : uint8_t { None, Usb, BtPairing, BtLooking, BtConnected, BtNotListening };

// Everything the screen shows.
struct View {
  App app;
  trainer::View trainer;
  uint8_t page;     // Morse: chart page
  pairs::View pairs;  // Pair
  battery::Reading battery;  // Battery
  reader::View config;  // Config
  char keys[6][24];    // Keyboard with layout: media, Midi: what each key does
  bool media;          // the keys are media keys
  uint8_t held;        // Keyboard (media), Midi: bit i, key i is down
  char title[24];   // in place of the text: what has just started, or what is wrong
  char detail[48];
  char hint[32];
};

class Shell {
 public:
  App app() const { return app_; }
  // Runs an entry's command.
  void start(const config::Config &config, const config::Entry &entry);
  void sleep();
  // A key went down in the app: the text takes the title's place.
  void typing() { fresh_ = false; }
  // While asleep: what the interpreter typed. Returns the entry to start once its
  // whole key has been typed, or nullptr.
  const config::Entry *typed(const config::Config &config, const kb::Output &out);
  // While asleep: a long pause, start the word over.
  void forget() { word_[0] = 0; }
  // Whether typing goes to the computer over USB.
  bool typesToUsb() const { return (app_ == App::Keyboard || app_ == App::Midi) && !bluetooth_; }
  // The name of the Bluetooth keyboard to be, or nullptr.
  const char *bluetooth() const { return (app_ == App::Keyboard || app_ == App::Midi) && bluetooth_ ? name_ : nullptr; }
  // A keyboard of media keys (layout: media).
  bool media() const { return app_ == App::Keyboard && media_; }
  // The midi app's notes.
  const midi::Pad &pad() const { return pad_; }
  // The chart: turn pages, round and round.
  void turnPage(int8_t by) { page_ = (uint8_t)((page_ + CHART_PAGES + by) % CHART_PAGES); }
  void fill(View &view, const trainer::View &trainer, Link link) const;

 private:
  App app_ = App::Asleep;
  bool bluetooth_ = false;
  bool fresh_ = false;  // just started, nothing typed yet
  bool media_ = false;
  midi::Pad pad_;
  char problem_[40] = "";  // Message: what is wrong, or empty for an unknown command
  uint8_t page_ = 0;
  char word_[24] = "";
  char name_[24] = "";  // the Bluetooth device, or the unknown command
};

// The first entry with a command, or nullptr.
const config::Entry *firstApp(const config::Config &config);
// An entry that can't be started, because another's key is the beginning of its own
// (/t starts before /tr is typed out), or nullptr.
const config::Entry *hidden(const config::Config &config);

}  // namespace shell
