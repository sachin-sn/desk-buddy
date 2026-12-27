// The owl: each eye is a small dial, the left one for the hour and the right one for the minute.
#include "faces_common.h"
#include "faces_extra.h"

using namespace faceui;

namespace {

struct Owl {
  lv_obj_t* obj = nullptr;
  uint8_t   marks = MARKS_NUMBERS;
  uint32_t  accent = 0;
  float     hourA = 300, minA = 60;
  int       drawn = -1;
} an;

void owlDraw(lv_draw_ctx_t* c) {
  const uint32_t body = 0x8A5A36, dark = 0x5E3B22, chest = 0xD9B98C;
  dRect(c, 36, 204, 168, 8, 0x6B4A2B, 4);                               // the branch
  dTri(c, {48, 84}, {50, 22}, {100, 56}, dark);  dTri(c, {192, 84}, {190, 22}, {140, 56}, dark);
  dEllipse(c, 120, 126, 84, 82, body);
  dEllipse(c, 46, 148, 18, 42, dark);  dEllipse(c, 194, 148, 18, 42, dark);
  dEllipse(c, 120, 170, 40, 34, chest);
  for (int r = 0; r < 3; r++)
    for (int i = -2 + (r & 1); i <= 2; i++) dLine(c, {120 + i * 14 - 4, 158 + r * 11}, {120 + i * 14, 162 + r * 11}, 2, dark);
  for (int s = -1; s <= 1; s += 2) {                                    // each eye is a little dial
    int x = 120 + s * 40;
    bool left = s < 0;
    dDot(c, x, 100, 39, dark);
    dDot(c, x, 100, 35, 0xFFF6DD);
    for (int i = 0; i < 12; i++) {
      if (i % 3 == 0 && an.marks != MARKS_TICKS) continue;
      dLine(c, polar(x, 100, 29, i * 30.f), polar(x, 100, 33, i * 30.f), i % 3 ? 1 : 3, 0x3A2A1A);
    }
    dQuarters(c, x, 100, an.marks == MARKS_ROMAN ? 25 : 26, an.marks, &lv_font_montserrat_14, 0x3A2A1A);
    float a = left ? an.hourA : an.minA;
    Pt p = polar(x, 100, left ? 17 : 21, a);
    dDot(c, x, 100, 8, 0xF2A21B);                 // iris and pupil, with the pointer over them
    dDot(c, x, 100, 5, 0x101010);
    dLine(c, {x, 100}, p, left ? 6 : 4, 0x1A120A);
    dDot(c, p.x, p.y, left ? 5 : 4, an.accent);
    dDot(c, x, 100, 2, 0xFFFFFF);
  }
  dTri(c, {108, 130}, {132, 130}, {120, 152}, 0xF2A21B);
  dEllipse(c, 98, 206, 12, 7, 0xF2A21B);  dEllipse(c, 142, 206, 12, 7, 0xF2A21B);
}

void owlEvent(lv_event_t* e) { owlDraw(lv_event_get_draw_ctx(e)); }

}   // namespace

void owlBuild(lv_obj_t* root, const ClockView& v) {
  an = Owl();
  an.marks = v.style.marks;
  an.accent = v.accent;
  an.obj = canvasObj(root, owlEvent);
}

void owlUpdate(const ClockView& v) {
  const Snapshot& s = *v.s;
  int h = s.timeValid ? s.t.tm_hour : 10, m = s.timeValid ? s.t.tm_min : 10;
  if (h * 60 + m == an.drawn) return;
  an.drawn = h * 60 + m;
  an.hourA = hourAngle(h, m, 0);
  an.minA = minuteAngle(m, 0);
  lv_obj_invalidate(an.obj);
}
