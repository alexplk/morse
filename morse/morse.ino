// Morse code trainer, for the devices in devices/ (build with ./build.sh).
// device.h sets the pins, the screen and which parts a device has; anything
// about the matrix, buzzer or key LED is skipped where there isn't one, but
// the matrix always has a copy on screen as the console cursor.
//
// Key down starts a beep (Beeps setting times per-key volume in device.h)
// and the key LED (LED setting). Each signal is drawn live on the matrix as it's
// held (see sequence.h): green dot filling up, turning into a red two-LED dash
// past the threshold. As a letter's first signal, holding past the command
// threshold makes it a command: a third LED fills and all three turn yellow.
//
// Text mode: after a release, silence moves through the gaps in constants.h:
//   letter gap  letter decoded and printed on screen, matrix cleared
//   word gap    space, R1C1 blinks white (BLINK_WORD_GAP)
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
// All unit-based times are scaled by the speed setting (see settings.h).
// At boot the matrix blinks BOOT_GREETING in Morse on R1C1.
// The main key is optional; the onboard button works on its own.

#include "device.h"
#include "constants.h"
#include "settings.h"
#include "display.h"
#include "matrix.h"
#include "button.h"
#include "sound.h"
#include "sequence.h"
#include "morse_code.h"
#include "terminal.h"
#include "mnemonics.h"
#include "menu.h"

enum Mode { TEXT, MENU };
static Mode mode = TEXT;

static uint32_t nextTickMs;  // held time at which onKeyHeld() next runs
static bool beeping;
static bool commandAllowed;  // the signal being keyed may become a command

// Letter in progress
static bool inLetter = false;
static char pattern[16];
static int patternLen;

// Silence since the last release, and which gaps it has already produced
static uint32_t releasedAt;
static bool spaced = true, lineBroken = true;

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
  termChartPrefix("");
  spaced = lineBroken = true;  // drop gaps still pending from text mode
  Serial.println("menu");
  menuOpen();
}

static void closeMenu() {
  mode = TEXT;
  seqStart();  // clear the matrix
  termRedraw();
  Serial.println("menu closed");
}

// Beep loudness for the key being pressed, 0 = silent
static float keyVolume() {
#if HAS_BUZZER
  return settings.volume * (buttonMainHeld() ? VOLUME_MAIN_KEY : VOLUME_ONBOARD_KEY);
#else
  return 0;
#endif
}

static void onKeyDown() {
  buttonLed(settings.keyLed);
  float volume = keyVolume();
  beeping = volume > 0;  // otherwise the buzzer is untouched
  if (beeping) soundOn(volume);

  if (mode == MENU) {
    // Menu signals act on release, so each one starts fresh on row 1
    commandAllowed = true;
    seqStart();
  } else {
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
  seqDrawHeld(heldMs, commandAllowed);
  if (mode == TEXT) showMnemonic(classify(heldMs, commandAllowed));
}

static void onKeyUp(uint32_t heldMs) {
  if (beeping) soundOff();
  buttonLed(0);
  Signal s = classify(heldMs, commandAllowed);
  seqCommit(s);
  Serial.printf("press %lu ms\n", heldMs);

  if (mode == MENU) {
    if (!menuInput(s)) closeMenu();
    return;
  }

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
  if (c) termPut(c);
  else termPut('?', true);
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
    termSpace();
    if (BLINK_WORD_GAP) blink(1, 1);
  }
  if (!lineBroken && quiet >= timing.lineBreak) {
    lineBroken = true;
    termNewline();
    if (BLINK_LINE_BREAK) blink(5, 1);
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
  settingsBegin();
  displayBegin();
  mxBegin();
  buttonBegin();
  soundBegin();
  termBegin();
  termRefresh();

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

  mxUpdate();
  if (mode == TEXT) {
    checkSilence();
    termRefresh();
  }
}
