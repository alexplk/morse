// Types words into the sleeping shell and checks which app they start.
#include <stdio.h>
#include <string.h>

#include <initializer_list>
#include <string>

#include "config/default_config.h"
#include "layouts.h"
#include "shell/shell.h"
#include "trainer/sheet.h"

static int failed = 0;
static config::Config c;

static void check(const std::string &what, const std::string &got, const std::string &want) {
  if (got == want) return;
  failed++;
  printf("FAIL %s: got \"%s\", want \"%s\"\n", what.c_str(), got.c_str(), want.c_str());
}

static void load(const char *text) {
  strcpy(c.text(), text);
  if (!c.parse((uint16_t)strlen(text))) check("config", c.error(), "");
}

// Keys the letters on the real layout; "|" is a long pause. Returns the key of the
// entry that starts and what it started.
static std::string type(const char *letters) {
  static const char *const NAMES[] = {"asleep", "trainer", "keyboard", "morse", "pair", "battery", "config", "midi", "message"};
  const kb::Layout &layout = kb::dotDashDoubleLast1;
  kb::State state;
  kb::reset(state);
  shell::Shell s;
  std::string r;
  for (const char *l = letters; *l; l++) {
    if (*l == '|') { s.forget(); continue; }
    std::string keys = *l == ' ' ? "4" : "";
    for (const trainer::SheetRow &row : trainer::SHEET) if (row.ch == *l) keys = row.keys;
    const bool digit = *l >= '0' && *l <= '9';
    for (size_t i = 0; i < keys.size() * 2; i++) {
      // Digits hold their first key around the others.
      const size_t n = keys.size();
      const size_t k = !digit ? i / 2 : i == 0 || i == 2 * n - 1 ? 0 : (i + 1) / 2;
      const bool down = digit ? i == 0 || (i != 2 * n - 1 && i % 2 == 1) : i % 2 == 0;
      kb::Output out;
      kb::step(layout, state, (uint8_t)(keys[k] - '0'), down, out);
      if (const config::Entry *e = s.typed(c, out)) {
        s.start(c, *e);
        shell::View v;
        trainer::Trainer t(layout);
        s.fill(v, t.view(), s.bluetooth() ? shell::Link::BtPairing : shell::Link::Usb);
        return std::string(e->key) + " " + NAMES[(int)s.app()] + (s.typesToUsb() ? " usb" : "") + (v.detail[0] ? std::string(" ") + v.detail : "") +
               (l[1] ? " early" : "");
      }
    }
  }
  return "nothing";
}

int main() {
  load(config::DEFAULT_TEXT);
  check("t", type("T"), "t trainer");
  check("k", type("K"), "k keyboard usb Keyboard");
  check("i", type("I"), "i keyboard pair with \"Morse iphone\"");
  check("m", type("M"), "m morse");
  check("p", type("P"), "p pair");
  check("b", type("B"), "b battery");
  check("c", type("C"), "c config");
  check("other letter", type("E"), "nothing");
  check("after a wrong letter", type("EM"), "m morse");
  check("space first", type(" M"), "m morse");
  check("first app", shell::firstApp(c)->key, "t");
  check("nothing hidden", shell::hidden(c) ? "hidden" : "none", "none");

  load("/layout-alex\nbase-layout: layout-1\nlayer -: morse\n\n/mac\nkeyboard\n\n/map\nmorse\n\n/2\nsing\n");
  check("word", type("MAC"), "mac keyboard usb Keyboard");
  check("another with the same start", type("MAP"), "map morse");
  check("restart inside a word", type("MMAP"), "map morse");
  check("pause", type("MA|P"), "nothing");
  check("unfinished", type("MA"), "nothing");
  check("space breaks it", type("MA P"), "nothing");
  check("digit, unknown command", type("2"), "2 message sing");
  check("a layout is not an app", type("LAYOUT-ALEX"), "nothing");
  check("first app skips the layout", shell::firstApp(c)->key, "mac");

  load("/t\ntrainer\n\n/tr\nmorse\n");
  check("hidden", shell::hidden(c) ? shell::hidden(c)->key : "none", "tr");

  shell::Shell s;
  s.turnPage(-1);
  shell::View v;
  trainer::Trainer t(kb::dotDashDoubleLast1);
  s.fill(v, t.view(), shell::Link::None);
  check("chart wraps", std::to_string(v.page), "2");

  load(config::DEFAULT_TEXT);
  auto title = [&](shell::Link link) { s.fill(v, t.view(), link); return std::string(v.title) + "/" + v.detail; };
  s.start(c, *c.find("t"));
  check("trainer title", title(shell::Link::None), "Trainer/");
  s.typing();
  check("gone once typing", title(shell::Link::None), "/");
  s.start(c, *c.find("i"));
  check("connected", title(shell::Link::BtConnected), "iphone/Keyboard");
  s.typing();
  check("typing", title(shell::Link::BtConnected), "/");
  check("lost connection", title(shell::Link::BtLooking), "iphone/connecting...");

  // The pair app: what it shows after pressing keys one at a time.
  enum { EXIT, UP, OTHER, NEW, DOWN, DELETE };
  load("/t\ntrainer\n\n/i\nkeyboard\nbt: iPhone\n\n/k\nkeyboard\n\n/m\nkeyboard\nbt: MacBook\n");
  pairs::Pairs p;
  pairs::Do last = pairs::Do::Nothing;
  auto show = [&]() {
    pairs::View w;
    p.fill(w, c, [](const char *name) { return strcmp(name, "iPhone") == 0; });
    std::string r = std::string(w.title) + (w.detail[0] ? std::string("/") + w.detail : "");
    for (uint8_t i = 0; i < w.count; i++)
      r += std::string(i ? " " : "") + (w.rows[i].selected ? ">" : "") + w.rows[i].name + (w.rows[i].paired ? "+" : "");
    return r;
  };
  auto tap = [&](std::initializer_list<int> keys, uint32_t seed = 1) {
    for (int k : keys) {
      p.key(c, (uint8_t)k, true, (uint8_t)(1 << k), seed);
      last = p.key(c, (uint8_t)k, false, 0, seed);
    }
    return show();
  };
  check("list", show(), ">iPhone+ MacBook");
  check("down", tap({DOWN}), "iPhone+ >MacBook");
  check("round", tap({DOWN}), ">iPhone+ MacBook");
  check("up", tap({UP}), "iPhone+ >MacBook");
  check("delete?", tap({DELETE}), "Delete MacBook?//m and its pairing");
  check("twice is no", tap({DELETE}), "iPhone+ >MacBook");
  check("nothing done", last == pairs::Do::Nothing ? "yes" : "no", "yes");
  tap({DELETE, NEW});
  check("deleted", last == pairs::Do::Delete ? p.entryKey() : "no", "m");
  check("new?", tap({NEW}), "Add Bear?/wakes with b");
  tap({NEW});
  check("added", last == pairs::Do::Add ? std::string(p.entryKey()) + p.device() : "no", "bBear");
  check("skips keys in use", tap({NEW}, 12), "Add Newt?/wakes with n");
  check("exit is no", tap({EXIT}), "iPhone+ >MacBook");
  tap({EXIT});
  check("exit", last == pairs::Do::Exit ? "yes" : "no", "yes");
  p.key(c, DELETE, true, 1 << DELETE, 1);
  p.key(c, NEW, true, 1 << DELETE | 1 << NEW, 1);
  p.key(c, DELETE, false, 1 << NEW, 1);
  last = p.key(c, NEW, false, 0, 1);
  check("a hand on the keys does nothing", last == pairs::Do::Nothing ? show() : "did", "iPhone+ >MacBook");
  load("/t\ntrainer\n");
  check("none", tap({DELETE}), "No devices");
  std::string all;
  for (char l = 'a'; l <= 'z'; l++) all += std::string("/") + l + "\nmorse\n";
  load(all.c_str());
  check("no letter left", tap({NEW}), "No free letter");

  // The config app, with every character 1 wide and rows of 10.
  static reader::Reader r;
  auto rows = [&](const std::string &from) {
    memcpy(r.text(), from.data(), from.size());
    r.setLength((uint16_t)from.size());
    reader::View w;
    r.fill(w, [](char) { return 1.0f; }, 10);
    std::string s = std::to_string(w.first) + "/" + std::to_string(w.total) + ":";
    for (uint8_t i = 0; i < reader::ROWS && w.first + i < w.total; i++) s += std::string(w.rows[i]) + "|";
    return s;
  };
  check("as typed", rows("/a\r\nb: 1\n\n/c\n\n\n"), "0/4:/a|b: 1||/c|");
  check("wrapped", rows("name: a long value\nabcdefghijklmno"), "0/4:name: a |long value|abcdefghij|klmno|");
  check("empty text", rows("\n\n"), "0/0:");
  std::string lines, bottom = "8/20:";
  for (int i = 0; i < 20; i++) lines += std::to_string(i) + "\n";
  for (int i = 8; i < 20; i++) bottom += std::to_string(i) + "|";
  r.scroll(1);
  check("scrolled", rows(lines).substr(0, 5), "6/20:");
  r.scroll(1);
  check("stops at the end", rows(lines), bottom);
  r.scroll(-1);
  r.scroll(-1);
  check("stops at the top", rows(lines).substr(0, 5), "0/20:");

  // Media keys and MIDI.
  load("/e\nkeyboard\nlayout: media\nbt: iPhone\n\n/d\nmidi\nbt: MacBook\nch: 10\n\n/u\nmidi\nch: 1\nR1C1: c4 e4 g4\nR2C1: 36\nvelocity: 90\n"
       "\n/x\nmidi\nR1C1: h4\n\n/y\nmidi\nch: 17\n");
  shell::Shell m;
  shell::View mv;
  auto keys = [&]() {
    std::string r = std::string(mv.title) + "/" + mv.detail + ":";
    for (int k = 0; k < 6; k++) r += std::string(k ? "," : "") + mv.keys[k];
    return r;
  };
  m.start(c, *c.find("e"));
  m.fill(mv, t.view(), shell::Link::BtConnected);
  check("media", keys(), "iPhone/Media:play,louder,mute,previous,quieter,next");
  check("media over bluetooth", m.media() && m.bluetooth() ? "yes" : "no", "yes");
  m.start(c, *c.find("d"));
  m.fill(mv, t.view(), shell::Link::BtNotListening);
  check("drums", keys(), "MacBook/connected, not listening:crash,open hat,ride,kick,snare,hat");
  m.start(c, *c.find("u"));
  m.fill(mv, t.view(), shell::Link::Usb);
  check("a chord among drums", keys(), "USB-C/drums, ch 1:C,open hat,ride,kick,snare,hat");
  check("usb", m.typesToUsb() && !m.bluetooth() && m.app() == shell::App::Midi ? "yes" : "no", "yes");
  check("velocity", std::to_string(m.pad().velocity) + " " + std::to_string(m.pad().notes[0][2]), "90 67");
  m.start(c, *c.find("x"));
  m.fill(mv, t.view(), shell::Link::Usb);
  check("not a note", std::string(mv.title) + ": " + mv.detail, "Mistake in config: R1C1: not a note");
  m.start(c, *c.find("y"));
  m.fill(mv, t.view(), shell::Link::Usb);
  check("bad channel", mv.detail, "ch: a channel is 1 to 16");
  load("/dc\nmidi\nplay: chords\n\n/db\nmidi\nplay: bass\nkey: eb\nch: 2\n\n/dm\nmidi\nplay: chords\nkey: a\nscale: minor\nR1C3: a4\n\n"
       "/dx\nmidi\nplay: chords\nkey: h\n");
  m.start(c, *c.find("dc"));
  m.fill(mv, t.view(), shell::Link::Usb);
  check("chords", keys(), "USB-C/c major chords, ch 1:F,G,Am,C,Dm,Em");
  check("chord notes", std::to_string(m.pad().notes[2][0]) + " " + std::to_string(m.pad().notes[2][2]), "69 76");
  m.start(c, *c.find("db"));
  m.fill(mv, t.view(), shell::Link::Usb);
  check("bass", keys(), "USB-C/eb major bass, ch 2:Ab,Bb,C,Eb,F,G");
  check("bass notes", std::to_string(m.pad().notes[3][0]) + " " + std::to_string(m.pad().notes[2][0]), "39 48");
  m.start(c, *c.find("dm"));
  m.fill(mv, t.view(), shell::Link::Usb);
  check("minor, one key set", keys(), "USB-C/a minor chords, ch 1:Dm,Em,a4,Am,Bdim,C");
  m.start(c, *c.find("dx"));
  m.fill(mv, t.view(), shell::Link::Usb);
  check("bad key", mv.detail, "key: a key is c, eb, f# and so on");
  load("/n\nmidi\nR1C1: 60 eb4 fs4 bb-1 c#9 g9\n");
  m.start(c, *c.find("n"));
  check("note names", std::to_string(m.pad().notes[0][1]) + " " + std::to_string(m.pad().notes[0][2]) + " " +
        std::to_string(m.pad().notes[0][3]) + " " + std::to_string(m.pad().notes[0][4]) + " " + std::to_string(m.pad().notes[0][5]), "63 66 10 121 127");

  printf("shell: %s\n", failed ? "FAILED" : "all passed");
  return failed ? 1 : 0;
}
