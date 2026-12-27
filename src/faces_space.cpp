// Solar system and single planets. Three bodies tell the time, the same way on every face: the big one is the
// hour, the middle one the minute, the small accent-coloured one the second.
#include "faces_common.h"
#include "faces_extra.h"
#include "scene.h"

using namespace faceui;

namespace {

struct Body {                       // something on a circular orbit round the middle of the screen
  float    orbit = 0, ang = -1000.f;
  int      r = 3;
  uint32_t color = 0xFFFFFF;
  Pt at() const { return polar(CX, CY, orbit, ang); }
  void set(lv_obj_t* o, float a, float eps) {
    if (ang > -999.f && fabsf(a - ang) < eps) return;
    int pad = r * 2 + 3;            // room for a ring or a detail round the body
    if (ang > -999.f) dirtyDot(o, at().x, at().y, pad);
    ang = a;
    dirtyDot(o, at().x, at().y, pad);
  }
};

struct Space {
  lv_obj_t*     obj = nullptr;
  uint8_t       face = FACE_SOLAR, marks = MARKS_TICKS;
  uint32_t      accent = 0;
  Body          hour, min, sec, extra[5];
  float         spokeH = -1, spokeM = -1;
  SecondTracker st;
} sp;

const Pt STARS[] = {{52, 50}, {184, 40}, {204, 92}, {36, 108}, {44, 176}, {196, 172}, {120, 22}, {86, 214},
                    {160, 210}, {216, 134}, {24, 140}, {150, 30}, {78, 34}, {200, 62}};

void marksDraw(lv_draw_ctx_t* c) {
  for (int i = 0; i < 12; i++) {
    float a = (float)i * 30.f;
    if (i % 3 == 0 && sp.marks != MARKS_TICKS) continue;
    dLine(c, polar(CX, CY, i % 3 ? 113 : 110, a), polar(CX, CY, 117, a), i % 3 ? 1 : 3, i ? 0x6B737D : sp.accent);
  }
  dQuarters(c, CX, CY, sp.marks == MARKS_ROMAN ? 108 : 110, sp.marks, &lv_font_montserrat_14, 0xC9CDD3);
}

void ringDraw(lv_draw_ctx_t* c, int r, uint32_t rgb) {
  lv_draw_arc_dsc_t d;
  lv_draw_arc_dsc_init(&d);
  d.color = lv_color_hex(rgb);
  d.width = 1;
  lv_point_t p; p.x = CX; p.y = CY;
  lv_draw_arc(c, &d, &p, r, 0, 360);
}

// bands of a gas giant, one line per row
void banded(lv_draw_ctx_t* c, int r, const uint32_t* col, int n) {
  for (int y = -r; y <= r; y++) {
    int half = (int)lroundf(sqrtf((float)(r * r - y * y)));
    int band = (y + r) * n / (2 * r + 1);
    dRect(c, CX - half, CY + y, 2 * half + 1, 1, col[band]);
  }
}

void saturnRing(lv_draw_ctx_t* c, bool front) {
  const float tilt = -0.28f;                       // radians
  const int rx[3] = {58, 64, 70};
  const uint32_t col[3] = {0xBFA77A, 0xE8D6A8, 0x8F7C59};
  for (int k = 0; k < 3; k++) {
    Pt prev = {0, 0};
    for (int i = 0; i <= 24; i++) {                // the back half is above the planet, the front half below
      float a = ((front ? 0.f : (float)M_PI) + (float)M_PI * (float)i / 24.f);
      float x = cosf(a) * rx[k], y = sinf(a) * rx[k] * 0.3f;
      Pt p = {CX + (int)lroundf(x * cosf(tilt) - y * sinf(tilt)), CY + (int)lroundf(x * sinf(tilt) + y * cosf(tilt))};
      if (i) dLine(c, prev, p, k == 1 ? 5 : 3, col[k]);
      prev = p;
    }
  }
}

void planetDraw(lv_draw_ctx_t* c) {
  switch (sp.face) {
    case FACE_EARTH:
      dDot(c, CX, CY, 56, 0x6FB7FF);               // atmosphere
      dDot(c, CX, CY, 53, 0x1C5FB8);
      dEllipse(c, 98, 100, 20, 14, 0x3FA34D);  dEllipse(c, 106, 116, 9, 14, 0x3FA34D);   // the Americas, roughly
      dEllipse(c, 108, 140, 12, 18, 0x4DAE55);
      dEllipse(c, 148, 108, 17, 12, 0x5AA84A); dEllipse(c, 150, 132, 13, 16, 0x8DA44C);  // Europe and Africa
      dEllipse(c, 120, 73, 24, 5, 0xF2F6FA);   dEllipse(c, 124, 168, 18, 4, 0xF2F6FA);   // the poles
      break;
    case FACE_MOON:
      dDot(c, CX, CY, 56, 0xB9BCC2);
      dEllipse(c, 104, 102, 17, 14, 0x90949C); dEllipse(c, 138, 96, 11, 10, 0x989CA4);    // the seas
      dEllipse(c, 132, 142, 16, 12, 0x90949C);
      for (int i = 0; i < 7; i++) {
        const int cr[7][3] = {{92, 130, 7}, {150, 118, 6}, {112, 156, 5}, {122, 80, 4}, {160, 140, 3}, {84, 108, 3}, {118, 124, 4}};
        dDot(c, cr[i][0], cr[i][1], cr[i][2], 0xD6D9DE);
        dDot(c, cr[i][0] + 1, cr[i][1] + 1, cr[i][2] - 2, 0x83878F);
      }
      break;
    case FACE_MARS:
      dDot(c, CX, CY, 54, 0xC1502E);
      dEllipse(c, 104, 112, 24, 11, 0x99391F); dEllipse(c, 142, 130, 19, 9, 0x99391F);
      dEllipse(c, 114, 146, 14, 8, 0xA9431F);  dEllipse(c, 140, 94, 13, 8, 0xD87046);
      dEllipse(c, 122, 70, 20, 5, 0xF4EDE8);       // polar cap
      dDot(c, 98, 136, 6, 0x8A3018); dDot(c, 98, 136, 3, 0xC1502E);
      break;
    case FACE_JUPITER: {
      const uint32_t col[11] = {0x8C6A52, 0xC9A57E, 0xEAD9BC, 0xB0744E, 0xF1E3C8, 0xD8B48C, 0xF1E3C8, 0xA9683F, 0xE3CBA6, 0xBE9670, 0x7F604C};
      banded(c, 57, col, 11);
      dEllipse(c, 138, 141, 14, 8, 0xB4462B);      // the red spot
      dEllipse(c, 138, 141, 9, 5, 0xD26A45);
      break;
    }
    case FACE_SATURN: {
      const uint32_t col[7] = {0x9C855C, 0xD9C08B, 0xEFDDAE, 0xC7A873, 0xEFDDAE, 0xD2B47F, 0x8F7852};
      saturnRing(c, false);
      banded(c, 40, col, 7);
      saturnRing(c, true);
      break;
    }
  }
}

void sunDraw(lv_draw_ctx_t* c) {
  const int orbit[8] = {24, 35, 47, 58, 70, 82, 92, 101};
  for (int i = 0; i < 8; i++) ringDraw(c, orbit[i], 0x222B38);
  dDot(c, CX, CY, 14, 0x8A4B00);
  dDot(c, CX, CY, 12, 0xFFB020);
  dDot(c, CX, CY, 8, 0xFFE27A);
}

void spaceDraw(lv_event_t* e) {
  lv_draw_ctx_t* c = lv_event_get_draw_ctx(e);
  for (const Pt& s : STARS) dDot(c, s.x, s.y, 0, 0x8B93A1);
  marksDraw(c);
  if (sp.face == FACE_SOLAR) sunDraw(c); else planetDraw(c);
  if (sp.hour.ang < -999.f) return;
  if (sp.face == FACE_SOLAR) {
    // faint spokes to the hour and minute planets, so they read like hands
    dLine(c, polar(CX, CY, 16, sp.hour.ang), polar(CX, CY, sp.hour.orbit - sp.hour.r - 2, sp.hour.ang), 2, 0x56616F);
    dLine(c, polar(CX, CY, 16, sp.min.ang), polar(CX, CY, sp.min.orbit - sp.min.r - 1, sp.min.ang), 1, 0x56616F);
    const uint32_t extra[5] = {0xD1603D, 0xD9B38C, 0xE3CC92, 0x8FD6DC, 0x4F6FD8};
    for (int i = 0; i < 5; i++) {
      if (sp.extra[i].ang < -999.f) continue;
      Pt p = sp.extra[i].at();
      dDot(c, p.x, p.y, sp.extra[i].r, extra[i]);
      if (i == 2) dLine(c, {p.x - 8, p.y + 2}, {p.x + 8, p.y - 2}, 1, 0xC9B47E);          // Saturn's ring
    }
  }
  const Body* b[3] = {&sp.hour, &sp.min, &sp.sec};
  for (int i = 0; i < 3; i++) {
    Pt p = b[i]->at();
    dDot(c, p.x, p.y, b[i]->r, b[i]->color);
  }
  if (sp.face == FACE_SOLAR) {                       // a touch of land on the Earth
    Pt p = sp.hour.at();
    dDot(c, p.x - 2, p.y - 1, 2, 0x4DAE55);
  } else if (sp.face == FACE_EARTH || sp.face == FACE_MOON) {
    Pt p = sp.hour.at();
    dDot(c, p.x - 2, p.y - 2, 2, sp.face == FACE_EARTH ? 0x9A9DA3 : 0x8C8F96);
    Pt m = sp.min.at();                              // the station's solar panels, or the lander's legs
    dLine(c, {m.x - 8, m.y}, {m.x + 8, m.y}, 2, 0x6FB7FF);
  }
}

void body(Body& b, float orbit, int r, uint32_t color) { b.orbit = orbit; b.r = r; b.color = color; }

}   // namespace

void spaceBuild(uint8_t face, lv_obj_t* root, const ClockView& v) {
  sp = Space();
  sp.face = face;
  sp.marks = v.style.marks;
  sp.accent = v.accent;
  switch (face) {
    case FACE_SOLAR:                                 // Earth: hour. Venus: minute. Mercury: second.
      body(sp.hour, 47, 7, 0x2E7BE0); body(sp.min, 35, 5, 0xE8B46A); body(sp.sec, 24, 3, v.accent);
      body(sp.extra[0], 58, 4, 0); body(sp.extra[1], 70, 8, 0); body(sp.extra[2], 82, 6, 0);
      body(sp.extra[3], 92, 5, 0); body(sp.extra[4], 101, 5, 0);
      break;
    case FACE_EARTH:   body(sp.hour, 72, 9, 0xC8CBD1); body(sp.min, 87, 4, 0xF2F4F7); break;
    case FACE_MOON:    body(sp.hour, 72, 8, 0xD6D9DE); body(sp.min, 87, 4, 0xFFC857); break;
    case FACE_MARS:    body(sp.hour, 72, 8, 0xA8978A); body(sp.min, 87, 5, 0xD9C6B4); break;
    case FACE_JUPITER: body(sp.hour, 74, 8, 0x9C9388); body(sp.min, 89, 5, 0xF2D35C); break;
    case FACE_SATURN:  body(sp.hour, 82, 8, 0xD89A4A); body(sp.min, 94, 5, 0xEAF6FF); break;
  }
  if (face != FACE_SOLAR) body(sp.sec, 100, 3, v.accent);
  sp.obj = canvasObj(root, spaceDraw);
}

void spaceUpdate(const ClockView& v) {
  const Snapshot& s = *v.s;
  int h = s.timeValid ? s.t.tm_hour : 10, m = s.timeValid ? s.t.tm_min : 10;
  float sec = (float)secOf(v) + (s.timeValid ? sp.st.frac(secOf(v), v.nowMs) : 0.f);
  sp.hour.set(sp.obj, hourAngle(h, m, sec), 0.4f);
  sp.min.set(sp.obj, minuteAngle(m, sec), 0.5f);
  sp.sec.set(sp.obj, secondAngle(sec), 0.8f);
  if (sp.face == FACE_SOLAR) {
    // the spokes move with their planets: redraw everything inside the Earth's orbit when they do
    if (sp.spokeH != sp.hour.ang || sp.spokeM != sp.min.ang) {
      lv_area_t a;
      a.x1 = CX - 56; a.y1 = CY - 56; a.x2 = CX + 56; a.y2 = CY + 56;
      lv_obj_invalidate_area(sp.obj, &a);
      sp.spokeH = sp.hour.ang; sp.spokeM = sp.min.ang;
    }
    const uint32_t period[5] = {95, 170, 260, 380, 520};
    const float phase[5] = {40, 150, 250, 320, 200};
    for (int i = 0; i < 5; i++) sp.extra[i].set(sp.obj, scene::orbitAngle(s.now, period[i], phase[i]), 1.0f);
  }
}
