#pragma once
#include "link/protocol.h"

// Both ends of the conversation: builds this device's messages from its key
// and characters, and rebuilds every other user's from what arrives.
// Times are in ms and passed in, with no Arduino code, so tests/ can run it.

static const uint32_t SEND_EVERY_MS = 100;       // a new message this often while active, plus one per key change
static const uint32_t ACTIVE_MS = 3000;          // keep sending this long after the last event
static const uint32_t CHAR_EXPIRE_MS = 30000;    // older characters aren't sent again
static const int SESSION_WINDOW = 600;           // a bigger jump in message ID is a new session
static const uint32_t SESSION_QUIET_MS = 60000;  // so is this much silence
static const uint32_t MAX_LATENCY_MS = 200;      // longest expected from keying to hearing it
static const uint32_t CONFLICT_MS = 10000;       // how long an ID clash is remembered

// Playback of others' keying: a signal starts as soon as it can, and delay picked
// up from lost messages is made up by playing faster (see docs/protocol.md).
static const int PLAY_CHANGE_PERCENT = 20;      // most a signal is shortened to catch up
static const uint32_t PLAY_DELAY_OK_MS = 40;    // delay not worth catching up; evens out the radio
static const uint32_t PLAY_DELAY_MAX_MS = 1000; // past this, whole signals are skipped
static const uint32_t PLAY_JOIN_MS = 500;       // how far back it starts with a sender just heard
// Shortest signals played, in percent of the sender's time unit
static const int PLAY_MIN_DOT = 33;
static const int PLAY_MIN_PAUSE = 33;
static const int PLAY_MIN_DASH = 200;
static const int PLAY_DASH_FROM = 190;  // signals this long are dashes, allowing for rounding
static const uint32_t PLAY_MIN_MS = 20;  // at any speed

static const int MAX_PEERS = MAX_USER;
static const int PLAY_QUEUE = 40;
static const int TIMELINE = 100;  // signals kept per user, enough for the one on screen

// Stands in for characters that were lost on the way
static const char CHAR_LOST = '~';

// A signal's start on this device's clock. It lasts until the next one.
struct Edge {
  uint8_t id;
  bool on;
  uint32_t start;
};

// A signal waiting to be played
struct Queued {
  uint8_t id;
  bool on;
  bool prompt;       // heard as it began
  uint16_t ms;       // how long it lasted; 0 if unknown, or still going
  uint32_t heardAt;
};

struct Peer {
  uint16_t user;  // 0 = free
  uint32_t heardAt;
  uint16_t lastMessage;
  uint8_t lastChar;
  uint8_t speed;
  bool on;        // key state in the last message
  uint8_t signalId;
  uint32_t onAt;  // when that signal started
  int edgeCount;
  Edge edges[TIMELINE];  // oldest first
  int queueCount;
  Queued queue[PLAY_QUEUE];  // the one playing, then later ones; the last is still going
  uint32_t playStart;   // when the one playing started
  uint32_t liveStart;   // when the last one started
};

class Link {
 public:
  // Called for each new character from another user, in order. CHAR_LINE_BREAK
  // also marks the start of a new session.
  void (*onChar)(uint16_t user, char c) = nullptr;

  // seed makes the starting IDs random, so a reboot looks like a new session
  void begin(uint16_t user, uint32_t seed);
  // Changing ID forgets what was sent, so it isn't repeated under the new one
  void setUser(uint16_t user);

  // This device's events
  void key(bool on, uint32_t at);
  void character(char c, uint32_t now);
  // The next message if one is due, as its length, else 0
  int build(uint32_t now, float speed, uint8_t *out);
  bool active(uint32_t now) const;

  // A message heard at time `now`. False if it was ignored.
  bool receive(const uint8_t *data, int len, uint32_t now);
  // Whether a user's key is down, by the last message heard
  bool keyNow(uint16_t user, uint32_t now) const;
  // Whether it's down in playback, which call often
  bool play(uint16_t user, uint32_t now);
  // How far playback is behind, in ms
  uint32_t playDelay(uint16_t user, uint32_t now) const;
  // Whether it was down at time t, by the rebuilt timeline
  bool keyOn(uint16_t user, uint32_t t) const;
  const Peer *peers() const { return peerList; }
  // Someone else was heard with this device's ID
  bool conflict(uint32_t now) const;

 private:
  uint16_t me = 0, messageId = 0;
  bool hasEvent = false;
  uint32_t lastEvent = 0, nextSend = 0;

  bool on = false;
  uint8_t signalId = 0;
  int startCount = 0;
  uint32_t starts[MAX_SIGNALS];  // newest first

  uint8_t charId = 0;
  int sentCount = 0;
  struct { char c; uint32_t at; } sent[MAX_CHARS];  // newest first

  bool clashed = false;
  uint32_t clashedAt = 0;

  Peer peerList[MAX_PEERS] = {};
  Peer *findPeer(uint16_t user, uint32_t now);
  void queueSignals(Peer &p, const Message &m, uint32_t now);
  void placeSignals(Peer &p, const Message &m, uint32_t now);
  void event(uint32_t now);
};
