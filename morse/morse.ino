// Morse code trainer, for the devices in devices/ (build with ./build.sh).
// device.h sets the pins, the screen and which parts a device has; anything
// about the matrix, buzzer or key LED is skipped where there isn't one, but
// the matrix always has a copy on screen as the console cursor.
//
// Key down starts a beep (Volume setting times per-key volume in device.h)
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
// The screen footer (Extras setting) shows either a mnemonic for the letter
// being keyed, updated live and kept until the next letter, or the last press
// duration as units x unit length, then total ms. With the Chart
// setting on, the console is one line and a Morse chart fills the rest,
// greying letters that don't match the signals keyed so far. A command opens
// the menu.
//
// Menu mode (see menu.h): every signal acts on release, so each one is drawn
// on row 1 and there are no gaps.
//
// Read mode, from the menu: past messages. A tap scrolls up READ_SCROLL_ROWS, a
// hold scrolls down as many every dash threshold. A hold that starts at the end
// goes back to text mode instead. There's no beep.
//
// All unit-based times are scaled by the speed setting (see settings.h).
// Keying and text go out by radio as they happen, and other users' show up in
// the console (docs/protocol.md). Menu signals aren't sent. The Radio setting
// turns all that off, for practice.
//
// At boot the matrix blinks BOOT_GREETING in Morse on R1C1.
// The main key is optional; the onboard button works on its own.

#include "device.h"
#include "constants.h"
#include "settings.h"
#include "display.h"
#include "matrix.h"
#include "button.h"
#include "sound.h"
#include "led.h"
#include "protocol.h"
#include "link.h"
#include "radio.h"
#include "sequence.h"
#include "morse_code.h"
#include "storage.h"
#include "terminal.h"
#include "mnemonics.h"
#include "menu.h"

enum Mode { TEXT, MENU, READ };
static Mode mode = TEXT;

static uint32_t nextTickMs;  // held time at which onKeyHeld() next runs
static bool keyedOn;         // this device's key, as shown by beep and LEDs
static float keyedVolume;    // its beep loudness, 0 = silent
static bool keySent;         // the signal being keyed goes out by radio
static uint32_t keyDownAt;
static bool commandAllowed;  // the signal being keyed may become a command
static bool ignoreKey;       // the rest of this press does nothing

// Hold in read mode
static bool readExit;          // started at the end, so it exits
static uint32_t nextScrollMs;  // held time at which it next acts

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

static void openMenu() {
  mode = MENU;
  termFooter("");
  inLetter = false;
  termKeyCancel(settings.userId);
  termChartPrefix("");
  spaced = lineBroken = true;  // drop gaps still pending from text mode
  Serial.println("menu");
  menuOpen(radioLink.conflict(millis()));
}

static void showText() {
  mode = TEXT;
  seqStart();  // clear the matrix
  termRedraw();
  Serial.println("text");
}

static void showRead() {
  mode = READ;
  seqStart();
  termReadOpen();
  Serial.println("read");
}

// A hold in read mode, however long so far
static void readHold(uint32_t heldMs) {
  for (; mode == READ && heldMs >= nextScrollMs; nextScrollMs += timing.dash) {
    if (readExit) {
      ignoreKey = true;
      keyedOn = false;
      showText();
    } else {
      termReadScroll(READ_SCROLL_ROWS);
    }
  }
}

// Beep loudness for the key being pressed, 0 = silent
static float keyVolume() {
#if HAS_BUZZER
  return (settings.beeps & WHO_ME ? settings.volume : 0) * (buttonMainHeld() ? VOLUME_MAIN_KEY : VOLUME_ONBOARD_KEY);
#else
  return 0;
#endif
}

static void onKeyDown() {
  ignoreKey = false;
  keyedOn = true;
  keyedVolume = mode == READ ? 0 : keyVolume();
  keyDownAt = millis() - buttonHeldMs();
  keySent = mode == TEXT && settings.radio;
  if (keySent) radioLink.key(true, keyDownAt);
  Serial.println("key down");

  if (mode == MENU) {
    // Menu signals act on release, so each one starts fresh on row 1
    commandAllowed = true;
    seqStart();
  } else if (mode == READ) {
    commandAllowed = false;
    seqStart();
    readExit = termReadAtEnd();
    nextScrollMs = timing.dash;
  } else {
    termKey(settings.userId, true);
    if (settings.extras == EXTRAS_STATS) termFooter("");
    commandAllowed = !inLetter;
    if (commandAllowed) {
      inLetter = true;
      patternLen = 0;
      seqStart();
    }
    showMnemonic(DOT);
  }
  seqDrawHeld(0, commandAllowed);
}

// Runs every KEY_TICK_MS while the key is down. UI updates go here.
static void onKeyHeld(uint32_t heldMs) {
  if (ignoreKey) return;
  if (mode == READ) readHold(heldMs);
  if (ignoreKey) return;
  seqDrawHeld(heldMs, commandAllowed);
  if (mode == TEXT) showMnemonic(classify(heldMs, commandAllowed));
}

static void onKeyUp(uint32_t heldMs) {
  keyedOn = false;
  if (ignoreKey) return;
  if (keySent) radioLink.key(false, keyDownAt + heldMs);
  Signal s = classify(heldMs, commandAllowed);
  seqCommit(s);
  Serial.printf("press %lu ms\n", heldMs);

  if (mode == MENU) {
    MenuResult result = menuInput(s);
    if (result == MENU_CLOSED) showText();
    if (result == MENU_READ) showRead();
    return;
  }

  if (mode == READ) {
    if (s == DOT) termReadScroll(-READ_SCROLL_ROWS);
    else readHold(heldMs);
    return;
  }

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
  } else {
    char text[32];
    snprintf(text, sizeof(text), "%.1f x %lu ms   %lu ms", (float)heldMs / timing.unit, timing.unit, heldMs);
    termFooter(text);
  }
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
  if (buttonDown()) return;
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
  buttonBegin();
  ledBegin();
  soundBegin();
  termBegin();
  storageBegin();
  termLoad();
  termRefresh();

  radioUser = settings.radio ? settings.userId : 0;
  radioLink.onChar = onRemoteChar;
  radioLink.begin(radioUser, esp_random());
  radioListen(settings.radio);
  Serial.printf("user %c, radio %s\n", userLetter(settings.userId), settings.radio ? "on" : "off");

  playGreeting();
}

void loop() {
  buttonUpdate();

  if (buttonPressed()) {
    onKeyDown();
    nextTickMs = KEY_TICK_MS;
  }

  // Fire on 10ms boundaries of held time; if a tick runs long, skip ahead
  // rather than firing a backlog
  if (buttonDown()) {
    uint32_t held = buttonHeldMs();
    if (held >= nextTickMs) {
      uint32_t tick = held - held % KEY_TICK_MS;
      onKeyHeld(tick);
      nextTickMs = tick + KEY_TICK_MS;
    }
  }

  if (buttonReleased()) onKeyUp(buttonPressMs());

  updateOutputs(updateRadio());

  mxUpdate();
  if (mode == TEXT) {
    checkSilence();
    termRefresh();
  } else if (mode == READ) {
    termReadRefresh();
  }
  if (!buttonDown() && !inLetter) termSave();
}
