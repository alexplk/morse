#include "link.h"
#include <string.h>

static int32_t since(uint32_t now, uint32_t then) { return (int32_t)(now - then); }

// --- Sending ---

void Link::begin(uint16_t user, uint32_t seed) {
  messageId = seed;
  signalId = seed >> 16;
  charId = seed >> 24;
  setUser(user);
}

void Link::setUser(uint16_t user) {
  me = user;
  startCount = sentCount = 0;
  hasEvent = clashed = on = false;
  memset(peerList, 0, sizeof(peerList));
}

void Link::event(uint32_t now) {
  if (!active(now)) nextSend = now;  // was idle: start right away
  hasEvent = true;
  lastEvent = now;
}

void Link::key(bool down, uint32_t at) {
  if (down == on) return;
  event(at);
  nextSend = at;  // key changes go out at once
  on = down;
  signalId++;
  memmove(starts + 1, starts, sizeof(starts[0]) * (MAX_SIGNALS - 1));
  starts[0] = at;
  if (startCount < MAX_SIGNALS) startCount++;
}

void Link::character(char c, uint32_t now) {
  event(now);
  charId++;
  memmove(sent + 1, sent, sizeof(sent[0]) * (MAX_CHARS - 1));
  sent[0].c = c;
  sent[0].at = now;
  if (sentCount < MAX_CHARS) sentCount++;
}

bool Link::active(uint32_t now) const {
  return hasEvent && since(now, lastEvent) < (int32_t)ACTIVE_MS;
}

int Link::build(uint32_t now, float speed, uint8_t *out) {
  if (!active(now) || since(now, nextSend) < 0) return 0;
  nextSend = now + SEND_EVERY_MS;

  Message m = {};
  m.sender = me;
  m.id = ++messageId;
  m.on = on;
  m.speed = speedIndex(speed);
  m.signalId = signalId;
  // The latest signal's age, then how long each earlier one lasted, up to the
  // first that's too long to encode
  for (int i = 0; i < startCount; i++) {
    uint32_t ms = (i == 0 ? now : starts[i - 1]) - starts[i];
    if (ms > DURATION_MAX_MS) break;
    m.durations[m.signalCount++] = durationEncode(ms);
  }
  m.charId = charId;
  int room = charsThatFit(m.signalCount);
  for (int i = 0; i < sentCount && i < room; i++) {
    if (since(now, sent[i].at) > (int32_t)CHAR_EXPIRE_MS) break;
    m.chars[m.charCount++] = sent[i].c;
  }
  return messageEncode(m, out);
}

// --- Receiving ---

// The user's slot, or the free or longest-silent one
Peer *Link::findPeer(uint16_t user, uint32_t now) {
  Peer *best = nullptr;
  for (Peer &p : peerList) {
    if (p.user == user) return &p;
    if (!best || (best->user && (!p.user || since(now, p.heardAt) > since(now, best->heardAt)))) best = &p;
  }
  memset(best, 0, sizeof(*best));
  return best;
}

bool Link::receive(const uint8_t *data, int len, uint32_t now) {
  Message m;
  if (!messageDecode(data, len, m)) return false;
  if (m.sender < 1 || m.sender > MAX_USER) return false;
  if (m.sender == me) {
    clashed = true;
    clashedAt = now;
    return false;
  }

  Peer &p = *findPeer(m.sender, now);
  int step = (int16_t)(m.id - p.lastMessage);
  bool known = p.user != 0;
  bool fresh = !known || step > SESSION_WINDOW || step < -SESSION_WINDOW ||
               since(now, p.heardAt) > (int32_t)SESSION_QUIET_MS;
  if (!fresh && step <= 0) return false;  // a repeat, or out of order

  p.user = m.sender;
  p.heardAt = now;
  p.lastMessage = m.id;
  p.speed = m.speed;

  int count = m.charCount;
  if (fresh) {
    p.edgeCount = 0;
    if (known && onChar) onChar(m.sender, CHAR_LINE_BREAK);
  } else {
    int added = (int8_t)(m.charId - p.lastChar);
    if (added < 0) added = 0;
    if (added > count && onChar) onChar(m.sender, CHAR_LOST);
    if (added < count) count = added;
  }
  p.lastChar = m.charId;
  for (int i = count - 1; i >= 0; i--) {
    if (onChar) onChar(m.sender, m.chars[i]);
  }

  // Held too long to have an age counts as off
  bool down = m.on && m.signalCount > 0;
  if (fresh || down != p.on || m.signalId != p.signalId) {
    p.on = down;
    p.signalId = m.signalId;
    p.onAt = m.signalCount ? now - durationDecode(m.durations[0]) : now;
  }
  placeSignals(p, m, now);
  return true;
}

// Pastes the message's signals into the user's timeline. Signals already there
// keep their times, and new ones are chained on by duration, so the rhythm
// doesn't pick up the radio's uneven delay. The chain is moved only if its end
// couldn't match the age of the latest signal.
void Link::placeSignals(Peer &p, const Message &m, uint32_t now) {
  int n = m.signalCount;
  if (n == 0) return;

  // In time order: oldest signal first
  Edge in[MAX_SIGNALS];
  uint32_t at = now;
  for (int i = 0; i < n; i++) {
    at -= durationDecode(m.durations[i]);
    in[n - 1 - i] = {(uint8_t)(m.signalId - i), i % 2 ? !m.on : m.on, at};
  }

  // Newest signal in the message that's already in the timeline
  int anchor = -1, anchorEdge = -1;
  for (int i = n - 1; i >= 0 && anchor < 0; i--) {
    for (int e = p.edgeCount - 1; e >= 0; e--) {
      // The ID is one byte, so ignore a match too old to be the same signal
      if (p.edges[e].id == in[i].id && p.edges[e].on == in[i].on &&
          since(now, p.edges[e].start) < 40000) {
        anchor = i;
        anchorEdge = e;
        break;
      }
    }
  }

  if (anchor >= 0) {
    int32_t move = since(p.edges[anchorEdge].start, in[anchor].start);
    for (int i = 0; i < n; i++) in[i].start += move;
    // Earlier signals already in the timeline keep their times too
    for (int i = anchor - 1, e = anchorEdge - 1; i >= 0 && e >= 0; i--, e--) {
      if (p.edges[e].id != in[i].id) break;
      in[i].start = p.edges[e].start;
    }

    if (anchor < n - 1) {
      // Age of the latest signal, give or take half a level, plus the delay
      uint32_t age = durationDecode(m.durations[0]);
      uint32_t least = m.durations[0] ? age * 85 / 100 : 0, most = age * 118 / 100 + MAX_LATENCY_MS;
      uint32_t &end = in[n - 1].start;
      int32_t fix = 0;
      if (since(now, end) < (int32_t)least) fix = since(now - least, end);
      if (since(now, end) > (int32_t)most) fix = since(now - most, end);
      // Take the correction up in a gap, never in a dot or dash
      uint32_t floor = in[anchor].start;
      bool moving = false;
      for (int i = anchor + 1; i < n; i++) {
        if (in[i].on) moving = true;
        if (moving) in[i].start += fix;
        if (since(in[i].start, floor) < 1) in[i].start = floor + 1;
        floor = in[i].start;
      }
    }
  }

  // Cut the timeline where the message begins and put the message there
  int keep = p.edgeCount;
  while (keep > 0 && since(p.edges[keep - 1].start, in[0].start) >= 0) keep--;
  int drop = keep + n - TIMELINE;
  if (drop > 0) {
    memmove(p.edges, p.edges + drop, sizeof(Edge) * (keep - drop));
    keep -= drop;
  }
  memcpy(p.edges + keep, in, sizeof(Edge) * n);
  p.edgeCount = keep + n;
}

bool Link::keyNow(uint16_t user, uint32_t now) const {
  for (const Peer &p : peerList) {
    // Off after the longest duration, in case the release was lost
    if (p.user == user) return p.on && since(now, p.onAt) < (int32_t)DURATION_MAX_MS;
  }
  return false;
}

bool Link::keyOn(uint16_t user, uint32_t t) const {
  for (const Peer &p : peerList) {
    if (p.user != user) continue;
    for (int e = p.edgeCount - 1; e >= 0; e--) {
      int32_t ms = since(t, p.edges[e].start);
      if (ms < 0) continue;
      // A signal whose end was lost is switched off after the longest duration
      return p.edges[e].on && ms < (int32_t)DURATION_MAX_MS;
    }
  }
  return false;
}

bool Link::conflict(uint32_t now) const {
  return clashed && since(now, clashedAt) < (int32_t)CONFLICT_MS;
}
