// Checks the config parser and the disk format. With an image file as argument it
// reads config.md from it instead, or makes a new one if it doesn't exist (to try
// with a real computer: hdiutil attach). With a key after it, adds a keyboard to it.
#include <stdio.h>
#include <string.h>

#include <string>

#include "config/config.h"
#include "config/default_config.h"
#include "config/edit.h"
#include "disk/fat.h"

static uint8_t image[fat::SECTORS * fat::SECTOR];
static void readSector(uint32_t s, uint8_t *d) { memcpy(d, image + s * fat::SECTOR, fat::SECTOR); }
static void writeSector(uint32_t s, const uint8_t *d) { memcpy(image + s * fat::SECTOR, d, fat::SECTOR); }

static config::Config c;
static int failed = 0;

static void check(const std::string &what, const std::string &got, const std::string &want) {
  if (got == want) return;
  failed++;
  printf("FAIL %s: got \"%s\", want \"%s\"\n", what.c_str(), got.c_str(), want.c_str());
}

// "key=command(name=value,...)" for every entry, or the error.
static std::string parse(const std::string &text) {
  memcpy(c.text(), text.data(), text.size());
  if (!c.parse((uint16_t)text.size())) return "line " + std::to_string(c.errorLine()) + ": " + c.error();
  std::string r;
  for (uint8_t i = 0; i < c.count(); i++) {
    const config::Entry &e = c.entry(i);
    r += std::string(r.empty() ? "" : " ") + e.key + "=" + (e.command ? e.command : "") + "(";
    for (uint8_t k = 0; k < e.paramCount; k++) r += std::string(k ? "," : "") + c.param(e, k).name + "=" + c.param(e, k).value;
    r += ")";
  }
  return r;
}

static int useImage(const char *path, const char *add) {
  if (FILE *f = fopen(path, "rb")) {
    const size_t n = fread(image, 1, sizeof(image), f);
    fclose(f);
    if (n != sizeof(image)) return printf("short image\n"), 1;
    const int32_t len = fat::readFile(readSector, config::FILE_NAME, c.text(), config::MAX_TEXT);
    if (len < 0) return printf("read: %d\n", len), 1;
    if (add) {
      const int32_t n = config::addKeyboard(c.text(), (uint16_t)len, config::MAX_TEXT, add, "Bear");
      if (n < 0 || !fat::writeFile(readSector, writeSector, config::FILE_NAME, c.text(), (uint32_t)n)) return printf("no room\n"), 1;
      if (!(f = fopen(path, "wb"))) return 1;
      fwrite(image, 1, sizeof(image), f);
      fclose(f);
      return 0;
    }
    printf("%s\n", parse(std::string(c.text(), (size_t)len)).c_str());
    return 0;
  }
  fat::format(writeSector, "MORSE", config::FILE_NAME, config::DEFAULT_TEXT);
  FILE *f = fopen(path, "wb");
  if (!f) return 1;
  fwrite(image, 1, sizeof(image), f);
  fclose(f);
  return 0;
}

int main(int argc, char **argv) {
  if (argc > 1) return useImage(argv[1], argc > 2 ? argv[2] : nullptr);

  const std::string example = "t=trainer() k=keyboard() i=keyboard(bt=iphone,layout=layout-1) m=morse() p=pair() b=battery() c=config()";
  check("example", parse(config::DEFAULT_TEXT), example);
  check("find", c.param(*c.find("I"), "BT"), "iphone");
  check("no such key", c.find("x") ? "found" : "none", "none");
  check("empty", parse(""), "");
  check("no newline at the end", parse("/a\nb"), "a=b()");
  check("spaces and Windows lines", parse("\r\n  / a \r\n\r\n  do this  now \r\n x :  1: 2 \r\ny:\r\n"), "a=do this  now(x=1: 2,y=)");
  check("slash in a value", parse("/a\nb\nc: /d/e\n"), "a=b(c=/d/e)");
  check("notes first", parse("my config\n\n/a\nb\n"), "a=b()");
  check("only parameters", parse("/layout-alex\nbase-layout: layout-1\nlayer -: morse\n"), "layout-alex=(base-layout=layout-1,layer -=morse)");
  check("no command", parse("/a\n\n/b\nc"), "line 1: no command");
  check("no command at the end", parse("/a\nb\n/c\n\n"), "line 3: no command");
  check("no colon", parse("/a\nb\nc: 1\noops\n"), "line 4: no colon");
  check("no name", parse("/a\nb\n: 1\n"), "line 3: no name");
  check("no key", parse("/\nb\n"), "line 1: no key");
  check("twice", parse("/a\nb\n/A\nc\n"), "line 3: key used twice");
  std::string many;
  for (int i = 0; i < 65; i++) many += "/" + std::to_string(i) + "\nx\n";
  check("too many", parse(many), "line 129: too many entries");

  char edited[200];
  auto change = [&](const std::string &from, const char *key, const char *device) {
    memcpy(edited, from.data(), from.size());
    const int32_t n = device ? config::addKeyboard(edited, (uint16_t)from.size(), sizeof(edited), key, device)
                             : config::removeEntry(edited, (uint16_t)from.size(), key);
    return n < 0 ? std::string("failed") : std::string(edited, (size_t)n);
  };
  check("add", change("/t\ntrainer\n", "b", "Bear"), "/t\ntrainer\n\n/b\nkeyboard\nbt: Bear\n");
  check("add, no newline", change("/t\ntrainer", "b", "Bear"), "/t\ntrainer\n\n/b\nkeyboard\nbt: Bear\n");
  check("add, empty lines", change("/t\ntrainer\n\n\n", "b", "Bear"), "/t\ntrainer\n\n\n/b\nkeyboard\nbt: Bear\n");
  check("add to nothing", change("", "b", "Bear"), "/b\nkeyboard\nbt: Bear\n");
  check("add, no room", change(std::string(190, 'x'), "b", "Bear"), "failed");
  const std::string notes = "# my notes\n\n / B \r\nkeyboard\nbt: /x\n\n/bb\nmorse\n";
  check("remove", change(notes, "b", nullptr), "# my notes\n\n/bb\nmorse\n");
  check("remove the last", change(notes, "bb", nullptr), "# my notes\n\n / B \r\nkeyboard\nbt: /x\n\n");
  check("remove a missing one", change(notes, "x", nullptr), "failed");

  check("blank disk", fat::isFormatted(readSector) ? "yes" : "no", "no");
  fat::format(writeSector, "MORSE", config::FILE_NAME, config::DEFAULT_TEXT);
  check("formatted", fat::isFormatted(readSector) ? "yes" : "no", "yes");
  char text[512];
  const int32_t len = fat::readFile(readSector, "CONFIG.md", text, sizeof(text));
  check("read back", std::string(text, len > 0 ? (size_t)len : 0), config::DEFAULT_TEXT);
  check("missing file", std::to_string(fat::readFile(readSector, "other.md", text, sizeof(text))), "-1");
  check("too long", std::to_string(fat::readFile(readSector, "config.md", text, 10)), "-2");

  // Write over it many times, in all sizes: no space is lost.
  static char big[config::MAX_TEXT + 1], back[config::MAX_TEXT];
  for (uint32_t round = 0; round < 500; round++) {
    const uint32_t n = round * 977 % (config::MAX_TEXT + 1);
    for (uint32_t i = 0; i < n; i++) big[i] = (char)('a' + (i + round) % 26);
    if (!fat::writeFile(readSector, writeSector, "config.md", big, n)) { check("write", "failed", ""); break; }
    const int32_t got = fat::readFile(readSector, "config.md", back, sizeof(back));
    if (got != (int32_t)n || memcmp(big, back, n)) { check("write and read back", std::to_string(got), std::to_string(n)); break; }
  }
  check("write a missing file", fat::writeFile(readSector, writeSector, "other.md", big, 1) ? "yes" : "no", "no");
  if (memcmp(image + fat::SECTOR, image + 2 * fat::SECTOR, fat::SECTOR)) check("FAT copies", "differ", "same");
  static char huge[fat::SECTORS * fat::SECTOR];
  check("too big for the disk", fat::writeFile(readSector, writeSector, "config.md", huge, sizeof(huge)) ? "yes" : "no", "no");
  check("still there", std::to_string(fat::readFile(readSector, "config.md", back, sizeof(back))), std::to_string(499 * 977 % 4097));

  printf("config: %s\n", failed ? "FAILED" : "all passed");
  return failed ? 1 : 0;
}
