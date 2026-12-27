#pragma once
// The pictures built into the firmware (art_data.cpp) and how they are unpacked into a 240x240 RGB565 buffer.
// Also the village's sun and moon. Pure (no Arduino, no LVGL) so it is unit-tested on a PC.
#include <math.h>
#include <stddef.h>
#include <stdint.h>

struct Art {
  uint16_t        w, h;
  const uint16_t* pal;       // RGB565
  uint16_t        ncol;
  const uint8_t*  data;      // run-length coded palette indexes, row by row
  uint32_t        len;
};

namespace art {

const int SCREEN = 240;

// Unpacks `a` with its top left corner at (x0, y0), clipped to the screen. With `seeThrough`, index 0 is left
// alone. Returns false if the data does not describe exactly w*h pixels.
//   control byte c < 128: c+1 indexes follow;  c >= 128: the next index repeats c-126 times
inline bool blit(uint16_t* buf, const Art& a, int x0, int y0, bool seeThrough) {
  const uint32_t total = (uint32_t)a.w * a.h;
  uint32_t n = 0, i = 0;
  while (i < a.len) {
    uint8_t c = a.data[i++];
    bool run = c >= 128;
    uint32_t count = run ? (uint32_t)c - 126 : (uint32_t)c + 1;
    if (n + count > total || i + (run ? 1 : count) > a.len) return false;
    for (uint32_t k = 0; k < count; k++, n++) {
      uint8_t idx = a.data[run ? i : i + k];
      if (idx >= a.ncol) return false;
      if (seeThrough && idx == 0) continue;
      int x = x0 + (int)(n % a.w), y = y0 + (int)(n / a.w);
      if (x >= 0 && x < SCREEN && y >= 0 && y < SCREEN) buf[y * SCREEN + x] = a.pal[idx];
    }
    i += run ? 1 : count;
  }
  return n == total;
}

inline bool blitCentred(uint16_t* buf, const Art& a, int cx, int cy) { return blit(buf, a, cx - a.w / 2, cy - a.h / 2, true); }

inline void fill(uint16_t* buf, uint16_t c) {
  for (int i = 0; i < SCREEN * SCREEN; i++) buf[i] = c;
}

inline uint16_t blend565(uint16_t under, uint16_t over, float t) {
  if (t <= 0.f) return under;
  if (t >= 1.f) return over;
  int ur = under >> 11, ug = (under >> 5) & 63, ub = under & 31;
  int orr = over >> 11, og = (over >> 5) & 63, ob = over & 31;
  int r = (int)lroundf(ur + (orr - ur) * t), g = (int)lroundf(ug + (og - ug) * t), b = (int)lroundf(ub + (ob - ub) * t);
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// The sun (with its glow) or a crescent moon at (cx, cy), only where `sky` (one bit per pixel, 30 bytes a row)
// says there is sky, so it passes behind the hills and the tower.
inline void skyBody(uint16_t* buf, const uint8_t* sky, int cx, int cy, bool sun) {
  const int R = sun ? 9 : 10, G = sun ? 24 : 18;       // disc and glow radius
  for (int y = cy - G; y <= cy + G; y++) {
    for (int x = cx - G; x <= cx + G; x++) {
      if (x < 0 || x >= SCREEN || y < 0 || y >= SCREEN) continue;
      if (!(sky[y * 30 + x / 8] & (1 << (x % 8)))) continue;
      float d = sqrtf((float)((x - cx) * (x - cx) + (y - cy) * (y - cy)));
      uint16_t& p = buf[y * SCREEN + x];
      if (d < G) {
        float fade = 1.f - d / G;
        p = blend565(p, sun ? 0xFF50 : 0xCE9F, fade * fade * (sun ? 0.95f : 0.55f));
      }
      float disc = R + 0.5f - d;                         // soft edge
      if (!sun) {                                        // bite a second circle out of the moon
        float e = sqrtf((float)((x - cx + 6) * (x - cx + 6) + (y - cy + 4) * (y - cy + 4)));
        float bite = e - (R - 1) + 0.5f;
        disc = disc < bite ? disc : bite;
      }
      p = blend565(p, sun ? 0xFFD8 : 0xF7BD, disc);
    }
  }
}

}   // namespace art
