#include "drivers/storage.h"
#include <LittleFS.h>

static const char FILE_NAME[] = "/history";
static const char NEW_NAME[] = "/history.new";
static bool mounted;

void storageBegin() {
  mounted = LittleFS.begin(true);  // formats it the first time
  if (!mounted) Serial.println("no flash storage");
}

int storageRead(void *data, int size) {
  if (!mounted || !LittleFS.exists(FILE_NAME)) return 0;
  File f = LittleFS.open(FILE_NAME, "r");
  if (!f || f.size() > (size_t)size) return 0;
  return f.read((uint8_t *)data, f.size());
}

bool storageWrite(const void *data, int size) {
  if (!mounted) return false;
  File f = LittleFS.open(NEW_NAME, "w");
  if (!f) return false;
  bool ok = f.write((const uint8_t *)data, size) == (size_t)size;
  f.close();
  return ok && LittleFS.rename(NEW_NAME, FILE_NAME);  // replaces the old one
}
