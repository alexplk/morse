#include "ui/timeline.h"
#include "config/constants.h"
#include "drivers/display.h"
#include "config/settings.h"
#include "ui/terminal.h"

static const uint32_t COLUMN_MS = TIMELINE_MS / DISPLAY_W;
static const int LANE_MAX_H = 3;
static_assert(COLUMN_MS > 0, "TIMELINE_MS is at least 1 ms per pixel");

struct Lane {
  int user;
  const Edge *edges;  // oldest first
  int count;
  uint32_t longest;   // a tone whose end was lost is switched off after this
};

static const Link *others = nullptr;
static Edge own[TIMELINE];
static int ownCount = 0;

static uint32_t drawnColumn;  // the one in progress when last drawn
static bool drawnBlank = false;

void timelineBegin(const Link &link) { others = &link; }

void timelineKey(bool on, uint32_t at) {
  bool was = ownCount > 0 && own[ownCount - 1].on;
  if (on == was) return;
  if (ownCount == TIMELINE) {
    memmove(own, own + 1, sizeof(Edge) * (TIMELINE - 1));
    ownCount--;
  }
  own[ownCount++] = {0, on, at};
}

// Draws a lane's tones, if h > 0. Returns whether any is on screen.
//
// Times are rounded to columns that stay put on the clock, so a tone keeps its
// shape as it scrolls. The last column shown is the latest one that's over.
static bool drawLane(const Lane &lane, uint32_t now, int y, int h) {
  const int32_t nowColumn = now / COLUMN_MS;
  const uint16_t color = userColor(lane.user);
  bool any = false;
  int lastX = 0, lastW = 0;
  for (int i = 0; i < lane.count; i++) {
    const Edge &e = lane.edges[i];
    if (!e.on) continue;
    uint32_t end = i + 1 < lane.count ? lane.edges[i + 1].start : now;
    if ((int32_t)(end - e.start) > 0 && end - e.start > lane.longest) end = e.start + lane.longest;
    if ((int32_t)(now - end) >= 0 && now - end > TIMELINE_MS) continue;

    int x = DISPLAY_W - nowColumn + (int32_t)(e.start / COLUMN_MS);
    int w = max(1, (int)(end / COLUMN_MS) - (int)(e.start / COLUMN_MS));
    if (x + w <= 0 || x >= DISPLAY_W) continue;
    // Keep tones apart if there's a column to spare
    if (lastW > 0 && x <= lastX + lastW) {
      if (x < lastX + lastW) {
        w -= lastX + lastW - x;
        x = lastX + lastW;
        if (w <= 0) continue;  // too short to tell apart
      }
      if (lastW > 1 && h > 0) {
        canvas.fillRect(lastX + lastW - 1, y, 1, h, 0);
      } else if (w > 1) {
        x++;
        w--;
      }
    }
    any = true;
    lastX = x;
    lastW = w;
    if (h > 0) canvas.fillRect(x, y, w, h, color);
  }
  return any;
}

// The lanes with something on screen, top to bottom
static int findLanes(uint32_t now, Lane *lanes, int most) {
  Lane mine = {settings.userId, own, ownCount, UINT32_MAX};
  bool keyed = drawLane(mine, now, 0, 0);
  if (keyed) most--;
  int n = 0;
  if (others && settings.radio) {
    for (int user = 1; user <= MAX_USER; user++) {
      for (int i = 0; i < MAX_PEERS && n < most; i++) {
        const Peer &p = others->peers()[i];
        if (p.user != user) continue;
        Lane lane = {user, p.edges, p.edgeCount, DURATION_MAX_MS};
        if (drawLane(lane, now, 0, 0)) lanes[n++] = lane;
      }
    }
  }
  if (keyed) lanes[n++] = mine;
  return n;
}

bool timelineDue() {
  uint32_t now = millis();
  if (now / COLUMN_MS == drawnColumn) return false;
  if (!drawnBlank) return true;
  Lane lanes[MAX_USER + 1];
  return findLanes(now, lanes, MAX_USER + 1) > 0;
}

void timelineDraw(int y, int h) {
  uint32_t now = millis();
  Lane lanes[MAX_USER + 1];
  int n = findLanes(now, lanes, min(h, MAX_USER + 1));
  drawnColumn = now / COLUMN_MS;
  drawnBlank = n == 0;
  if (n == 0) return;

  // A blank row between lanes while they fit
  int gap = 2 * n - 1 <= h ? 1 : 0;
  int laneH = min(LANE_MAX_H, (h + gap) / n - gap);
  y += (h - (n * (laneH + gap) - gap)) / 2;
  for (int i = 0; i < n; i++, y += laneH + gap) drawLane(lanes[i], now, y, laneH);
}
