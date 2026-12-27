#pragma once
// Is this the start of a web pages image (littlefs.bin)? Writing anything else over the file area would wipe
// the web editor, so the upload checks before it touches flash. Pure, so it is unit-tested on a PC.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// a littlefs image has its name at byte 8 of the first block
inline bool looksLikeFsImage(const uint8_t* p, size_t n) { return p && n >= 16 && !memcmp(p + 8, "littlefs", 8); }
