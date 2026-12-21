#include "fat.h"

#include <string.h>

namespace fat {

namespace {

// The disk made by format(): boot sector, two copies of the FAT, the top folder, files.
const uint8_t RESERVED = 1, FATS = 2, FAT_SECTORS = 1;
const uint16_t ROOT_ENTRIES = 128;
const uint16_t ROOT = RESERVED + FATS * FAT_SECTORS;
const uint16_t DATA = ROOT + ROOT_ENTRIES * 32 / SECTOR;  // cluster 2; one sector per cluster

const uint8_t HIDDEN = 0x02, LABEL = 0x08, FOLDER = 0x10, ARCHIVE = 0x20, LONG_NAME = 0x0f;
const uint8_t LAST_LONG = 0x40, DELETED = 0xe5;
// Where the 13 characters of a long name entry are.
const uint8_t LONG_AT[13] = {1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30};

uint8_t buf[SECTOR];

void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
void put32(uint8_t *p, uint32_t v) { put16(p, (uint16_t)v); put16(p + 2, (uint16_t)(v >> 16)); }
uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
uint32_t get32(const uint8_t *p) { return get16(p) | (uint32_t)get16(p + 2) << 16; }
char lower(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }

bool sameName(const char *a, const char *b) {
  for (; *a && *b; a++, b++)
    if (lower(*a) != lower(*b)) return false;
  return *a == *b;
}

uint8_t shortSum(const uint8_t *name) {
  uint8_t sum = 0;
  for (uint8_t i = 0; i < 11; i++) sum = (uint8_t)((sum & 1 ? 0x80 : 0) + (sum >> 1) + name[i]);
  return sum;
}

void shortEntry(uint8_t *e, const char *name11, uint8_t attr, uint16_t cluster, uint32_t size) {
  memset(e, 0, 32);
  memcpy(e, name11, 11);
  e[11] = attr;
  put16(e + 16, 0x5a21);  // created and changed: 1 January 2025
  put16(e + 24, 0x5a21);
  put16(e + 26, cluster);
  put32(e + 28, size);
}

// Long name entries, then the short one. Returns the entry after them.
uint8_t *addEntry(uint8_t *e, const char *name, const char *name11, uint8_t attr, uint16_t cluster, uint32_t size) {
  const uint8_t len = (uint8_t)strlen(name), parts = (uint8_t)((len + 12) / 13);
  for (uint8_t part = parts; part > 0; part--, e += 32) {
    memset(e, 0, 32);
    e[0] = (uint8_t)(part | (part == parts ? LAST_LONG : 0));
    e[11] = LONG_NAME;
    e[13] = shortSum((const uint8_t *)name11);
    for (uint8_t i = 0; i < 13; i++) {
      const uint8_t at = (uint8_t)((part - 1) * 13 + i);
      put16(e + LONG_AT[i], at < len ? (uint8_t)name[at] : at == len ? 0 : 0xffff);
    }
  }
  shortEntry(e, name11, attr, cluster, size);
  return e + 32;
}

struct Disk {
  uint32_t fat, fats, fatSectors, root, rootSectors, data, clusterSectors, clusters;
};

bool open(ReadSector read, Disk &d) {
  read(0, buf);
  if (buf[510] != 0x55 || buf[511] != 0xaa || get16(buf + 11) != SECTOR) return false;
  const uint32_t reserved = get16(buf + 14), fatSectors = get16(buf + 22);
  const uint32_t total = get16(buf + 19);
  d.clusterSectors = buf[13];
  d.fat = reserved;
  d.fats = buf[16];
  d.fatSectors = fatSectors;
  d.root = reserved + buf[16] * fatSectors;
  d.rootSectors = (get16(buf + 17) * 32u + SECTOR - 1) / SECTOR;
  d.data = d.root + d.rootSectors;
  if (!d.clusterSectors || !reserved || !fatSectors || total > SECTORS || d.data >= total) return false;
  d.clusters = (total - d.data) / d.clusterSectors;
  return true;
}

uint16_t nextCluster(ReadSector read, const Disk &d, uint16_t cluster) {
  uint8_t pair[2];
  for (uint8_t i = 0; i < 2; i++) {  // an entry can cross a sector
    const uint32_t at = cluster + cluster / 2 + i;
    read(d.fat + at / SECTOR, buf);
    pair[i] = buf[at % SECTOR];
  }
  const uint16_t v = get16(pair);
  return cluster & 1 ? v >> 4 : v & 0xfff;
}

void setNext(ReadSector read, WriteSector write, const Disk &d, uint16_t cluster, uint16_t next) {
  const uint16_t bits = cluster & 1 ? next << 4 : next, mask = cluster & 1 ? 0xfff0 : 0x0fff;
  for (uint32_t copy = 0; copy < d.fats; copy++) {
    for (uint8_t i = 0; i < 2; i++) {
      const uint32_t at = cluster + cluster / 2 + i, sector = d.fat + copy * d.fatSectors + at / SECTOR;
      const uint8_t m = (uint8_t)(mask >> (8 * i));
      read(sector, buf);
      buf[at % SECTOR] = (uint8_t)((buf[at % SECTOR] & ~m) | ((bits >> (8 * i)) & m));
      write(sector, buf);
    }
  }
}

// Gives back a file's clusters.
void release(ReadSector read, WriteSector write, const Disk &d, uint16_t cluster) {
  for (uint32_t n = 0; n < d.clusters && cluster >= 2 && cluster < d.clusters + 2; n++) {
    const uint16_t next = nextCluster(read, d, cluster);
    setNext(read, write, d, cluster, 0);
    cluster = next;
  }
}

// Finds a file in the top folder by its long or short name. entryAt: where its entry
// is, in bytes from the start of the folder.
bool find(ReadSector read, const Disk &d, const char *name, uint16_t &cluster, uint32_t &size, uint32_t &entryAt) {
  char longName[14 * 13 + 1] = "";
  bool haveLong = false;
  for (uint32_t s = 0; s < d.rootSectors; s++) {
    read(d.root + s, buf);
    for (const uint8_t *e = buf; e < buf + SECTOR; e += 32) {
      if (e[0] == 0) return false;  // end of the folder
      if (e[0] == DELETED) {
        haveLong = false;
        continue;
      }
      if (e[11] == LONG_NAME) {
        const uint8_t part = e[0] & 0x1f;
        if (part < 1 || part > 14) continue;
        if (e[0] & LAST_LONG) {
          memset(longName, 0, sizeof(longName));
          haveLong = true;
        }
        for (uint8_t i = 0; i < 13; i++) {
          const uint16_t c = get16(e + LONG_AT[i]);
          longName[(part - 1) * 13 + i] = c == 0xffff ? 0 : c < 128 ? (char)c : '?';
        }
        continue;
      }
      char shortName[13];
      uint8_t n = 0;
      for (uint8_t i = 0; i < 11; i++) {
        if (i == 8 && e[8] != ' ') shortName[n++] = '.';
        if (e[i] != ' ') shortName[n++] = (char)e[i];
      }
      shortName[n] = 0;
      if (!(e[11] & (LABEL | FOLDER)) && (sameName(shortName, name) || (haveLong && sameName(longName, name)))) {
        cluster = get16(e + 26);
        size = get32(e + 28);
        entryAt = s * SECTOR + (uint32_t)(e - buf);
        return true;
      }
      haveLong = false;
    }
  }
  return false;
}

}  // namespace

bool isFormatted(ReadSector read) {
  Disk d;
  return open(read, d);
}

void format(WriteSector write, const char *label, const char *fileName, const char *text) {
  // Boot sector
  memset(buf, 0, SECTOR);
  memcpy(buf, "\xeb\x3c\x90MSDOS5.0", 11);
  put16(buf + 11, SECTOR);
  buf[13] = 1;  // sectors per cluster
  put16(buf + 14, RESERVED);
  buf[16] = FATS;
  put16(buf + 17, ROOT_ENTRIES);
  put16(buf + 19, SECTORS);
  buf[21] = 0xf8;  // fixed disk
  put16(buf + 22, FAT_SECTORS);
  put16(buf + 24, 1);
  put16(buf + 26, 1);
  buf[38] = 0x29;
  put32(buf + 39, 0x4d4f5253);
  memset(buf + 43, ' ', 11);
  memcpy(buf + 43, label, strlen(label));
  memcpy(buf + 54, "FAT12   ", 8);
  buf[510] = 0x55;
  buf[511] = 0xaa;
  char label11[12];
  memcpy(label11, buf + 43, 11);
  write(0, buf);

  // FAT: cluster 2 the file, 3 the .fseventsd folder, each one cluster long
  memset(buf, 0, SECTOR);
  const uint8_t used[6] = {0xf8, 0xff, 0xff, 0xff, 0xff, 0xff};
  memcpy(buf, used, sizeof(used));
  for (uint8_t i = 0; i < FATS; i++) write(RESERVED + i * FAT_SECTORS, buf);

  // Top folder
  char file11[12] = "           ";
  uint8_t at = 0;
  for (const char *c = fileName; *c; c++) {
    if (*c == '.') at = 8;
    else if (at < 11) file11[at++] = *c >= 'a' && *c <= 'z' ? *c - 'a' + 'A' : *c;
  }
  memset(buf, 0, SECTOR);
  uint8_t *e = buf;
  shortEntry(e, label11, LABEL, 0, 0);
  e = addEntry(e + 32, fileName, file11, ARCHIVE, 2, strlen(text));
  e = addEntry(e, ".metadata_never_index", "METADA~1   ", HIDDEN, 0, 0);
  e = addEntry(e, ".Trashes", "TRASHE~1   ", HIDDEN, 0, 0);
  addEntry(e, ".fseventsd", "FSEVEN~1   ", HIDDEN | FOLDER, 3, 0);
  write(ROOT, buf);
  memset(buf, 0, SECTOR);
  for (uint16_t s = ROOT + 1; s < DATA; s++) write(s, buf);

  // The file, and .fseventsd with an empty no_log
  memcpy(buf, text, strlen(text));
  write(DATA, buf);
  memset(buf, 0, SECTOR);
  shortEntry(buf, ".          ", FOLDER, 3, 0);
  shortEntry(buf + 32, "..         ", FOLDER, 0, 0);
  addEntry(buf + 64, "no_log", "NO_LOG     ", ARCHIVE, 0, 0);
  write(DATA + 1, buf);
}

int32_t readFile(ReadSector read, const char *name, char *data, uint32_t size) {
  Disk d;
  if (!open(read, d)) return BAD_DISK;
  uint16_t cluster = 0;
  uint32_t len = 0, entryAt = 0;
  if (!find(read, d, name, cluster, len, entryAt)) return NOT_FOUND;
  if (len > size) return TOO_LONG;
  for (uint32_t done = 0; done < len;) {
    if (cluster < 2 || cluster >= d.clusters + 2) return BAD_DISK;
    for (uint32_t s = 0; s < d.clusterSectors && done < len; s++) {
      read(d.data + (cluster - 2) * d.clusterSectors + s, buf);
      const uint32_t n = len - done < SECTOR ? len - done : SECTOR;
      memcpy(data + done, buf, n);
      done += n;
    }
    if (done < len) cluster = nextCluster(read, d, cluster);
  }
  return (int32_t)len;
}

bool writeFile(ReadSector read, WriteSector write, const char *name, const char *data, uint32_t len) {
  Disk d;
  uint16_t old = 0;
  uint32_t oldLen = 0, entryAt = 0;
  if (!open(read, d) || !find(read, d, name, old, oldLen, entryAt)) return false;

  const uint32_t clusterSize = d.clusterSectors * SECTOR;
  uint16_t first = 0, last = 0, cluster = 2;
  for (uint32_t done = 0; done < len; done += clusterSize) {
    while (cluster < d.clusters + 2 && nextCluster(read, d, cluster) != 0) cluster++;
    if (cluster >= d.clusters + 2) {
      release(read, write, d, first);
      return false;
    }
    for (uint32_t s = 0; s < d.clusterSectors; s++) {
      const uint32_t at = done + s * SECTOR;
      memset(buf, 0, SECTOR);
      if (at < len) memcpy(buf, data + at, len - at < SECTOR ? len - at : SECTOR);
      write(d.data + (cluster - 2) * d.clusterSectors + s, buf);
    }
    setNext(read, write, d, cluster, 0xfff);
    if (last) setNext(read, write, d, last, cluster);
    else first = cluster;
    last = cluster;
  }

  read(d.root + entryAt / SECTOR, buf);
  put16(buf + entryAt % SECTOR + 26, first);
  put32(buf + entryAt % SECTOR + 28, len);
  write(d.root + entryAt / SECTOR, buf);
  release(read, write, d, old);
  return true;
}

}  // namespace fat
