// Two or three devices talking over a simulated radio. Run: tests/run.sh
#include "../morse/link.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
#include <map>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static std::map<int, std::string> got;
static void onChar(uint16_t u, char c) { got[u] += c; }

struct Press { uint32_t down, up; };

static void testDurations() {
  for (int q = 0; q < 16; q++) CHECK(durationEncode(durationDecode(q)) == q);
  CHECK(durationDecode(0) == 20 && durationDecode(15) == 2000);
  CHECK(durationEncode(0) == 0 && durationEncode(2000) == 15);
  for (uint32_t ms = 24; ms <= 2000; ms++) {
    double r = (double)durationDecode(durationEncode(ms)) / ms;
    CHECK(r > 0.84 && r < 1.18);
  }
}

static void testEncoding() {
  for (int signals = 0; signals <= MAX_SIGNALS; signals++) {
    Message m = {}, d;
    m.sender = 0x1234; m.id = 0xABCD; m.on = signals % 2; m.speed = 4;
    m.signalId = 200; m.signalCount = signals; m.charId = 99; m.charCount = charsThatFit(signals);
    for (int i = 0; i < signals; i++) m.durations[i] = i;
    for (int i = 0; i < m.charCount; i++) m.chars[i] = 'A' + i;
    uint8_t b[MSG_MAX];
    int n = messageEncode(m, b);
    CHECK(n == MSG_MAX);
    CHECK(messageDecode(b, n, d));
    CHECK(memcmp(&m, &d, sizeof(m)) == 0);
    for (int cut = 0; cut < n; cut++) messageDecode(b, cut, d);  // must not crash
    b[1] = 9;
    CHECK(!messageDecode(b, n, d));
  }
  // Random bytes never crash it
  srand(1);
  for (int i = 0; i < 200000; i++) {
    uint8_t b[MSG_MAX]; Message d;
    int n = rand() % (MSG_MAX + 1);
    for (int k = 0; k < n; k++) b[k] = rand();
    if (n > 1) { b[0] = PROTOCOL_MAGIC; b[1] = PROTOCOL_VERSION; }
    messageDecode(b, n, d);
  }
}

// Keys `text` at a unit length, one character per 3 random signals, and
// returns what the receiver rebuilt
static void conversation(uint32_t unit, float speed, int lossPercent, uint32_t t0, int chars,
                         double &textKept, double &signalError) {
  srand(7);
  Link a, b;
  a.begin(3, 0xFFF0FFFA);  // every ID rolls over during the test
  b.begin(4, 0x12345678);
  got.clear();
  b.onChar = onChar;

  struct Ev { uint32_t at; int kind; char c; };  // 0 up, 1 down, 2 char
  std::vector<Ev> evs;
  std::vector<Press> presses;
  std::string sentText;
  uint32_t t = t0 + 50;
  for (int i = 0; i < chars; i++) {
    for (int s = 0; s < 3; s++) {
      uint32_t len = (rand() % 2 ? 3 : 1) * unit * (90 + rand() % 21) / 100;
      evs.push_back({t, 1, 0});
      evs.push_back({t + len, 0, 0});
      presses.push_back({t, t + len});
      t += len + (s < 2 ? unit : 0);
    }
    char c = 'A' + i % 26;
    evs.push_back({t + 2 * unit, 2, c});
    sentText += c;
    t += 3 * unit;
  }

  struct Air { uint32_t at; uint8_t d[MSG_MAX]; int n; };
  std::vector<Air> air;
  size_t e = 0;
  const uint32_t delay = 500;
  uint32_t end = t + 4000;
  // Played-back key state, compared with the true one at the best fixed offset
  std::vector<bool> truth, played;
  for (uint32_t now = t0; (int32_t)(end - now) > 0; now++) {
    while (e < evs.size() && (int32_t)(now - evs[e].at) >= 0) {
      if (evs[e].kind == 2) a.character(evs[e].c, now); else a.key(evs[e].kind, evs[e].at);
      e++;
    }
    uint8_t out[MSG_MAX];
    int n = a.build(now, speed, out);
    if (n && rand() % 100 >= lossPercent) {
      Air x; x.at = now + rand() % 15; x.n = n; memcpy(x.d, out, n); air.push_back(x);
    }
    for (Air &x : air) {
      if (x.at == now) { b.receive(x.d, x.n, now); }
    }
    while (!air.empty() && (int32_t)(now - air.front().at) > 200) air.erase(air.begin());
    bool down = false;
    for (Press &p : presses) if ((int32_t)(now - p.down) >= 0 && (int32_t)(p.up - now) > 0) down = true;
    truth.push_back(down);
    played.push_back(b.keyOn(3, now - delay));
  }
  // Lengths of the key-down signals as played, against the real ones in order
  std::vector<int> real, heard;
  auto runs = [](const std::vector<bool> &v, std::vector<int> &out) {
    int len = 0;
    for (bool x : v) { if (x) len++; else if (len) { out.push_back(len); len = 0; } }
  };
  runs(truth, real);
  runs(played, heard);
  // Edit distance between the two dot/dash strings, so one lost signal counts once
  std::string want, have;
  for (int ms : real) want += ms > 2 * (int)unit ? '-' : '.';
  for (int ms : heard) have += ms > 2 * (int)unit ? '-' : '.';
  std::vector<int> row(have.size() + 1);
  for (size_t j = 0; j <= have.size(); j++) row[j] = j;
  for (size_t i = 1; i <= want.size(); i++) {
    int diag = row[0];
    row[0] = i;
    for (size_t j = 1; j <= have.size(); j++) {
      int up = row[j];
      row[j] = std::min({up + 1, row[j - 1] + 1, diag + (want[i - 1] != have[j - 1])});
      diag = up;
    }
  }
  signalError = (double)row[have.size()] / want.size();
  size_t ok = 0;
  for (char c : got[3]) if (c != CHAR_LOST) ok++;
  textKept = (double)ok / sentText.size();
  if (lossPercent <= 25) {
    CHECK(got[3] == sentText);
    CHECK(signalError < 0.02);
  }
}

static void testSessions() {
  Link a, b;
  uint8_t out[MSG_MAX];
  a.begin(3, 1000); b.begin(4, 5);
  b.onChar = onChar; got.clear();
  uint32_t t = 1000;
  for (char c : std::string("HI")) { a.character(c, t); int n = a.build(t, 1, out); b.receive(out, n, t); t += 200; }
  CHECK(got[3] == "HI");

  // Same message twice
  int n = a.build(t, 1, out);
  CHECK(b.receive(out, n, t));
  CHECK(!b.receive(out, n, t + 5));

  // Two minutes quiet: no repeats of old text
  t += 120000;
  a.character('X', t); n = a.build(t, 1, out); b.receive(out, n, t);
  CHECK(got[3] == "HI\nX");

  // Reboot with other IDs
  t += 1000; got.clear();
  a = Link(); a.begin(3, 0x5A5A7777);
  a.character('Y', t); n = a.build(t, 1, out); b.receive(out, n, t);
  CHECK(got[3] == "\nY");

  // Receiver joins late: gets the recent text once
  got.clear();
  Link c; c.begin(9, 1); c.onChar = onChar;
  t += 100; a.character('Z', t); n = a.build(t, 1, out); c.receive(out, n, t);
  CHECK(got[3] == "YZ");

  // Lost characters are marked
  got.clear();
  for (int i = 0; i < 40; i++) { t += 100; a.character('0' + i % 10, t); n = a.build(t, 1, out); }
  c.receive(out, n, t);
  CHECK(got[3][0] == CHAR_LOST && got[3].size() == 1 + (size_t)MAX_CHARS);

  // Own ID from someone else
  Link d; d.begin(3, 77);
  CHECK(!d.conflict(t));
  CHECK(!d.receive(out, n, t));
  CHECK(d.conflict(t + 100) && !d.conflict(t + 20000));

  // Stops sending when idle
  CHECK(a.active(t + 2900) && !a.active(t + 3100));
  t += 3500; CHECK(a.build(t, 1, out) == 0);

  // A key whose release is never heard goes off after the longest duration
  Link e, f; e.begin(5, 1); f.begin(6, 1);
  e.key(true, t); n = e.build(t + 1, 1, out); f.receive(out, n, t + 1);
  CHECK(f.keyOn(5, t + 100));
  CHECK(f.keyOn(5, t + 1900) && !f.keyOn(5, t + 2100));
  CHECK(f.keyNow(5, t + 100) && f.keyNow(5, t + 1900) && !f.keyNow(5, t + 2100));
  // Key changes are sent at once, between the regular messages
  CHECK(e.build(t + 20, 1, out) == 0);
  e.key(false, t + 30); n = e.build(t + 30, 1, out);
  CHECK(n > 0 && f.receive(out, n, t + 40) && !f.keyNow(5, t + 41));
  // A lost change is put right by the next regular message
  e.key(true, t + 50); CHECK(e.build(t + 50, 1, out) > 0);
  CHECK(e.build(t + 120, 1, out) == 0);
  n = e.build(t + 150, 1, out); CHECK(n > 0 && f.receive(out, n, t + 155) && f.keyNow(5, t + 155));

  // Every user at once
  for (int u = 1; u <= MAX_USER; u++) {
    if (u == 6) continue;  // the receiver
    Link x; x.begin(u, u); x.key(true, t); n = x.build(t, 1, out); f.receive(out, n, t + u);
  }
  CHECK(f.keyOn(26, t + 100));
}

// Two people keying together don't mix
static void testTwoSenders() {
  Link a, b, c;
  uint8_t out[MSG_MAX];
  a.begin(1, 10); b.begin(2, 20); c.begin(3, 30);
  c.onChar = onChar; got.clear();
  uint32_t t = 0;
  for (int i = 0; i < 20; i++, t += 100) {
    a.character('A' + i, t); b.character('a' + i, t);
    int n = a.build(t, 1, out); c.receive(out, n, t);
    n = b.build(t, 1, out); c.receive(out, n, t);
  }
  CHECK(got[1] == "ABCDEFGHIJKLMNOPQRST" && got[2] == "abcdefghijklmnopqrst");
}

// Playback of others' keying, with lost and late messages
static void testPlayback(uint32_t unit, float speed, int lossPercent) {
  srand(3);
  Link a, b;
  a.begin(3, 0xFFF0FFFA);
  b.begin(4, 1);
  struct Ev { uint32_t at; bool on; };
  std::vector<Ev> evs;
  uint32_t t0 = 0xFFFFFFFF - 5000, t = t0 + 50;
  std::string want, have;
  for (int i = 0; i < 300; i++) {
    for (int s = 0; s < 3; s++) {
      bool dash = rand() % 2;
      evs.push_back({t, true});
      t += (dash ? 3 : 1) * unit * (85 + rand() % 31) / 100;
      evs.push_back({t, false});
      t += unit * (85 + rand() % 31) / 100;
      want += dash ? '-' : '.';
    }
    t += 2 * unit;
    if (i % 50 == 49) t += 2500;
  }
  struct Air { uint32_t at; uint8_t d[MSG_MAX]; int n; };
  std::vector<Air> air;
  size_t e = 0;
  bool was = false;
  uint32_t changed = t0, shortest = 1000, most = 0;
  for (uint32_t now = t0; (int32_t)(t + 3000 - now) > 0; now++) {
    while (e < evs.size() && (int32_t)(now - evs[e].at) >= 0) { a.key(evs[e].on, evs[e].at); e++; }
    uint8_t out[MSG_MAX];
    int n = a.build(now, speed, out);
    if (n && rand() % 100 >= lossPercent) {
      Air x; x.at = now + 3 + rand() % 12; x.n = n; memcpy(x.d, out, n); air.push_back(x);
    }
    for (size_t i = 0; i < air.size();) {
      if (air[i].at != now) { i++; continue; }
      b.receive(air[i].d, air[i].n, now);
      air.erase(air.begin() + i);
    }
    bool on = b.play(3, now);
    most = std::max(most, b.playDelay(3, now));
    if (on == was) continue;
    uint32_t ms = now - changed;
    if (changed != t0) shortest = std::min(shortest, ms);
    if (was) have += ms > unit * 16 / 10 ? '-' : '.';
    was = on;
    changed = now;
  }
  CHECK(!was && b.playDelay(3, t + 3000) == 0);
  CHECK(shortest + 1 >= std::max(unit * PLAY_MIN_DOT / 100, PLAY_MIN_MS));
  CHECK(most <= PLAY_DELAY_MAX_MS);
  int wrong = 0;
  for (size_t i = 0; i < want.size() && i < have.size(); i++) wrong += want[i] != have[i];
  if (lossPercent <= 25) {
    CHECK(have.size() == want.size());
    CHECK(wrong * 100 <= lossPercent * (int)want.size() / 2);
  }
}

int main() {
  for (int loss : {0, 10, 25, 60}) {
    testPlayback(240, 2, loss);
    testPlayback(120, 1, loss);
    testPlayback(60, 0.5, loss);
  }
  testDurations();
  testEncoding();
  testSessions();
  testTwoSenders();
  printf("%-12s %5s %10s %12s\n", "speed", "loss", "text kept", "signals off");
  struct { const char *name; uint32_t unit; float f; } speeds[] = {
    {"extra slow", 480, 4}, {"slow", 240, 2}, {"normal", 120, 1}, {"fast", 60, 0.5}, {"extra fast", 30, 0.25}};
  for (auto &s : speeds) {
    for (int loss : {0, 10, 25, 60}) {
      double text, rhythm;
      // Starts near the clock's rollover
      conversation(s.unit, s.f, loss, 0xFFFFFFFF - 5000, 200, text, rhythm);
      printf("%-12s %4d%% %9.0f%% %11.1f%%\n", s.name, loss, text * 100, rhythm * 100);
    }
  }
  printf(failures ? "%d FAILED\n" : "all passed\n", failures);
  return failures != 0;
}
