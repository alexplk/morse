#include "pad.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace midi {

static const char *const PITCHES[] = {"c", "c#", "d", "eb", "e", "f", "f#", "g", "ab", "a", "bb", "b"};

static char lower(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }
static bool same(const char *a, const char *b) {
  for (; *a && *b; a++, b++)
    if (lower(*a) != lower(*b)) return false;
  return *a == *b;
}

Pad drums() {
  Pad p;
  memset(&p, 0, sizeof(p));
  const uint8_t KIT[KEYS] = {49, 46, 51, 36, 38, 42};
  for (uint8_t k = 0; k < KEYS; k++) {
    p.notes[k][0] = KIT[k];
    p.count[k] = 1;
  }
  p.channel = 9;
  p.velocity = 100;
  p.play = Play::Drums;
  return p;
}

// A number from 1 to `max`, the whole value.
static bool number(const char *s, long max, long &n) {
  char *end;
  n = strtol(s, &end, 10);
  return end != s && !*end && n >= 1 && n <= max;
}

// One note at *s, moving past it. -1 if it isn't one.
static int note(const char *&s) {
  if (*s >= '0' && *s <= '9') {
    char *end;
    const long n = strtol(s, &end, 10);
    s = end;
    return n <= 127 ? (int)n : -1;
  }
  static const int8_t STEPS[] = {9, 11, 0, 2, 4, 5, 7};  // a to g
  const char letter = lower(*s);
  if (letter < 'a' || letter > 'g') return -1;
  int n = STEPS[letter - 'a'];
  s++;
  if (*s == '#' || lower(*s) == 's') n++, s++;
  else if (lower(*s) == 'b' && (s[1] == '-' || (s[1] >= '0' && s[1] <= '9'))) n--, s++;
  const bool minus = *s == '-';
  if (minus) s++;
  if (*s < '0' || *s > '9') return -1;
  const int octave = minus ? -(*s - '0') : *s - '0';
  s++;
  n += (octave + 1) * 12;
  return n >= 0 && n <= 127 ? n : -1;
}

static const uint8_t MAJOR[7] = {0, 2, 4, 5, 7, 9, 11}, MINOR[7] = {0, 2, 3, 5, 7, 8, 10};
// Scale degree d (from 0) of the bottom left first, then along.
static const uint8_t DEGREE_KEY[6] = {3, 4, 5, 0, 1, 2};

// Note `degree` steps up the scale from its first note at `base`.
static uint8_t step(const Pad &p, uint8_t base, uint8_t degree) {
  const uint8_t *scale = p.minor ? MINOR : MAJOR;
  return (uint8_t)(base + p.key + scale[degree % 7] + 12 * (degree / 7));
}

static void fillScale(Pad &p) {
  for (uint8_t d = 0; d < KEYS; d++) {
    const uint8_t k = DEGREE_KEY[d];
    if (p.play == Play::Bass) {
      p.notes[k][0] = step(p, 36, d);  // c2
      p.count[k] = 1;
    } else {
      for (uint8_t i = 0; i < 3; i++) p.notes[k][i] = step(p, 60, (uint8_t)(d + 2 * i));  // c4
      p.count[k] = 3;
    }
  }
}

// A key name like "eb" or "f#", the whole value. -1 if it isn't one.
static int keyName(const char *s) {
  char name[8];
  snprintf(name, sizeof(name), "%s4", s);
  const char *at = name;
  const int n = note(at);
  return n < 0 || *at || (*s >= '0' && *s <= '9') ? -1 : n % 12;
}

const char *read(const config::Config &c, const config::Entry &e, Pad &pad, const char *&where) {
  pad = drums();
  // What to play first, then the keys set one by one.
  for (uint8_t i = 0; i < e.paramCount; i++) {
    const config::Param &p = c.param(e, i);
    where = p.name;
    if (same(p.name, "play")) {
      if (same(p.value, "drums")) pad.play = Play::Drums;
      else if (same(p.value, "chords")) pad.play = Play::Chords;
      else if (same(p.value, "bass")) pad.play = Play::Bass;
      else return "drums, chords or bass";
    } else if (same(p.name, "key")) {
      const int k = keyName(p.value);
      if (k < 0) return "a key is c, eb, f# and so on";
      pad.key = (uint8_t)k;
    } else if (same(p.name, "scale")) {
      if (!same(p.value, "major") && !same(p.value, "minor")) return "major or minor";
      pad.minor = same(p.value, "minor");
    }
  }
  if (pad.play != Play::Drums) {
    pad.channel = 0;
    fillScale(pad);
  }
  for (uint8_t i = 0; i < e.paramCount; i++) {
    const config::Param &p = c.param(e, i);
    where = p.name;
    long n;
    if (same(p.name, "ch") || same(p.name, "channel")) {
      if (!number(p.value, 16, n)) return "a channel is 1 to 16";
      pad.channel = (uint8_t)(n - 1);
    } else if (same(p.name, "velocity")) {
      if (!number(p.value, 127, n)) return "velocity is 1 to 127";
      pad.velocity = (uint8_t)n;
    } else if (lower(p.name[0]) == 'r' && p.name[1] >= '1' && p.name[1] <= '2' && lower(p.name[2]) == 'c' &&
               p.name[3] >= '1' && p.name[3] <= '3' && !p.name[4]) {
      const uint8_t k = (uint8_t)((p.name[1] - '1') * 3 + p.name[3] - '1');
      pad.count[k] = 0;
      for (const char *s = p.value; *s;) {
        if (*s == ' ' || *s == ',') {
          s++;
          continue;
        }
        const int n = note(s);
        if (n < 0 || (*s && *s != ' ' && *s != ',')) return "not a note";
        if (pad.count[k] == MAX_NOTES) return "6 notes at most";
        pad.notes[k][pad.count[k]++] = (uint8_t)n;
      }
    }
    // Anything else (bt, layout) is for others.
  }
  where = nullptr;
  return nullptr;
}

uint8_t noteName(uint8_t n, char *out) {
  return (uint8_t)snprintf(out, 6, "%s%d", PITCHES[n % 12], n / 12 - 1);  // "c#-1" is the longest
}

static const char *drumName(uint8_t n) {
  switch (n) {
    case 35: case 36: return "kick";
    case 37: return "stick";
    case 38: case 40: return "snare";
    case 39: return "clap";
    case 41: case 43: return "low tom";
    case 42: return "hat";
    case 44: return "pedal hat";
    case 45: case 47: return "mid tom";
    case 46: return "open hat";
    case 48: case 50: return "high tom";
    case 49: case 57: return "crash";
    case 51: case 59: return "ride";
    case 52: return "china";
    case 53: return "bell";
    case 54: return "tambourine";
    case 55: return "splash";
    case 56: return "cowbell";
    default: return nullptr;
  }
}

void describe(const Pad &p, char *out, uint8_t size) {
  if (p.play == Play::Drums) snprintf(out, size, "drums");
  else snprintf(out, size, "%s %s %s", PITCHES[p.key], p.minor ? "minor" : "major", p.play == Play::Bass ? "bass" : "chords");
}

void label(const Pad &p, uint8_t key, char *out, uint8_t size) {
  out[0] = 0;
  const uint8_t *n = p.notes[key];
  if (p.play == Play::Drums && p.count[key] == 1 && drumName(n[0])) {
    snprintf(out, size, "%s", drumName(n[0]));
    return;
  }
  if (p.play == Play::Bass && p.count[key] == 1) {
    snprintf(out, size, "%s", PITCHES[n[0] % 12]);
    out[0] = (char)(out[0] - 'a' + 'A');
    return;
  }
  if (p.count[key] == 3 && n[1] > n[0] && n[2] > n[1]) {  // a triad: its name
    const uint8_t third = n[1] - n[0], fifth = n[2] - n[0];
    const char *kind = third == 4 && fifth == 7 ? "" : third == 3 && fifth == 7 ? "m" : third == 3 && fifth == 6 ? "dim" : nullptr;
    if (kind) {
      snprintf(out, size, "%s%s", PITCHES[n[0] % 12], kind);
      out[0] = (char)(out[0] - 'a' + 'A');
      return;
    }
  }
  uint8_t len = 0;
  for (uint8_t i = 0; i < p.count[key] && len + 6 < size; i++) {
    if (i) out[len++] = ' ';
    len += noteName(p.notes[key][i], out + len);
  }
  out[len] = 0;
}

}  // namespace midi
