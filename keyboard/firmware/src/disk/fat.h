// Just enough FAT12 for the config disk: format it, and read a file from its top
// folder, or replace its contents. Works on 512-byte sectors through two
// functions, so it is tested on the host.

#pragma once
#include <stdint.h>

namespace fat {

static const uint16_t SECTOR = 512;
static const uint32_t SECTORS = 256;  // 128 KB

typedef void (*ReadSector)(uint32_t sector, uint8_t *data);
typedef void (*WriteSector)(uint32_t sector, const uint8_t *data);

// Whether there is a disk to use at all (made here or by a computer).
bool isFormatted(ReadSector read);
// A new disk with one text file (up to 512 bytes), and the hidden files that keep
// macOS from indexing and logging on it.
void format(WriteSector write, const char *label, const char *fileName, const char *text);
// Reads a file, ignoring case in its name. Returns its length, or NOT_FOUND,
// TOO_LONG (more than size) or BAD_DISK.
static const int32_t NOT_FOUND = -1;
static const int32_t TOO_LONG = -2;
static const int32_t BAD_DISK = -3;
int32_t readFile(ReadSector read, const char *name, char *data, uint32_t size);
// Replaces the contents of a file that exists. The old ones stay until the new ones
// are on the disk. The computer must not have the disk mounted. False if there is no
// such file or no room.
bool writeFile(ReadSector read, WriteSector write, const char *name, const char *data, uint32_t len);

}  // namespace fat
