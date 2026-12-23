#include "shell.h"

#include <stdio.h>
#include <string.h>

namespace shell {

static char lower(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }

// Whether `text` begins with `start`, in any case.
static bool begins(const char *text, const char *start) {
  for (; *start; text++, start++)
    if (lower(*text) != lower(*start)) return false;
  return true;
}
static bool same(const char *a, const char *b) { return begins(a, b) && strlen(a) == strlen(b); }

static void copy(char *to, size_t size, const char *from) {
  strncpy(to, from, size - 1);
  to[size - 1] = 0;
}

void Shell::start(const config::Config &config, const config::Entry &entry) {
  const char *command = entry.command ? entry.command : "";
  bluetooth_ = false;
  media_ = false;
  problem_[0] = 0;
  fresh_ = true;
  page_ = 0;
  name_[0] = word_[0] = 0;
  if (same(command, "trainer")) {
    app_ = App::Trainer;
  } else if (same(command, "keyboard")) {
    app_ = App::Keyboard;
    const char *layout = config.param(entry, "layout");
    media_ = layout && same(layout, "media");
  } else if (same(command, "midi")) {
    app_ = App::Midi;
    const char *where = nullptr;
    if (const char *wrong = midi::read(config, entry, pad_, where)) {
      app_ = App::Message;
      snprintf(problem_, sizeof(problem_), "%s: %s", where, wrong);
      return;
    }
  } else if (same(command, "morse")) {
    app_ = App::Morse;
  } else if (same(command, "pair")) {
    app_ = App::Pair;
  } else if (same(command, "battery")) {
    app_ = App::Battery;
  } else if (same(command, "config")) {
    app_ = App::Config;
  } else {
    app_ = App::Message;
    copy(name_, sizeof(name_), command);
  }
  if (app_ == App::Keyboard || app_ == App::Midi) {
    if (const char *device = config.param(entry, "bt")) {
      bluetooth_ = true;
      copy(name_, sizeof(name_), *device ? device : "keyboard");
    }
  }
}

void Shell::sleep() {
  app_ = App::Asleep;
  forget();
}

const config::Entry *Shell::typed(const config::Config &config, const kb::Output &out) {
  for (uint8_t i = 0; i < out.len; i++) {
    const char c = out.text[i];
    if (c <= ' ' || c > '~' || c == kb::UNKNOWN) {  // a space or a mistake starts over
      forget();
      continue;
    }
    const size_t len = strlen(word_);
    if (len + 1 == sizeof(word_)) forget();
    const char added[2] = {c, 0};
    strcat(word_, added);
    // A letter that leads nowhere may still be the first of a new word.
    for (uint8_t attempt = 0; attempt < 2; attempt++) {
      bool leads = false;
      for (uint8_t k = 0; k < config.count(); k++) {
        const config::Entry &e = config.entry(k);
        if (!e.command || !begins(e.key, word_)) continue;
        if (same(e.key, word_)) return &e;
        leads = true;
      }
      if (leads) break;
      copy(word_, sizeof(word_), attempt == 0 ? added : "");
    }
  }
  return nullptr;
}

void Shell::fill(View &v, const trainer::View &trainer, Link link) const {
  v.app = app_;
  v.trainer = trainer;
  v.page = page_;
  v.title[0] = v.detail[0] = v.hint[0] = 0;
  v.media = media();
  v.held = trainer.held;
  if (app_ == App::Message) {
    copy(v.title, sizeof(v.title), problem_[0] ? "Mistake in config" : "No such app");
    copy(v.detail, sizeof(v.detail), problem_[0] ? problem_ : name_);
  } else if (media_ || app_ == App::Midi) {
    static const char *const MEDIA[6] = {"play", "louder", "mute", "previous", "quieter", "next"};
    char what[40] = "Media";
    if (app_ == App::Midi) {
      char kind[24];
      midi::describe(pad_, kind, sizeof(kind));
      snprintf(what, sizeof(what), "%s, ch %u", kind, pad_.channel + 1);
    }
    for (uint8_t k = 0; k < 6; k++) {
      if (media_) copy(v.keys[k], sizeof(v.keys[k]), MEDIA[k]);
      else midi::label(pad_, k, v.keys[k], sizeof(v.keys[k]));
    }
    copy(v.title, sizeof(v.title), bluetooth_ ? name_ : "USB-C");
    switch (link) {
      case Link::Usb:
      case Link::BtConnected: copy(v.detail, sizeof(v.detail), what); break;
      case Link::BtNotListening:
        copy(v.detail, sizeof(v.detail), "connected, not listening");
        copy(v.hint, sizeof(v.hint), "connect in the MIDI app");
        break;
      case Link::BtLooking:
        copy(v.detail, sizeof(v.detail), "connecting...");
        if (!media_) copy(v.hint, sizeof(v.hint), "Mac: Audio MIDI Setup, Bluetooth");
        break;
      case Link::BtPairing:
        snprintf(v.detail, sizeof(v.detail), media_ ? "pair with \"Morse %s\"" : "connect to \"Morse %s MIDI\"", name_);
        if (!media_) copy(v.hint, sizeof(v.hint), "Mac: Audio MIDI Setup, Bluetooth");
        break;
      default: copy(v.detail, sizeof(v.detail), bluetooth_ ? "Bluetooth is off" : "not connected");
    }
  } else if (app_ == App::Trainer && fresh_) {
    copy(v.title, sizeof(v.title), "Trainer");
  } else if (app_ == App::Keyboard && !bluetooth_ && (fresh_ || link != Link::Usb)) {
    copy(v.title, sizeof(v.title), "USB-C");
    copy(v.detail, sizeof(v.detail), link == Link::Usb ? "Keyboard" : "not connected");
  } else if (app_ == App::Keyboard && bluetooth_ && (fresh_ || link != Link::BtConnected)) {
    copy(v.title, sizeof(v.title), name_);
    switch (link) {
      case Link::BtConnected: copy(v.detail, sizeof(v.detail), "Keyboard"); break;
      case Link::BtLooking:
        copy(v.detail, sizeof(v.detail), "connecting...");
        copy(v.hint, sizeof(v.hint), "hold .- to pair again");
        break;
      case Link::BtPairing: snprintf(v.detail, sizeof(v.detail), "pair with \"Morse %s\"", name_); break;
      default: copy(v.detail, sizeof(v.detail), "Bluetooth is off");
    }
  }
}

const config::Entry *firstApp(const config::Config &config) {
  for (uint8_t i = 0; i < config.count(); i++)
    if (config.entry(i).command) return &config.entry(i);
  return nullptr;
}

const config::Entry *hidden(const config::Config &config) {
  for (uint8_t i = 0; i < config.count(); i++) {
    for (uint8_t k = 0; k < config.count(); k++) {
      const config::Entry &a = config.entry(i), &b = config.entry(k);
      if (i != k && a.command && b.command && begins(b.key, a.key)) return &b;
    }
  }
  return nullptr;
}

}  // namespace shell
