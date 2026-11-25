#pragma once
#include "protocol.h"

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

static const int MAX_PEERS = MAX_USER;
static const int TIMELINE = 48;  // signals kept per user

// Stands in for characters that were lost on the way
static const char CHAR_LOST = '~';

// A signal's start on this device's clock. It lasts until the next one.
struct Edge {
  uint8_t id;
  bool on;
  uint32_t start;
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
  void placeSignals(Peer &p, const Message &m, uint32_t now);
  void event(uint32_t now);
};
