// Checks the trainer's text and cheat sheet by keying the C++ engine, and draws
// frames. With a folder as argument it saves them there as pictures (PPM).
#include <stdio.h>
#include <string.h>

#include <string>

#include "layouts.h"
#include "trainer/draw.h"
#include "trainer/sheet.h"

static int failed = 0;
static const char *dir = nullptr;

static void check(const std::string &what, const std::string &got, const std::string &want) {
  if (got == want) return;
  failed++;
  printf("FAIL %s: got \"%s\", want \"%s\"\n", what.c_str(), got.c_str(), want.c_str());
}

static void save(const char *name, const uint16_t *frame) {
  if (!dir) return;
  FILE *f = fopen((std::string(dir) + "/" + name + ".ppm").c_str(), "wb");
  if (!f) return;
  fprintf(f, "P6 %d %d 255\n", trainer::WIDTH, trainer::HEIGHT);
  for (int i = 0; i < trainer::WIDTH * trainer::HEIGHT; i++) {
    const uint16_t p = frame[i];
    const uint16_t v = (uint16_t)(p << 8 | p >> 8);
    const uint8_t rgb[3] = {(uint8_t)((v >> 11) * 255 / 31), (uint8_t)(((v >> 5) & 63) * 255 / 63),
                            (uint8_t)((v & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

struct Rig {
  const kb::Layout &layout = kb::dotDashDoubleLast1;
  kb::State state;
  trainer::Trainer t{layout};
  Rig() { kb::reset(state); }
  void key(int k, bool down) {
    kb::Output out;
    kb::step(layout, state, k, down, out);
    t.update(state, out);
  }
  void wait() {
    if (!kb::canExpire(layout, state)) return;
    kb::Output out;
    kb::expire(layout, state, out);
    t.update(state, out);
  }
  void tap(const char *keys) {
    for (; *keys; keys++) { key(*keys - '0', true); key(*keys - '0', false); }
  }
  void type(const char *s) {
    for (; *s; s++) {
      if (*s == ' ') tap("4");
      for (const trainer::SheetRow &r : trainer::SHEET) {
        if (r.ch != *s) continue;
        if (*s >= '0' && *s <= '9') { key(1, true); tap(r.keys + 1); key(1, false); }
        else tap(r.keys);
      }
    }
  }
  void arrows() { key(4, true); tap("3"); key(4, false); }
  std::string text() { return t.view().text; }
  std::string letter() { return std::string(t.view().elements) + (t.view().letter ? t.view().letter : '?'); }
  std::string page() { return std::to_string(t.view().page); }
  void shot(const char *name) {
    static uint16_t frame[trainer::WIDTH * trainer::HEIGHT];
    trainer::draw(t.view(), layout, frame);
    save(name, frame);
  }
};

int main(int argc, char **argv) {
  if (argc > 1) dir = argv[1];

  // Every cheat sheet entry types its own character.
  for (const trainer::SheetRow &r : trainer::SHEET) {
    Rig rig;
    const char s[2] = {r.ch, 0};
    rig.type(s);
    check(std::string("sheet ") + r.ch, rig.text(), s);
  }
  check("sheet size", std::to_string(sizeof(trainer::SHEET) / sizeof(trainer::SHEET[0])), "54");

  Rig a;
  a.shot("00-empty");
  a.type("MORSE CODE IS FUN AN");
  check("text", a.text(), "MORSE CODE IS FUN AN");
  a.tap("2");
  a.key(3, true);
  a.key(4, true);
  check("in progress", a.letter(), "-..D");
  a.shot("01-typing");
  a.key(3, false);
  a.key(4, false);
  check("typed", a.text(), "MORSE CODE IS FUN AND");
  a.shot("02-typed");

  a.tap("3");
  a.key(1, true);
  check("double held", a.letter(), "..I");
  a.key(1, false);
  a.tap("1");  // backspace
  check("backspace", a.text(), "MORSE CODE IS FUN AND");
  a.tap("3");
  a.wait();
  check("cancelled", a.letter(), "?");

  a.key(1, true);
  a.shot("03-numbers");
  a.tap("33");
  check("numbers", a.letter(), "..---2");
  a.shot("04-number-2");
  a.key(1, false);
  check("number typed", a.text(), "MORSE CODE IS FUN AND2");

  a.arrows();
  a.tap("33");
  check("left", std::to_string(a.t.view().cursor), "20");
  a.shot("05-arrows");
  a.tap("2");
  a.key(2, true);
  a.shot("06-option");
  a.tap("0");
  a.key(2, false);
  check("option backspace", a.text(), "MORSE CODE IS FUN D2");
  a.wait();
  a.tap("222");
  a.key(2, true);
  a.tap("0");
  a.key(2, false);
  check("command backspace", a.text(), "D2");
  a.wait();
  check("sheet closed", a.page(), "-1");
  a.tap("4");
  a.shot("07-sheet1");
  a.tap("4");
  a.shot("08-sheet2");
  a.tap("4");
  a.shot("09-sheet3");
  a.tap("4");
  check("sheet wraps", a.page(), "0");
  a.tap("1");
  check("sheet up", a.page(), "2");
  a.tap("0");
  check("exit closes the sheet", a.page(), "-1");

  // Longer than the memory: keeps going, dropping the oldest text.
  Rig b;
  for (int i = 0; i < 60; i++) b.type("WXYZ ");
  check("long text", b.text().substr(b.text().size() - 10), "WXYZ WXYZ ");
  b.type("$$$");
  b.shot("10-long");
  Rig w;
  for (int i = 0; i < 40; i++) { w.type("M"); w.shot("11-one-word"); }
  Rig c;
  c.type("AB");
  c.key(1, true); c.key(4, true); c.key(4, false); c.key(1, false);
  check("return", c.text(), "AB\n");
  c.shot("12-return");
  c.type("C");
  c.arrows();
  c.key(2, true);
  c.shot("13-shift");
  c.key(2, false);
  c.tap("0");
  c.t.notice("config line 112: too many entries");
  c.shot("14-notice");
  c.key(3, true);
  check("a key clears the notice", c.t.view().notice, "");

  if (dir) {
    static uint16_t frame[trainer::WIDTH * trainer::HEIGHT];
    for (uint8_t p = 0; p < 3; p++) {
      trainer::drawChart(p, frame);
      save(("15-chart" + std::to_string(p)).c_str(), frame);
    }
    Rig k;
    const char *const TITLES[][3] = {{"Trainer", "", ""}, {"USB-C", "Keyboard", ""}, {"iphone", "Keyboard", ""},
                                     {"iphone", "pair with \"Morse iphone\"", ""}, {"iphone", "connecting...", "hold .- to pair again"}};
    char shot[] = "16-title0";
    for (auto &t : TITLES) {
      trainer::draw(k.t.view(), k.layout, frame, t[0], t[1], t[2]);
      save(shot, frame);
      shot[8]++;
    }
    k.t.notice("config loaded: 4");
    trainer::draw(k.t.view(), k.layout, frame, "Trainer");
    save("17-notice", frame);
    trainer::drawMessage("No such app", "config", frame);
    save("18-message", frame);

    pairs::View p{};
    p.count = 4;
    p.more[1] = true;
    p.held = 1 << 4;
    const char *const NAMES[] = {"iPhone", "MacBook", "Bear", "Koala"}, *const KEYS[] = {"i", "m", "b", "k"};
    for (uint8_t i = 0; i < 4; i++) {
      strcpy(p.rows[i].name, NAMES[i]);
      strcpy(p.rows[i].key, KEYS[i]);
      p.rows[i].paired = i < 2;
      p.rows[i].selected = i == 1;
    }
    trainer::drawPairs(p, k.layout, frame);
    save("19-pairs", frame);
    p = pairs::View{};
    strcpy(p.title, "Delete MacBook?");
    strcpy(p.detail, "/m and its pairing");
    p.asking = true;
    trainer::drawPairs(p, k.layout, frame);
    save("20-delete", frame);
    p = pairs::View{};
    strcpy(p.title, "No devices");
    trainer::drawPairs(p, k.layout, frame);
    save("21-none", frame);
    char name[] = "22-battery0";
    for (const battery::Reading r : {battery::Reading{4000, false}, battery::Reading{3600, false}, battery::Reading{4190, true}, battery::Reading{4900, true}}) {
      trainer::drawBattery(r, frame);
      save(name, frame);
      name[10]++;
    }
    static reader::Reader r;
    FILE *f = argc > 2 ? fopen(argv[2], "rb") : nullptr;  // a config file to show
    const size_t n = f ? fread(r.text(), 1, config::MAX_TEXT, f) : 0;
    if (f) fclose(f);
    r.setLength((uint16_t)n);
    char shot2[] = "23-config0";
    for (int i = 0; i < 3; i++, r.scroll(1), shot2[9]++) {
      reader::View w;
      r.fill(w, trainer::charWidth, trainer::ROW_WIDTH);
      trainer::drawText(w, frame);
      save(shot2, frame);
    }
    const char MEDIA[6][24] = {"play", "louder", "mute", "previous", "quieter", "next"};
    trainer::drawKeys("iPhone", "Media", "", MEDIA, true, 1 << 1, k.layout, frame);
    save("24-media", frame);
    const char DRUMS[6][24] = {"crash", "open hat", "ride", "kick", "snare", "hat"};
    trainer::drawKeys("MacBook", "MIDI ch 10", "", DRUMS, false, 1 << 3, k.layout, frame);
    save("25-drums", frame);
    const char CHORDS[6][24] = {"c4 e4 g4", "f4 a4 c5", "g4 b4 d5 f5", "a3 c4 e4", "c2", "eb4"};
    trainer::drawKeys("MacBook", "connecting...", "Mac: Audio MIDI Setup, Bluetooth", CHORDS, false, 0, k.layout, frame);
    save("26-chords", frame);
    uint8_t last = 0;
    for (uint16_t mv = 2800; mv < 4400; mv++) {
      const uint8_t now = battery::percent(mv);
      if (now < last || now > 100) { printf("FAIL battery percent at %u\n", mv); return 1; }
      last = now;
    }
  }

  printf("trainer: %s\n", failed ? "FAILED" : "all passed");
  return failed ? 1 : 0;
}
