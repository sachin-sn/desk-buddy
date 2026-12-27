// A village with a clock tower. The sun crosses the sky from left to right from 6 to 18, then the moon does the
// same from 18 to 6; the sky follows, and the windows light up at night.
#include "faces_common.h"
#include "faces_extra.h"
#include "scene.h"

using namespace faceui;

namespace {

const int TCX = 120, TCY = 116;              // the tower's clock

struct Village {
  lv_obj_t* obj = nullptr;
  FaceStyle style = {0, 0, 0};
  uint32_t  accent = 0;
  int       hour = 10, min = 10;
  int       drawn = -1;                      // minute of the day that is on screen
} vg;

void house(lv_draw_ctx_t* c, int x, int y, int w, int h, uint32_t wall, uint32_t roof, bool lit) {
  dRect(c, x, y, w, h, wall);
  dTri(c, {x - 4, y}, {x + w / 2, y - w / 2}, {x + w + 4, y}, roof);
  uint32_t glass = lit ? 0xFFD66B : 0x3A4A5C;
  dRect(c, x + 5, y + 6, 7, 8, glass);
  dRect(c, x + w - 12, y + 6, 7, 8, glass);
  dRect(c, x + w / 2 - 4, y + h - 12, 8, 12, 0x4A2E1C);
}

void tree(lv_draw_ctx_t* c, int x, int y, bool day) {
  dRect(c, x - 2, y, 5, 14, 0x5B3A22);
  dDot(c, x, y - 6, 11, day ? 0x2F8F45 : 0x17462A);
  dDot(c, x - 6, y + 1, 7, day ? 0x37A050 : 0x1B5231);
  dDot(c, x + 6, y + 1, 7, day ? 0x37A050 : 0x1B5231);
}

void villageDraw(lv_event_t* e) {
  lv_draw_ctx_t* c = lv_event_get_draw_ctx(e);
  bool day = scene::isDay(vg.hour);
  float p = scene::skyProgress(vg.hour, vg.min);
  scene::Sky sky = scene::skyColors(vg.hour, vg.min);
  for (int y = 0; y < 180; y += 6) dRect(c, 0, y, 240, 6, scene::mix(sky.top, sky.low, (float)y / 174.f));

  if (!day) {
    const Pt stars[] = {{40, 62}, {66, 34}, {96, 20}, {150, 18}, {180, 40}, {206, 74}, {30, 96}, {170, 70}, {74, 68}, {214, 110}};
    for (const Pt& s : stars) dDot(c, s.x, s.y, 1, 0xDDE3F5);
  }
  int bx = scene::skyX(p), by = scene::skyY(p);
  if (day) {
    for (int i = 0; i < 8; i++) dLine(c, polar(bx, by, 15, i * 45.f), polar(bx, by, 20, i * 45.f), 2, 0xFFD23F);
    dDot(c, bx, by, 12, 0xFFD23F);
  } else {
    dDot(c, bx, by, 12, 0xEDEFF7);
    dDot(c, bx + 6, by - 4, 10, scene::mix(sky.top, sky.low, (float)by / 174.f));      // the crescent's shadow
  }

  // hills and ground
  dEllipse(c, 40, 196, 92, 42, day ? 0x4E9E58 : 0x16392C);
  dEllipse(c, 206, 198, 96, 40, day ? 0x5CAF62 : 0x1B4232);
  dRect(c, 0, 188, 240, 52, day ? 0x3E8A47 : 0x12301F);
  dTri(c, {112, 190}, {128, 190}, {150, 240}, day ? 0xC9A56A : 0x4B4438);              // the path to the tower
  dTri(c, {112, 190}, {150, 240}, {90, 240}, day ? 0xC9A56A : 0x4B4438);

  house(c, 30, 170, 34, 28, day ? 0xE9C9A0 : 0x6B5A49, day ? 0xB6473A : 0x5A2620, !day);
  house(c, 68, 182, 26, 22, day ? 0xD9E4EA : 0x56606A, day ? 0x3F6FA8 : 0x1F3553, !day);
  house(c, 174, 176, 32, 26, day ? 0xF0DFA8 : 0x6B6248, day ? 0x8A4FA0 : 0x412650, !day);
  tree(c, 22, 186, day);
  tree(c, 218, 186, day);
  tree(c, 160, 196, day);

  // clock tower
  uint32_t stone = day ? 0xC9B49A : 0x6E6458, roof = day ? 0x9C3D32 : 0x55231E;
  dRect(c, TCX - 30, 84, 60, 108, stone);
  dTri(c, {TCX - 38, 86}, {TCX, 52}, {TCX + 38, 86}, roof);
  dLine(c, {TCX, 52}, {TCX, 44}, 2, roof);
  dRect(c, TCX - 8, 172, 16, 20, 0x4A2E1C, 6);
  dRect(c, TCX - 4, 154, 8, 10, day ? 0x3A4A5C : 0xFFD66B);

  if (vg.style.style == STYLE_DIGITAL) {
    dRect(c, TCX - 46, TCY - 18, 92, 36, 0x1D232B, 8);
    char t[8];
    snprintf(t, sizeof t, "%02d:%02d", vg.hour, vg.min);
    dText(c, TCX, TCY, t, digitFont(vg.style.font, false), 0xFFFFFF);
    return;
  }
  dDot(c, TCX, TCY, 31, vg.accent);
  dDot(c, TCX, TCY, 28, 0xF7F1E1);
  for (int i = 0; i < 12; i++) {
    if (i % 3 == 0 && vg.style.marks != MARKS_TICKS) continue;
    dLine(c, polar(TCX, TCY, i % 3 ? 24 : 21, i * 30.f), polar(TCX, TCY, 26, i * 30.f), i % 3 ? 1 : 3, 0x3A3128);
  }
  dQuarters(c, TCX, TCY, 19, vg.style.marks, &lv_font_montserrat_14, 0x3A3128);
  float ha = hourAngle(vg.hour, vg.min, 0), ma = minuteAngle(vg.min, 0);
  dLine(c, {TCX, TCY}, polar(TCX, TCY, 14, ha), 4, 0x1D1A16);
  dLine(c, {TCX, TCY}, polar(TCX, TCY, 24, ma), 2, 0x1D1A16);
  dDot(c, TCX, TCY, 3, 0xB6473A);
}

}   // namespace

void villageBuild(lv_obj_t* root, const ClockView& v) {
  vg = Village();
  vg.style = v.style;
  vg.accent = v.accent;
  vg.obj = canvasObj(root, villageDraw);
}

void villageUpdate(const ClockView& v) {
  const Snapshot& s = *v.s;
  vg.hour = s.timeValid ? s.t.tm_hour : 10;
  vg.min = s.timeValid ? s.t.tm_min : 10;
  int key = vg.hour * 60 + vg.min;
  if (key != vg.drawn) {                      // nothing else moves, so redraw only when the minute changes
    vg.drawn = key;
    lv_obj_invalidate(vg.obj);
  }
}
