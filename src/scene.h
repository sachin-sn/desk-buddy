#pragma once
// The arithmetic of the scene faces: where the village's sun and moon are, what colour the sky is, and where
// the planets that are only there for looks have got to. Pure (no Arduino, no LVGL) so it is unit-tested.
#include <math.h>
#include <stdint.h>

namespace scene {

const int DAY_FROM = 6, DAY_TO = 18;          // the village's own day: not the real sunrise and sunset

inline bool isDay(int hour) { return hour >= DAY_FROM && hour < DAY_TO; }

// How far the sun (by day) or the moon (by night) is across the sky: 0 rising on the left, 1 setting on the right.
inline float skyProgress(int hour, int min) {
  int mins = hour * 60 + min - DAY_FROM * 60;
  if (mins < 0) mins += 24 * 60;
  const int half = (DAY_TO - DAY_FROM) * 60;
  return (float)(mins % half) / (float)half;
}
inline int skyX(float p) { return 24 + (int)lroundf(p * 192.f); }
inline int skyY(float p) { return 140 - (int)lroundf(sinf(p * (float)M_PI) * 108.f); }

inline uint32_t mix(uint32_t a, uint32_t b, float t) {
  if (t <= 0.f) return a;
  if (t >= 1.f) return b;
  uint32_t out = 0;
  for (int s = 0; s <= 16; s += 8) {
    float x = (float)((a >> s) & 255), y = (float)((b >> s) & 255);
    out |= (uint32_t)lroundf(x + (y - x) * t) << s;
  }
  return out;
}

struct Sky { uint32_t top, low; };

// night -> dawn (around 6) -> day -> dusk (around 18) -> night
inline Sky skyColors(int hour, int min) {
  const Sky night = {0x050A1F, 0x17244A}, dawn = {0x4A4E8C, 0xF29B5B}, day = {0x3F8FE0, 0xA8D8F5};
  float h = (float)hour + (float)min / 60.f;
  struct Key { float h; Sky s; };
  const Key k[] = {{0, night}, {4.75f, night}, {6, dawn}, {7.5f, day}, {16.5f, day}, {18, dawn}, {19.25f, night}, {24, night}};
  for (int i = 1; i < 8; i++) {
    if (h <= k[i].h) {
      float t = (h - k[i - 1].h) / (k[i].h - k[i - 1].h);
      Sky r = {mix(k[i - 1].s.top, k[i].s.top, t), mix(k[i - 1].s.low, k[i].s.low, t)};
      return r;
    }
  }
  return night;
}

// degrees clockwise from 12 of a body that goes round once every `period` seconds
inline float orbitAngle(uint32_t unixSecs, uint32_t period, float phase) {
  float a = (float)(unixSecs % period) * 360.f / (float)period + phase;
  return fmodf(a, 360.f);
}

}   // namespace scene
