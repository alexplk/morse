#include "link/link.h"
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
  if (fresh) p.queueCount = 0;
  queueSignals(p, m, now);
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

// --- Playback ---

static void push(Peer &p, const Queued &q) {
  if (p.queueCount == PLAY_QUEUE) {  // can't be within the longest delay
    memmove(p.queue, p.queue + 2, sizeof(Queued) * (PLAY_QUEUE - 2));
    p.queueCount -= 2;
    p.playStart = q.heardAt;
  }
  p.queue[p.queueCount++] = q;
}

// Sender's time unit, percent of it, but not less than can be heard
static uint32_t units(const Peer &p, int percent) {
  uint32_t ms = SPEED_UNIT_MS * SPEED_FACTORS[p.speed] * percent / 100;
  return ms < PLAY_MIN_MS ? PLAY_MIN_MS : ms;
}

// Queues the signals that are new, and how long the one before them lasted
void Link::queueSignals(Peer &p, const Message &m, uint32_t now) {
  int n = m.signalCount;
  if (n == 0) {
    // Held or quiet too long to have an age
    if (p.queueCount && p.queue[p.queueCount - 1].id == m.signalId) return;
    p.queueCount = 0;
    push(p, {m.signalId, false, false, 0, now});
    p.playStart = p.liveStart = now;
    return;
  }

  bool prompt = m.durations[0] == 0;  // sent as the latest signal began
  uint32_t age = prompt ? 0 : durationDecode(m.durations[0]);
  int added = p.queueCount ? (int8_t)(m.signalId - p.queue[p.queueCount - 1].id) : 0;
  if (p.queueCount == 0 || added < 0) {
    // First heard of this sender's keying: the message as it began may have been
    // lost, so go back to a tone that's recent
    int first = 0;
    uint32_t back = age;
    for (int i = 1; i < n; i++) {
      back += durationDecode(m.durations[i]);
      if (back > PLAY_JOIN_MS) break;
      if (m.on == (i % 2 == 0)) first = i;
    }
    p.queueCount = 0;
    for (int i = first; i >= 0; i--) {
      push(p, {(uint8_t)(m.signalId - i), i % 2 ? !m.on : m.on, i == 0 && prompt,
               (uint16_t)(i ? durationDecode(m.durations[i]) : 0), now});
    }
    p.playStart = now;
    p.liveStart = now - age;
    return;
  }
  if (added == 0) return;

  Queued &last = p.queue[p.queueCount - 1];
  if (added < n) {
    uint32_t ms = durationDecode(m.durations[added]);
    // Its start and end were both heard as they happened, which is finer than
    // the encoding; the encoding still bounds it
    if (added == 1 && prompt && last.prompt) {
      uint32_t heard = now - last.heardAt, least = ms * 86 / 100, most = ms * 116 / 100;
      ms = heard < least ? least : heard > most ? most : heard;
    }
    last.ms = ms;
  }
  bool lastOn = last.on;
  for (int i = (added < n ? added : n) - 1; i >= 0; i--) {
    bool on = i % 2 ? !m.on : m.on;
    // Signals between were lost: keep two tones apart
    if (on && lastOn) push(p, {(uint8_t)(m.signalId - i - 1), false, false, (uint16_t)units(p, PLAY_MIN_PAUSE), now});
    push(p, {(uint8_t)(m.signalId - i), on, i == 0 && prompt, (uint16_t)(i ? durationDecode(m.durations[i]) : 0), now});
    lastOn = on;
  }
  p.liveStart = now - age;
}

// What's left to play up to the present, if each signal takes as long as it did
static uint32_t delayOf(const Peer &p, uint32_t now) {
  if (p.queueCount < 2) return 0;
  uint32_t played = since(now, p.playStart), ms = since(now, p.liveStart);
  if (played < p.queue[0].ms) ms += p.queue[0].ms - played;
  for (int i = 1; i < p.queueCount - 1; i++) ms += p.queue[i].ms;
  return ms;
}

// How long to play a signal that has ended, at some delay
static uint32_t playLength(const Peer &p, const Queued &q, uint32_t delay) {
  if (q.ms == 0) return 0;
  uint32_t ms = q.ms, least = ms * (100 - PLAY_CHANGE_PERCENT) / 100;
  uint32_t over = delay > PLAY_DELAY_OK_MS ? delay - PLAY_DELAY_OK_MS : 0;
  ms = over < ms - least ? ms - over : least;
  int shortest = !q.on ? PLAY_MIN_PAUSE : q.ms >= units(p, PLAY_DASH_FROM) ? PLAY_MIN_DASH : PLAY_MIN_DOT;
  uint32_t floor = units(p, shortest);
  return ms < floor ? floor : ms;
}

static void drop(Peer &p, int n) {
  p.queueCount -= n;
  memmove(p.queue, p.queue + n, sizeof(Queued) * p.queueCount);
}

bool Link::play(uint16_t user, uint32_t now) {
  for (Peer &p : peerList) {
    if (p.user != user) continue;
    while (p.queueCount > 1) {
      uint32_t delay = delayOf(p, now), length = playLength(p, p.queue[0], delay);
      if (delay > PLAY_DELAY_MAX_MS && !p.queue[0].on) {
        if (p.queueCount > 2) {  // skip a tone and go on to the pause after it
          drop(p, 2);
          p.playStart = now;
          continue;
        }
        length = 0;
      }
      if (since(now, p.playStart) < (int32_t)length) break;
      drop(p, 1);
      // Where this one should have ended, unless the next wasn't known yet
      p.playStart += length;
      if (since(p.queue[0].heardAt, p.playStart) > 0) p.playStart = p.queue[0].heardAt;
    }
    // Off after the longest duration, in case the release was lost
    return p.queueCount && p.queue[0].on && since(now, p.playStart) < (int32_t)DURATION_MAX_MS;
  }
  return false;
}

uint32_t Link::playDelay(uint16_t user, uint32_t now) const {
  for (const Peer &p : peerList) {
    if (p.user == user) return delayOf(p, now);
  }
  return 0;
}

bool Link::conflict(uint32_t now) const {
  return clashed && since(now, clashedAt) < (int32_t)CONFLICT_MS;
}
