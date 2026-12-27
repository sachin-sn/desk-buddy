#pragma once
// The arithmetic of the scene faces: where the village's sun and moon are, which painting shows, and where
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
// the path leans right at the top, so the midday sun stands beside the tower and not behind its spire
inline int skyX(float p) { return 34 + (int)lroundf(p * 172.f + 30.f * sinf(p * (float)M_PI)); }
inline int skyY(float p) { return 92 - (int)lroundf(sinf(p * (float)M_PI) * 54.f); }

// which painting of the village to show
enum Phase { PHASE_SUNRISE = 0, PHASE_DAY, PHASE_SUNSET, PHASE_NIGHT };
inline int villagePhase(int hour, int min) {
  int m = hour * 60 + min;
  if (m >= 5 * 60 + 30 && m < 8 * 60) return PHASE_SUNRISE;
  if (m >= 8 * 60 && m < 17 * 60) return PHASE_DAY;
  if (m >= 17 * 60 && m < 19 * 60) return PHASE_SUNSET;
  return PHASE_NIGHT;
}
inline const char* phaseName(int hour, int min) {
  switch (villagePhase(hour, min)) {
    case PHASE_SUNRISE: return "SUNRISE";
    case PHASE_DAY:     return (hour >= 11 && hour < 14) ? "MIDDAY" : "DAY";
    case PHASE_SUNSET:  return "SUNSET";
  }
  return "NIGHT";
}

// Where the animals' hour object sits: on the same circle as the minute one (80), unless they would be on
// top of each other, then nearer the middle.
inline int hourItemRadius(float hourDeg, float minDeg) {
  float d = fabsf(fmodf(hourDeg - minDeg + 540.f, 360.f) - 180.f);
  return d < 28.f ? 50 : 80;
}

// The space faces: the hour object's orbit, stepped `inward` when it would sit under the minute one.
inline int orbitRadius(float hourDeg, float minDeg, int orbit, int inward) {
  float d = fabsf(fmodf(hourDeg - minDeg + 540.f, 360.f) - 180.f);
  return d < 24.f ? orbit - inward : orbit;
}

// degrees clockwise from 12 of a body that goes round once every `period` seconds
inline float orbitAngle(uint32_t unixSecs, uint32_t period, float phase) {
  float a = (float)(unixSecs % period) * 360.f / (float)period + phase;
  return fmodf(a, 360.f);
}

}   // namespace scene
