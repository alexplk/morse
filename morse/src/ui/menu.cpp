#include "ui/menu.h"
#include "config/constants.h"
#include "drivers/display.h"
#include "config/settings.h"
#include "ui/terminal.h"

struct Option {
  const char *name;
  const char *preview;  // shown after the item name in the main menu
  float value;
};

static const Option LEVELS[] = {
  {"Low", "low", 0.15}, {"Medium", "medium", 0.5}, {"High", "high", 1},
};
static const Option VOLUMES[] = {
  {"Low", "low", 0.075}, {"Medium", "medium", 0.15}, {"High", "high", 0.5},
};
static const Option WHOS[] = {
  {"Off", "off", WHO_OFF}, {"Others", "others", WHO_OTHERS}, {"Me", "me", WHO_ME}, {"Both", "both", WHO_BOTH},
};
static const Option ON_OFF[] = {{"Off", "off", 0}, {"On", "on", 1}};
static const Option USERS[] = {
  {"A", "A", 1}, {"B", "B", 2}, {"C", "C", 3}, {"D", "D", 4}, {"E", "E", 5},
  {"F", "F", 6}, {"G", "G", 7}, {"H", "H", 8}, {"I", "I", 9}, {"J", "J", 10},
  {"K", "K", 11}, {"L", "L", 12}, {"M", "M", 13}, {"N", "N", 14}, {"O", "O", 15},
  {"P", "P", 16}, {"Q", "Q", 17}, {"R", "R", 18}, {"S", "S", 19}, {"T", "T", 20},
  {"U", "U", 21}, {"V", "V", 22}, {"W", "W", 23}, {"X", "X", 24}, {"Y", "Y", 25},
  {"Z", "Z", 26},
};
static_assert(sizeof(USERS) / sizeof(USERS[0]) == USER_COUNT, "one menu entry per user colour");
static const Option SPEEDS[] = {
  {"Extra slow", "extra slow", 4}, {"Slow", "slow", 2}, {"Normal", "normal", 1},
  {"Fast", "fast", 0.5}, {"Extra fast", "extra fast", 0.25},
};
static const Option EXTRAS[] = {
  {"Off", "off", EXTRAS_OFF}, {"Mnemonics", "mnemonics", EXTRAS_MNEMONICS}, {"Stats", "stats", EXTRAS_STATS},
  {"Timeline", "timeline", EXTRAS_TIMELINE},
};

enum MainItem {
  MAIN_BACK, MAIN_READ, MAIN_CHART, MAIN_SPEED, MAIN_BEEPS, MAIN_VOLUME, MAIN_LED, MAIN_LED_LEVEL, MAIN_EXTRAS,
  MAIN_RADIO, MAIN_USER, MAIN_CLEAR,
};

// The main menu, without items for parts this device doesn't have
static const MainItem MAIN_ITEMS[] = {
  MAIN_BACK, MAIN_READ, MAIN_CHART, MAIN_SPEED,
#if HAS_BUZZER
  MAIN_BEEPS, MAIN_VOLUME,
#endif
#if HAS_KEY_LED || HAS_ONBOARD_LED
  MAIN_LED, MAIN_LED_LEVEL,
#endif
  MAIN_EXTRAS, MAIN_RADIO, MAIN_USER, MAIN_CLEAR,
};
static const int MAIN_COUNT = sizeof(MAIN_ITEMS) / sizeof(MAIN_ITEMS[0]);

static int mainIndex(MainItem item) {
  for (int i = 0; i < MAIN_COUNT; i++) {
    if (MAIN_ITEMS[i] == item) return i;
  }
  return 0;
}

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
  {MAIN_BEEPS, "Beeps", WHOS, 4, [] { return (float)settings.beeps; },
   [](float v) { settingsSetBeeps((Who)lroundf(v)); }},
  {MAIN_VOLUME, "Volume", VOLUMES, 3, [] { return settings.volume; }, settingsSetVolume},
  {MAIN_LED, "LED", WHOS, 4, [] { return (float)settings.led; },
   [](float v) { settingsSetLed((Who)lroundf(v)); }},
  {MAIN_LED_LEVEL, "LED level", LEVELS, 3, [] { return settings.ledLevel; }, settingsSetLedLevel},
  {MAIN_EXTRAS, "Extras", EXTRAS, 4, [] { return (float)settings.extras; },
   [](float v) { settingsSetExtras((Extras)lroundf(v)); }},
  {MAIN_RADIO, "Radio", ON_OFF, 2, [] { return settings.radio ? 1.0f : 0.0f; },
   [](float v) { settingsSetRadio(v > 0.5f); }},
  {MAIN_USER, "ID", USERS, USER_COUNT, [] { return (float)settings.userId; },
   [](float v) { settingsSetUserId(lroundf(v)); }},
};

static const int LINE_H = 8 * MENU_TEXT_SIZE + 2;
static const int VISIBLE = DISPLAY_H / LINE_H;

enum Page { MAIN, OPTIONS };
static Page page;
static const OptionPage *opts;  // when page == OPTIONS
static int cursor;
static bool idConflict;
static int top;  // first visible item, for menus longer than the screen

static const OptionPage *optionPageFor(MainItem item) {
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
  MainItem item = MAIN_ITEMS[i];
  if (const OptionPage *p = optionPageFor(item)) {
    snprintf(buf, n, "%s: %s%s", p->title, currentPreview(*p),
             item == MAIN_USER && idConflict ? " (in use!)" : "");
    return;
  }
  switch (item) {
    case MAIN_BACK: strlcpy(buf, "Back", n); break;
    case MAIN_READ: strlcpy(buf, "Read", n); break;
    case MAIN_CHART: strlcpy(buf, settings.chart ? "Hide chart" : "Show chart", n); break;
    case MAIN_CLEAR: strlcpy(buf, "Clear", n); break;
    default: buf[0] = 0;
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
    // IDs show in their users' colours
    uint16_t fg = white;
    if (page == OPTIONS && opts->item == MAIN_USER && i > 0) fg = userColor(i);
    else if (page == MAIN && MAIN_ITEMS[i] == MAIN_USER) fg = userColor(settings.userId);
    if (i == cursor) {
      canvas.fillRect(0, y, DISPLAY_W, LINE_H, fg);
      fg = 0;
    }
    char label[32];
    itemLabel(i, label, sizeof(label));
    canvas.setTextColor(fg);
    canvas.setCursor(4, y + 1 + (LINE_H - 8 * MENU_TEXT_SIZE) / 2);
    canvas.print(label);
    // Dot marks the option that matches the current setting
    if (page == OPTIONS && i > 0 && isSet(*opts, opts->options[i - 1])) {
      canvas.fillCircle(DISPLAY_W - 8, y + LINE_H / 2, 2, fg);
    }
  }
  displayPush();
}

// What the selection does to the menu. Choosing an option in a
// submenu closes the whole menu; Back in a submenu returns to the main menu.
static MenuResult select() {
  if (page == OPTIONS) {
    if (cursor == 0) {
      showPage(MAIN, mainIndex(opts->item));
      return MENU_OPEN;
    }
    opts->set(opts->options[cursor - 1].value);
    return MENU_CLOSED;
  }

  MainItem item = MAIN_ITEMS[cursor];
  switch (item) {
    case MAIN_BACK: return MENU_CLOSED;
    case MAIN_READ: return MENU_READ;
    case MAIN_CHART: settingsSetChart(!settings.chart); return MENU_CLOSED;
    case MAIN_CLEAR: termBegin(); return MENU_CLOSED;
    default: showPage(OPTIONS, 0, optionPageFor(item)); return MENU_OPEN;
  }
}

void menuOpen(bool conflict) {
  idConflict = conflict;
  showPage(MAIN, 0);
  draw();
}

MenuResult menuInput(Action a) {
  int n = itemCount();
  if (a == ACT_NEXT) cursor = (cursor + 1) % n;
  else if (a == ACT_PREV) cursor = (cursor + n - 1) % n;
  else if (a == ACT_BACK) {
    if (page == MAIN) return MENU_CLOSED;
    showPage(MAIN, mainIndex(opts->item));
  } else if (a == ACT_SELECT) {
    MenuResult result = select();
    if (result != MENU_OPEN) return result;
  } else {
    return MENU_OPEN;
  }
  draw();
  return MENU_OPEN;
}
