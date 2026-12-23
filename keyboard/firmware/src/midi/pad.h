// What each key of the midi app plays, from its config entry:
//
//   /d
//   midi
//   ch: 10
//   velocity: 100
//   R2C1: 36
//   R1C1: c4 e4 g4
//
//   play: chords      drums (the default), chords or bass
//   key: eb           chords and bass: c is the default
//   scale: minor      or major, the default
//
// Chords and bass play the scale's degrees 1 to 6 from the bottom left: R2C1,
// R2C2, R2C3, then R1C1, R1C2, R1C3. Chords are triads from c4 up, bass single
// notes from c2. Notes are numbers (0 to 127) or names: c4 is 60, eb4 63, f#4 66
// (s for sharp works too, as # can't be keyed). R#C# sets a key's notes itself.

#pragma once
#include <stdint.h>

#include "../config/config.h"

namespace midi {

static const uint8_t KEYS = 6;  // R1C1, R1C2, R1C3, R2C1, R2C2, R2C3
static const uint8_t MAX_NOTES = 6;

enum class Play : uint8_t { Drums, Chords, Bass };

struct Pad {
  uint8_t notes[KEYS][MAX_NOTES];
  uint8_t count[KEYS];
  uint8_t channel;  // 0 to 15 (ch: 10 is 9)
  uint8_t velocity;
  Play play;
  uint8_t key;    // 0 c to 11 b
  bool minor;
};

// The General MIDI drum kit on channel 10: crash, open hat, ride / kick, snare, closed hat.
Pad drums();
// Reads an entry. Returns nullptr, or what is wrong, with the parameter in `where`.
const char *read(const config::Config &config, const config::Entry &entry, Pad &pad, const char *&where);
// "c4", "eb4", "c-1": out has room for 6. Returns the length.
uint8_t noteName(uint8_t note, char *out);
// For a key: a drum's name, a chord's (c, dm, bb), or the note names.
// What the pad plays, as "c major chords" or "drums".
void describe(const Pad &pad, char *out, uint8_t size);
void label(const Pad &pad, uint8_t key, char *out, uint8_t size);

}  // namespace midi
