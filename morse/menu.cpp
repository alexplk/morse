#include "menu.h"
#include "constants.h"
#include "display.h"
#include "settings.h"
#include "terminal.h"

struct Option {
  const char *name;
  const char *preview;  // shown after the item name in the main menu
  float value;
};

static const Option LEVELS[] = {
  {"Off", "off", 0}, {"Low", "low", 0.15}, {"Medium", "medium", 0.5}, {"High", "high", 1},
};
// Beeps: High is the old Medium, Medium the old Low, Low half of that
static const Option VOLUMES[] = {
  {"Off", "off", 0}, {"Low", "low", 0.075}, {"Medium", "medium", 0.15}, {"High", "high", 0.5},
};
static const Option SPEEDS[] = {
  {"Extra slow", "extra slow", 4}, {"Slow", "slow", 2}, {"Normal", "normal", 1},
  {"Fast", "fast", 0.5}, {"Extra fast", "extra fast", 0.25},
};
static const Option EXTRAS[] = {
  {"Off", "off", EXTRAS_OFF}, {"Mnemonics", "mnemonics", EXTRAS_MNEMONICS}, {"Stats", "stats", EXTRAS_STATS},
};

enum MainItem { MAIN_BACK, MAIN_CHART, MAIN_SPEED, MAIN_BEEPS, MAIN_LED, MAIN_EXTRAS, MAIN_CLEAR, MAIN_COUNT };

// A submenu that picks one value for a setting
struct OptionPage {
  MainItem item;
  const char *title;
  const Option *options;
  int count;
  float (*get)();
  void (*set)(float);
};

static const OptionPage OPTION_PAGES[] = {
  {MAIN_SPEED, "Speed", SPEEDS, 5, [] { return settings.speed; }, settingsSetSpeed},
  {MAIN_BEEPS, "Beeps", VOLUMES, 4, [] { return settings.volume; }, settingsSetVolume},
  {MAIN_LED, "LED", LEVELS, 4, [] { return settings.keyLed; }, settingsSetKeyLed},
  {MAIN_EXTRAS, "Extras", EXTRAS, 3, [] { return (float)settings.extras; },
   [](float v) { settingsSetExtras((Extras)lroundf(v)); }},
};

static const int LINE_H = 8 * MENU_TEXT_SIZE + 2;
static const int VISIBLE = 80 / LINE_H;

enum Page { MAIN, OPTIONS };
static Page page;
static const OptionPage *opts;  // when page == OPTIONS
static int cursor;
static int top;  // first visible item, for menus longer than the screen

static const OptionPage *optionPageFor(int item) {
  for (const OptionPage &p : OPTION_PAGES) {
    if (p.item == item) return &p;
  }
  return nullptr;
}

static bool isSet(const OptionPage &p, const Option &o) { return fabsf(o.value - p.get()) < 0.001f; }

static const char *currentPreview(const OptionPage &p) {
  for (int i = 0; i < p.count; i++) {
    if (isSet(p, p.options[i])) return p.options[i].preview;
  }
  return "custom";
}

static void showPage(Page p, int c, const OptionPage *o = nullptr) {
  page = p;
  opts = o;
  cursor = c;
  top = 0;
}

static int itemCount() { return page == MAIN ? MAIN_COUNT : 1 + opts->count; }

static void itemLabel(int i, char *buf, size_t n) {
  if (page == OPTIONS) {
    strlcpy(buf, i == 0 ? "Back" : opts->options[i - 1].name, n);
    return;
  }
  if (const OptionPage *p = optionPageFor(i)) {
    snprintf(buf, n, "%s: %s", p->title, currentPreview(*p));
    return;
  }
  switch (i) {
    case MAIN_BACK: strlcpy(buf, "Back", n); break;
    case MAIN_CHART: strlcpy(buf, settings.chart ? "Hide chart" : "Show chart", n); break;
    case MAIN_CLEAR: strlcpy(buf, "Clear", n); break;
  }
}

static void draw() {
  if (cursor < top) top = cursor;
  if (cursor >= top + VISIBLE) top = cursor - VISIBLE + 1;

  const uint16_t white = col(255, 255, 255);
  canvas.fillScreen(0);
  canvas.setTextSize(MENU_TEXT_SIZE);
  for (int i = top; i < itemCount() && i < top + VISIBLE; i++) {
    int y = (i - top) * LINE_H;
    uint16_t fg = white;
    if (i == cursor) {
      canvas.fillRect(0, y, 160, LINE_H, white);
      fg = 0;
    }
    char label[32];
    itemLabel(i, label, sizeof(label));
    canvas.setTextColor(fg);
    canvas.setCursor(4, y + 1 + (LINE_H - 8 * MENU_TEXT_SIZE) / 2);
    canvas.print(label);
    // Dot marks the option that matches the current setting
    if (page == OPTIONS && i > 0 && isSet(*opts, opts->options[i - 1])) {
      canvas.fillCircle(160 - 8, y + LINE_H / 2, 2, fg);
    }
  }
  displayPush();
}

// Returns false when the selection closes the menu. Choosing an option in a
// submenu closes the whole menu; Back in a submenu returns to the main menu.
static bool select() {
  if (page == OPTIONS) {
    if (cursor == 0) {
      showPage(MAIN, opts->item);
      return true;
    }
    opts->set(opts->options[cursor - 1].value);
    return false;
  }

  switch (cursor) {
    case MAIN_BACK: return false;
    case MAIN_CHART: settingsSetChart(!settings.chart); return false;
    case MAIN_CLEAR: termBegin(); return false;
    default: showPage(OPTIONS, 0, optionPageFor(cursor)); return true;
  }
}

void menuOpen() {
  showPage(MAIN, 0);
  draw();
}

bool menuInput(Signal s) {
  int n = itemCount();
  if (s == DOT) cursor = (cursor + 1) % n;
  else if (s == DASH) cursor = (cursor + n - 1) % n;
  else if (!select()) return false;
  draw();
  return true;
}
