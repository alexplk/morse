// Morse code trainer, for the devices in devices/ (build with ./build.sh).
// device.h picks the parts a device has and their pins, and its control
// scheme. The code is in src/:
//   drivers/  one per kind of part: screen, matrix, keys, buzzer, LEDs, radio,
//             flash; parts a device doesn't have are skipped, but the matrix
//             always has a copy on screen as the console cursor
//   input/    gestures from the keys, and what they do on each screen
//   code/     Morse code, and how signals are drawn on the matrix
//   link/     the radio protocol, with no Arduino code so tests/ can run it
//   ui/       the screens
//   config/   constants.h and the saved settings
//
// The primary key keys Morse (input/controls.h has the rest of the controls).
// Key down starts a beep (Volume setting times the key's volume in device.h)
// and the signal LEDs. The Beeps and LED settings pick whose keying does that:
// this device's, other users', or both. Each signal is drawn live on the matrix as it's
// held (see sequence.h): green dot filling up, turning into a red two-LED dash
// past the threshold. As a letter's first signal, holding past the command
// threshold makes it a command: a third LED fills and all three turn yellow.
//
// Text mode: after a release, silence moves through the gaps in constants.h:
//   letter gap  letter decoded and printed on screen, matrix cleared
//   word gap    space before the next character, R1C1 blinks white
//               (BLINK_WORD_GAP)
//   line break  next character starts a new line, R5C1 blinks white
//               (BLINK_LINE_BREAK)
// The screen footer (Extras setting) shows a mnemonic for the letter
// being keyed, updated live and kept until the next letter, the last press
// duration as units x unit length, then total ms, or everyone's signals as they
// scroll by (see timeline.h). With the Chart setting on, the console is one line
// and a Morse chart fills the rest, greying letters that don't match the signals
// keyed so far. A command opens the menu.
//
// Menu mode (see menu.h). With one key, menu input is Morse: every signal acts
// on release, so each one is drawn on row 1 and there are no gaps.
//
// Read mode, from the menu: past messages, scrolled READ_SCROLL_ROWS at a time.
// Holding the primary key keeps scrolling down. There's no beep.
//
// All unit-based times are scaled by the speed setting (see settings.h).
// Keying and text go out by radio as they happen, and other users' show up in
// the console (docs/protocol.md). Menu signals aren't sent. The Radio setting
// turns all that off, for practice.
//
// At boot the matrix blinks BOOT_GREETING in Morse on R1C1.
// Key modules are optional; the onboard button is the primary key as well.

#include "device.h"
#include "config/constants.h"
#include "config/settings.h"
#include "drivers/display.h"
#include "drivers/matrix.h"
#include "input/gesture.h"
#include "input/controls.h"
#include "drivers/sound.h"
#include "drivers/led.h"
#include "link/protocol.h"
#include "link/link.h"
#include "drivers/radio.h"
#include "code/sequence.h"
#include "code/morse_code.h"
#include "drivers/storage.h"
#include "ui/terminal.h"
#include "ui/timeline.h"
#include "code/mnemonics.h"
#include "ui/menu.h"

enum Mode { TEXT, MENU, READ };
static Mode mode = TEXT;

// The primary key's press, while it belongs to the screen it started on
static bool pressing;
static uint32_t nextTickMs;  // held time at which onKeyHeld() next runs
static bool keyedOn;         // this device's key, as shown by beep and LEDs
static float keyedVolume;    // its beep loudness, 0 = silent
static bool keySent;         // the signal being keyed goes out by radio
static uint32_t keyDownAt;
static bool commandAllowed;  // the signal being keyed may become a command

// Letter in progress
static bool inLetter = false;
static char pattern[16];
static int patternLen;

// Silence since the last release, and which gaps it has already produced
static uint32_t releasedAt;
static bool spaced = true, lineBroken = true;

static_assert(SPEED_UNIT_MS == UNIT_MS, "speeds sent are multiples of the same unit");

static Link radioLink;
static int radioUser;  // 0 while the radio is off
static bool othersKey[MAX_PEERS];

// Adds to this device's own text, on screen and over the radio
static void putOwn(char c) {
  termPut(settings.userId, c);
  if (settings.radio) radioLink.character(c, millis());
}

// Mnemonic for the letter so far plus the signal being held
static void showMnemonic(Signal held) {
  if (settings.extras != EXTRAS_MNEMONICS || held == COMMAND) return;
  char p[sizeof(pattern) + 1];
  memcpy(p, pattern, patternLen);
  p[patternLen] = held == DASH ? '-' : '.';
  p[patternLen + 1] = 0;
  const char *phrase = mnemonicFor(p);
  termFooter(phrase ? phrase : "", true);
}

// Every screen shown gets a new number. A key's press acts only on the screen
// it started on.
static uint8_t screen;
static uint8_t pressScreen[KEY_COUNT];

// The rest of the primary key's press does nothing
static void dropPress() {
  pressing = keyedOn = false;
}

static void newScreen(Mode m) {
  dropPress();
  mode = m;
  screen++;
}

static void openMenu() {
  newScreen(MENU);
  termFooter("");
  inLetter = false;
  termKeyCancel(settings.userId);
  termChartPrefix("");
  seqStart();
  spaced = lineBroken = true;  // drop gaps still pending from text mode
  Serial.println("menu");
  menuOpen(radioLink.conflict(millis()));
}

static void showText() {
  newScreen(TEXT);
  seqStart();  // clear the matrix
  termRedraw();
  Serial.println("text");
}

static void showRead() {
  newScreen(READ);
  seqStart();
  termReadOpen();
  Serial.println("read");
}

// Beep loudness for the primary key, 0 = silent
static float beepVolume() {
#if HAS_BUZZER
  return (settings.beeps & WHO_ME ? settings.volume : 0) * keyVolume(KEY_PRIMARY);
#else
  return 0;
#endif
}

// --- Main screen: the primary key keys Morse ---

static void textKeyDown() {
  keySent = settings.radio;
  if (keySent) radioLink.key(true, keyDownAt);
  timelineKey(true, keyDownAt);
  termKey(settings.userId, true);
  if (settings.extras == EXTRAS_STATS) termFooter("");
  commandAllowed = !inLetter;
  if (commandAllowed) {
    inLetter = true;
    patternLen = 0;
    seqStart();
  }
  showMnemonic(DOT);
  seqDrawHeld(0, commandAllowed);
}

// The key's signal ends at `at`, sent and shown as it was
static void textKeyEnd(uint32_t at) {
  if (keySent) radioLink.key(false, at);
  timelineKey(false, at);
}

static void textKeyUp(uint32_t heldMs) {
  textKeyEnd(keyDownAt + heldMs);
  Signal s = classify(heldMs, commandAllowed);
  seqCommit(s);
  termKey(settings.userId, false);
  if (s == COMMAND) {
    openMenu();
    return;
  }

  releasedAt = millis();
  spaced = lineBroken = false;
  if (patternLen < (int)sizeof(pattern) - 1) {
    pattern[patternLen++] = s == DASH ? '-' : '.';
    pattern[patternLen] = 0;
  }
  termChartPrefix(pattern);

  if (settings.extras == EXTRAS_MNEMONICS) {
    const char *phrase = mnemonicFor(pattern);
    termFooter(phrase ? phrase : "", true);
  } else if (settings.extras == EXTRAS_STATS) {
    char text[32];
    snprintf(text, sizeof(text), "%.1f x %lu ms   %lu ms", (float)heldMs / timing.unit, timing.unit, heldMs);
    termFooter(text);
  }
}

static void textGesture(const Gesture &g) {
  if (controlsText(g) == ACT_MENU) openMenu();
}

// --- Menu ---

static void menuGesture(const Gesture &g) {
  MenuResult result = menuInput(controlsMenu(g));
  if (result == MENU_CLOSED) showText();
  if (result == MENU_READ) showRead();
}

// --- Reading ---

static bool readExit;          // the hold started at the end, so it exits
static uint32_t nextScrollMs;  // held time at which it next acts

static void readKeyDown() {
  readExit = CONTROLS_READ_HOLD_EXITS && termReadAtEnd();
  nextScrollMs = controlsReadRepeatMs();
}

static void readHeld(uint32_t heldMs) {
  for (; mode == READ && pressing && heldMs >= nextScrollMs; nextScrollMs += timing.dash) {
    if (readExit) showText();
    else termReadScroll(READ_SCROLL_ROWS);
  }
}

static void readGesture(const Gesture &g) {
  switch (controlsRead(g)) {
    case ACT_NEXT: termReadScroll(READ_SCROLL_ROWS); break;
    case ACT_PREV: termReadScroll(-READ_SCROLL_ROWS); break;
    case ACT_BACK: showText(); break;
    default: break;
  }
}

// --- The primary key, on every screen ---

static void onKeyDown() {
  pressing = keyedOn = true;
  keyedVolume = mode == READ ? 0 : beepVolume();
  keyDownAt = millis() - keyHeldMs(KEY_PRIMARY);
  nextTickMs = KEY_TICK_MS;
  Serial.println("key down");
  if (mode == TEXT) {
    textKeyDown();
  } else if (mode == MENU && CONTROLS_MENU_SIGNALS) {
    // Menu signals act on release, so each one starts fresh on row 1
    commandAllowed = true;
    seqStart();
    seqDrawHeld(0, true);
  } else if (mode == READ) {
    readKeyDown();
  }
}

// Runs every KEY_TICK_MS while the key is down. UI updates go here.
static void onKeyHeld(uint32_t heldMs) {
  if (mode == TEXT) {
    seqDrawHeld(heldMs, commandAllowed);
    showMnemonic(classify(heldMs, commandAllowed));
  } else if (mode == MENU && CONTROLS_MENU_SIGNALS) {
    seqDrawHeld(heldMs, true);
  } else if (mode == READ) {
    readHeld(heldMs);
  }
}

static void onKeyUp(uint32_t heldMs) {
  pressing = keyedOn = false;
  Serial.printf("press %lu ms\n", heldMs);
  if (mode == TEXT) textKeyUp(heldMs);
  else if (mode == MENU && CONTROLS_MENU_SIGNALS) seqCommit(classify(heldMs, true));
}

static void onGesture(const Gesture &g) {
  Key k = g.key;
  if (g.type == GESTURE_DOWN || g.type == GESTURE_BOTH) pressScreen[k] = screen;
  else if (pressScreen[k] != screen) return;

  // Both keys: a signal being keyed stops here and doesn't count
  if (g.type == GESTURE_BOTH && pressing) {
    if (mode == TEXT) textKeyEnd(millis());
    dropPress();
  }

  Mode shown = mode;
  if (k == KEY_PRIMARY && g.type == GESTURE_DOWN) onKeyDown();
  if (k == KEY_PRIMARY && g.type == GESTURE_UP && pressing) onKeyUp(g.ms);
  if (mode != shown) return;

  if (mode == TEXT) textGesture(g);
  else if (mode == MENU) menuGesture(g);
  else readGesture(g);
}

static void onLetterEnd() {
  inLetter = false;
  seqStart();  // clear the matrix for the next letter
  termChartPrefix("");

  char c = morseDecode(pattern);
  Serial.printf("letter %s = %c\n", pattern, c ? c : '?');
  putOwn(c ? c : CHAR_BAD);
}

static void blink(int row, int col) {
  uint8_t v = 255 * BLINK_LEVEL;
  mxBlink(row, col, mxColor(v, v, v), BLINK_MS);
}

// Gaps in order of length; each fires once per silence
static void checkSilence() {
  if (keyDown(KEY_PRIMARY)) return;
  uint32_t quiet = millis() - releasedAt;
  if (inLetter && quiet >= timing.letterGap) onLetterEnd();
  if (!spaced && quiet >= timing.wordGap) {
    spaced = true;
    putOwn(' ');
    if (BLINK_WORD_GAP) blink(1, 1);
  }
  if (!lineBroken && quiet >= timing.lineBreak) {
    lineBroken = true;
    putOwn(CHAR_LINE_BREAK);
    if (BLINK_LINE_BREAK) blink(5, 1);
  }
}

static void onRemoteChar(uint16_t user, char c) {
  if (c >= ' ' && c != CHAR_BAD) Serial.printf("user %c: %c\n", userLetter(user), c);
  termPut(user, c);
}

// Sends what's due, takes in what arrived, and returns whether anyone else's
// key is down, as played back. Cursors show it by the latest message instead, as
// text doesn't wait for playback.
static bool updateRadio() {
  uint32_t now = millis();
  int user = settings.radio ? settings.userId : 0;
  if (radioUser != user) {  // changed in the menu
    radioUser = user;
    radioLink.setUser(user);
    memset(othersKey, 0, sizeof(othersKey));
    termCloseLines();
    radioListen(settings.radio);
    if (!settings.radio) radioStop();
  }

  RadioPacket p;
  while (radioReceive(p) && settings.radio) radioLink.receive(p.data, p.len, p.at);

  uint8_t out[MSG_MAX];
  int len = radioLink.build(now, settings.speed, out);
  if (len) radioSend(out, len);
  else if (!radioLink.active(now)) radioStop();

  static bool warned = false;
  bool conflict = radioLink.conflict(now);
  if (conflict && !warned) {
    Serial.printf("ID %c is also used by someone else\n", userLetter(settings.userId));
    char text[32];
    snprintf(text, sizeof(text), "ID %c in use nearby", userLetter(settings.userId));
    termFooter(text, true);
  }
  if (!conflict && warned && settings.extras == EXTRAS_TIMELINE) termFooter("");
  warned = conflict;

  bool any = false;
  for (int i = 0; i < MAX_PEERS; i++) {
    uint16_t user = radioLink.peers()[i].user;
    if (!user) continue;
    bool on = radioLink.keyNow(user, now);
    if (on != othersKey[i]) Serial.printf("user %c key %s\n", userLetter(user), on ? "down" : "up");
    othersKey[i] = on;
    termKey(user, on);
    any |= radioLink.play(user, now);
  }
  return any;
}

// Beep and LEDs, from this device's key and everyone else's
static void updateOutputs(bool othersOn) {
  static float volume = 0, level = 0;
  float v = keyedOn ? keyedVolume : 0;
#if HAS_BUZZER
  if (v == 0 && othersOn && (settings.beeps & WHO_OTHERS)) v = settings.volume * VOLUME_OTHERS;
#endif
  if (v != volume) {
    volume = v;
    if (v > 0) soundOn(v);
    else soundOff();
  }

  bool lit = (keyedOn && (settings.led & WHO_ME)) || (othersOn && (settings.led & WHO_OTHERS));
  float l = lit ? settings.ledLevel : 0;
  if (l != level) {
    level = l;
    ledSet(l);
  }
}

// Blinks BOOT_GREETING on R1C1 with standard timing: dot 1 unit, dash 3,
// gaps 1 inside a letter, 3 between letters, 7 between words
static void playGreeting() {
  uint8_t v = 255 * BOOT_GREETING_LEVEL;
  uint32_t white = mxColor(v, v, v);
  uint32_t unit = timing.unit;

  for (const char *p = BOOT_GREETING; *p; p++) {
    if (p != BOOT_GREETING) delay(2 * unit);  // letter gap, 1 unit already waited
    if (*p == ' ') {
      delay(4 * unit);  // word gap, 3 units already waited
      continue;
    }
    const char *pattern = morseEncode(*p);
    if (!pattern) continue;
    for (const char *s = pattern; *s; s++) {
      mxSet(1, 1, white);
      mxShow();
      termRefresh();  // mirror on the screen cursor
      delay((*s == '-' ? 3 : 1) * unit);
      mxSet(1, 1, 0);
      mxShow();
      termRefresh();
      delay(unit);
    }
  }
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
  // Drop output nobody is reading; by default it would stall the sketch
  Serial.setTxTimeoutMs(0);
#endif
  settingsBegin();
  displayBegin();
  mxBegin();
  keysBegin();
  ledBegin();
  soundBegin();
  termBegin();
  storageBegin();
  termLoad();
  termRefresh();

  radioUser = settings.radio ? settings.userId : 0;
  radioLink.onChar = onRemoteChar;
  timelineBegin(radioLink);
  radioLink.begin(radioUser, esp_random());
  radioListen(settings.radio);
  Serial.printf("user %c, radio %s\n", userLetter(settings.userId), settings.radio ? "on" : "off");

  playGreeting();
}

void loop() {
  gestureUpdate();
  Gesture g;
  while (gestureNext(g)) onGesture(g);

  // Fire on 10ms boundaries of held time; if a tick runs long, skip ahead
  // rather than firing a backlog
  if (pressing && keyDown(KEY_PRIMARY)) {
    uint32_t held = keyHeldMs(KEY_PRIMARY);
    if (held >= nextTickMs) {
      uint32_t tick = held - held % KEY_TICK_MS;
      onKeyHeld(tick);
      nextTickMs = tick + KEY_TICK_MS;
    }
  }

  updateOutputs(updateRadio());

  mxUpdate();
  if (mode == TEXT) {
    checkSilence();
    termRefresh();
  } else if (mode == READ) {
    termReadRefresh();
  }
  if (!keyDown(KEY_PRIMARY) && !inLetter) termSave();
}
