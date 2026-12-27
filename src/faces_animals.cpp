// Animals that tell the time with their eyes, paws, legs, arms and tails. All drawn from simple shapes.
#include "faces_common.h"
#include "faces_extra.h"

using namespace faceui;

namespace {

struct Animal {
  lv_obj_t*     obj = nullptr;
  uint8_t       face = FACE_CAT, marks = MARKS_NUMBERS;
  uint32_t      accent = 0;
  float         hourA = 300, minA = 60, secA = 0;
  int           drawnMin = -1, step = -1;      // what is on screen
  SecondTracker st;
} an;

void dialMarks(lv_draw_ctx_t* c) {
  for (int i = 0; i < 12; i++) {
    float a = (float)i * 30.f;
    if (i % 3 == 0 && an.marks != MARKS_TICKS) continue;
    dLine(c, polar(CX, CY, i % 3 ? 110 : 106, a), polar(CX, CY, 115, a), i % 3 ? 2 : 4, i ? 0x8B93A1 : an.accent);
  }
  dQuarters(c, CX, CY, an.marks == MARKS_ROMAN ? 104 : 106, an.marks, &lv_font_montserrat_14, 0xF2F4F7);
}

// a limb from a shoulder to a paw
void limb(lv_draw_ctx_t* c, Pt from, float len, float ang, int w, uint32_t fur, uint32_t paw, uint32_t edge) {
  Pt to = polar(from.x, from.y, len, ang);
  dLine(c, from, to, w + 4, edge);             // an outline, so it stands out from the body
  dLine(c, from, to, w, fur);
  dDot(c, to.x, to.y, w / 2 + 3, edge);
  dDot(c, to.x, to.y, w / 2 + 1, paw);
}

// a swinging tail: a bent line whose tip moves from side to side once every two seconds
void tail(lv_draw_ctx_t* c, Pt root, int dir, float swing, int w, uint32_t fur) {
  Pt mid = {root.x + dir * 26, root.y + 4};
  Pt tip = {mid.x + dir * 12 + (int)lroundf(swing * 14.f), mid.y - 30 + (int)lroundf(fabsf(swing) * 8.f)};
  dLine(c, root, mid, w, fur);
  dLine(c, mid, tip, w, fur);
}
float swingNow() { return sinf(an.secA / 6.f * (float)M_PI); }     // secA / 6 = seconds

void eye(lv_draw_ctx_t* c, int x, int y, int r, float look, uint32_t iris) {
  dDot(c, x, y, r, 0xFFFFFF);
  Pt p = polar(x, y, r * 0.45f, look);
  dDot(c, p.x, p.y, r * 6 / 10, iris);
  dDot(c, p.x, p.y, r * 3 / 10, 0x101010);
  dDot(c, p.x - 1, p.y - 2, 1, 0xFFFFFF);
}

void catDraw(lv_draw_ctx_t* c) {
  const uint32_t fur = 0xE8892B, dark = 0xA85A16, belly = 0xFBE3C2;
  tail(c, {146, 190}, 1, swingNow(), 11, fur);
  dEllipse(c, 120, 172, 36, 40, fur);
  dEllipse(c, 120, 182, 20, 26, belly);
  dEllipse(c, 98, 209, 14, 8, belly);  dEllipse(c, 142, 209, 14, 8, belly);
  dTri(c, {80, 92}, {78, 44}, {116, 66}, fur);   dTri(c, {160, 92}, {162, 44}, {124, 66}, fur);
  dTri(c, {86, 78}, {84, 55}, {104, 68}, 0xF3A7A0); dTri(c, {154, 78}, {156, 55}, {136, 68}, 0xF3A7A0);
  dEllipse(c, 120, 102, 48, 40, fur);
  dLine(c, {120, 64}, {120, 76}, 3, dark); dLine(c, {106, 66}, {109, 76}, 3, dark); dLine(c, {134, 66}, {131, 76}, 3, dark);
  // the yarn ball at the minute, and the eyes that follow it
  eye(c, 101, 98, 14, an.minA, 0x6BBF59);
  eye(c, 139, 98, 14, an.minA, 0x6BBF59);
  dEllipse(c, 120, 122, 16, 11, belly);
  dTri(c, {115, 114}, {125, 114}, {120, 120}, 0xD9606A);
  dLine(c, {120, 120}, {113, 127}, 2, dark); dLine(c, {120, 120}, {127, 127}, 2, dark);
  for (int s = -1; s <= 1; s += 2) {
    dLine(c, {120 + s * 18, 119}, {120 + s * 46, 114}, 1, 0xFFFFFF);
    dLine(c, {120 + s * 18, 124}, {120 + s * 45, 128}, 1, 0xFFFFFF);
  }
  Pt ball = polar(CX, CY, 88, an.minA);
  dDot(c, ball.x, ball.y, 10, an.accent);
  dLine(c, {ball.x - 7, ball.y - 3}, {ball.x + 6, ball.y + 5}, 1, 0xFFFFFF);
  dLine(c, {ball.x - 3, ball.y - 7}, {ball.x + 8, ball.y - 1}, 1, 0xFFFFFF);
  // the paw that points at the hour
  limb(c, {120, 148}, 58, an.hourA, 12, fur, belly, dark);
}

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

void dogDraw(lv_draw_ctx_t* c) {
  const uint32_t fur = 0xC9884A, dark = 0x7A4A22, belly = 0xF2DDBB;
  tail(c, {146, 186}, 1, swingNow(), 12, fur);
  dEllipse(c, 120, 164, 38, 44, fur);
  dEllipse(c, 120, 176, 22, 28, belly);
  dEllipse(c, 94, 206, 16, 9, fur);  dEllipse(c, 146, 206, 16, 9, fur);
  dEllipse(c, 82, 82, 16, 30, dark);  dEllipse(c, 158, 82, 16, 30, dark);     // ears
  dEllipse(c, 120, 80, 38, 36, fur);
  eye(c, 105, 72, 8, 180, 0x5B3A1E);  eye(c, 135, 72, 8, 180, 0x5B3A1E);
  dEllipse(c, 120, 96, 22, 17, belly);
  dEllipse(c, 120, 89, 9, 6, 0x1D1410);
  dLine(c, {120, 94}, {120, 101}, 2, dark);
  dEllipse(c, 120, 107, 6, 7, 0xE5626E);                                        // tongue
  dRect(c, 96, 118, 48, 7, an.accent, 3);                                       // collar
  // front legs: short and thick for the hour, long for the minute
  limb(c, {120, 138}, 52, an.hourA, 13, 0xE0A566, belly, dark);
  limb(c, {120, 138}, 84, an.minA, 8, 0xE0A566, belly, dark);
  dDot(c, 120, 138, 7, dark);
}

void monkeyDraw(lv_draw_ctx_t* c) {
  const uint32_t fur = 0x7B4B2A, dark = 0x472A16, skin = 0xE9C29A;
  dRect(c, 0, 22, 240, 6, 0x4C7A34, 3);                                         // the vine it hangs from
  dLine(c, {120, 28}, {120, 46}, 4, 0x4C7A34);
  // tail: swings like a pendulum below, one side each second
  float sw = swingNow();
  Pt a = {140, 176}, b = {164 + (int)lroundf(sw * 8.f), 192}, d = {150 + (int)lroundf(sw * 30.f), 214};
  dLine(c, a, b, 9, fur);  dLine(c, b, d, 9, fur);  dDot(c, d.x, d.y, 6, an.accent);
  dEllipse(c, 120, 154, 32, 36, fur);
  dEllipse(c, 120, 160, 20, 24, skin);
  dEllipse(c, 96, 190, 15, 9, skin);  dEllipse(c, 132, 192, 12, 9, skin);
  dDot(c, 80, 78, 15, fur);  dDot(c, 80, 78, 8, skin);
  dDot(c, 160, 78, 15, fur); dDot(c, 160, 78, 8, skin);
  dDot(c, 120, 80, 36, fur);
  dEllipse(c, 108, 76, 16, 15, skin); dEllipse(c, 132, 76, 16, 15, skin); dEllipse(c, 120, 98, 26, 17, skin);
  eye(c, 108, 76, 7, 180, 0x5B3A1E);  eye(c, 132, 76, 7, 180, 0x5B3A1E);
  dDot(c, 116, 92, 2, dark);  dDot(c, 124, 92, 2, dark);
  dLine(c, {108, 102}, {120, 107}, 2, dark); dLine(c, {120, 107}, {132, 102}, 2, dark);
  // arms: short for the hour, long for the minute
  limb(c, {120, 132}, 52, an.hourA, 11, 0x9A6238, skin, dark);
  limb(c, {120, 132}, 84, an.minA, 7, 0x9A6238, skin, dark);
  dDot(c, 120, 132, 6, dark);
}

void animalDraw(lv_event_t* e) {
  lv_draw_ctx_t* c = lv_event_get_draw_ctx(e);
  if (an.face == FACE_OWL) { owlDraw(c); return; }        // the owl's marks are inside its eyes
  dialMarks(c);
  if (an.face == FACE_CAT) catDraw(c);
  else if (an.face == FACE_DOG) dogDraw(c);
  else monkeyDraw(c);
}

// the part of the screen a tail can reach
void dirtyTail(lv_obj_t* o) {
  lv_area_t a;
  if (an.face == FACE_MONKEY) { a.x1 = 108; a.y1 = 164; a.x2 = 192; a.y2 = 226; }
  else { a.x1 = 138; a.y1 = 148; a.x2 = 214; a.y2 = 206; }
  lv_obj_invalidate_area(o, &a);
}

}   // namespace

void animalBuild(uint8_t face, lv_obj_t* root, const ClockView& v) {
  an = Animal();
  an.face = face;
  an.marks = v.style.marks;
  an.accent = v.accent;
  an.obj = canvasObj(root, animalDraw);
}

void animalUpdate(const ClockView& v) {
  const Snapshot& s = *v.s;
  int h = s.timeValid ? s.t.tm_hour : 10, m = s.timeValid ? s.t.tm_min : 10;
  float sec = (float)secOf(v) + (s.timeValid ? an.st.frac(secOf(v), v.nowMs) : 0.f);
  an.hourA = hourAngle(h, m, 0);
  an.minA = minuteAngle(m, 0);
  int minute = h * 60 + m;
  int step = (int)(sec * 8.f);                 // the tail moves in small steps, 8 a second
  an.secA = secondAngle((float)step / 8.f);    // drawn from the step, so a partial redraw never mixes two positions
  if (minute != an.drawnMin) {
    an.drawnMin = minute;
    an.step = step;
    lv_obj_invalidate(an.obj);
  } else if (step != an.step && an.face != FACE_OWL) {
    an.step = step;
    dirtyTail(an.obj);
  }
}
