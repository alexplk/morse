#pragma once
#include <stdint.h>

// The radio message: layout, encoding and limits. See docs/protocol.md.
// Plain C++ with no Arduino code, so tests/ can run it on a computer.

static const uint8_t PROTOCOL_MAGIC = 'M';
static const uint8_t PROTOCOL_VERSION = 1;

static const int MSG_MAX = 27;      // bytes, what fits in one BLE advert
static const int MSG_FIXED = 9;     // everything except durations and characters
static const int MAX_SIGNALS = 15;  // 4-bit count
static const int MAX_CHARS = MSG_MAX - MSG_FIXED;

// Durations are 4 bits on a log scale from MIN to MAX
static const uint32_t DURATION_MIN_MS = 20;
static const uint32_t DURATION_MAX_MS = 2000;
static const int DURATION_LEVELS = 16;

// Speeds by index, as multipliers of every unit-based time: 0 extra slow .. 4 extra fast
static const float SPEED_FACTORS[] = {4, 2, 1, 0.5, 0.25};
static const int SPEED_COUNT = 5;
static const uint32_t SPEED_UNIT_MS = 120;  // time unit at multiplier 1

// Characters besides printable ASCII
static const char CHAR_LINE_BREAK = '\n';
static const char CHAR_BAD = 0x7F;  // a letter the sender couldn't read

// Sender IDs 1..26 show as letters
static const int MAX_USER = 26;
inline char userLetter(int user) { return 'A' + user - 1; }

struct Message {
  uint16_t sender;
  uint16_t id;
  bool on;           // key state, that is the state of the latest signal
  uint8_t speed;     // index into SPEED_FACTORS
  uint8_t signalId;  // of the latest signal
  uint8_t signalCount;
  uint8_t durations[MAX_SIGNALS];  // 0..15, newest first; [0] is the latest signal's age
  uint8_t charId;                  // of the latest character
  uint8_t charCount;
  char chars[MAX_CHARS];           // newest first
};

// 0..15; only valid up to DURATION_MAX_MS
uint8_t durationEncode(uint32_t ms);
uint32_t durationDecode(uint8_t q);
// Index of the closest speed
uint8_t speedIndex(float factor);

// Most characters that fit beside this many signals
int charsThatFit(int signalCount);
// Writes at most MSG_MAX bytes and returns the length
int messageEncode(const Message &m, uint8_t *out);
// False if it isn't a valid message of this version
bool messageDecode(const uint8_t *in, int len, Message &m);
