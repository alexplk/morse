#include "link/protocol.h"
#include <math.h>
#include <string.h>

static double levelStep() {
  return log((double)DURATION_MAX_MS / DURATION_MIN_MS) / (DURATION_LEVELS - 1);
}

uint8_t durationEncode(uint32_t ms) {
  if (ms <= DURATION_MIN_MS) return 0;
  long q = lround(log((double)ms / DURATION_MIN_MS) / levelStep());
  return q > DURATION_LEVELS - 1 ? DURATION_LEVELS - 1 : q;
}

uint32_t durationDecode(uint8_t q) { return lround(DURATION_MIN_MS * exp(q * levelStep())); }

uint8_t speedIndex(float factor) {
  int best = 0;
  for (int i = 1; i < SPEED_COUNT; i++) {
    if (fabsf(SPEED_FACTORS[i] - factor) < fabsf(SPEED_FACTORS[best] - factor)) best = i;
  }
  return best;
}

int charsThatFit(int signalCount) { return MAX_CHARS - (signalCount + 1) / 2; }

int messageEncode(const Message &m, uint8_t *out) {
  int n = 0;
  out[n++] = PROTOCOL_MAGIC;
  out[n++] = PROTOCOL_VERSION;
  out[n++] = m.sender >> 8;
  out[n++] = m.sender;
  out[n++] = m.id >> 8;
  out[n++] = m.id;
  out[n++] = m.on << 7 | (m.speed & 7) << 4 | (m.signalCount & 15);
  out[n++] = m.signalId;
  for (int i = 0; i < m.signalCount; i += 2) {
    uint8_t low = i + 1 < m.signalCount ? m.durations[i + 1] : 0;
    out[n++] = m.durations[i] << 4 | low;
  }
  out[n++] = m.charId;
  for (int i = 0; i < m.charCount && n < MSG_MAX; i++) out[n++] = m.chars[i];
  return n;
}

bool messageDecode(const uint8_t *in, int len, Message &m) {
  if (len < MSG_FIXED || len > MSG_MAX) return false;
  if (in[0] != PROTOCOL_MAGIC || in[1] != PROTOCOL_VERSION) return false;
  memset(&m, 0, sizeof(m));
  m.sender = in[2] << 8 | in[3];
  m.id = in[4] << 8 | in[5];
  m.on = in[6] >> 7;
  m.speed = in[6] >> 4 & 7;
  m.signalCount = in[6] & 15;
  m.signalId = in[7];
  if (m.speed >= SPEED_COUNT) return false;

  int n = 8, durationBytes = (m.signalCount + 1) / 2;
  if (len < MSG_FIXED + durationBytes) return false;
  for (int i = 0; i < m.signalCount; i++) {
    uint8_t b = in[n + i / 2];
    m.durations[i] = i % 2 ? b & 15 : b >> 4;
  }
  n += durationBytes;
  m.charId = in[n++];
  while (n < len) {
    char c = in[n++];
    // Anything else would draw as a stray glyph
    if (c != CHAR_LINE_BREAK && c != CHAR_BAD && (c < ' ' || c > '~')) return false;
    m.chars[m.charCount++] = c;
  }
  return true;
}
