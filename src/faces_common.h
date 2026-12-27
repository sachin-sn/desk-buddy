#pragma once
// Helpers shared by the clock faces (faces*.cpp): text, drawing inside a draw callback, partial redraws, hands.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "facegeom.h"
#include "faceids.h"
#include "ui_internal.h"

LV_FONT_DECLARE(font_stencil_big) LV_FONT_DECLARE(font_stencil_small)
LV_FONT_DECLARE(font_bubble_big)  LV_FONT_DECLARE(font_bubble_small)
LV_FONT_DECLARE(font_hand_big)    LV_FONT_DECLARE(font_hand_small)
LV_FONT_DECLARE(font_pixel_big)   LV_FONT_DECLARE(font_pixel_small)

namespace faceui {

using namespace facegeom;

const int CX = 120, CY = 120;

// ------------------------------------------------------------------ small helpers
// A label that is only touched when its text changes (lv_label_set_text always invalidates).
struct Txt {
  lv_obj_t* obj = nullptr;
  char      cache[48] = "";
  void set(const char* t) {
    if (!obj) return;
    if (strlen(t) < sizeof cache && strcmp(cache, t) == 0) return;
    strlcpy(cache, t, sizeof cache);
    lv_label_set_text(obj, t);
  }
  void color(uint32_t rgb) { if (obj) lv_obj_set_style_text_color(obj, lv_color_hex(rgb), 0); }
};

inline lv_obj_t* plain(lv_obj_t* parent, int w, int h) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_set_size(o, w, h);
  lv_obj_set_pos(o, 0, 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_radius(o, 0, 0);
  lv_obj_set_style_pad_all(o, 0, 0);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
  return o;
}

// fixed width + centred text: the label never needs re-aligning when its text changes
inline Txt makeText(lv_obj_t* parent, const lv_font_t* f, uint32_t color, int width, int dy) {
  Txt t;
  t.obj = newLabel(parent, f, color);
  lv_label_set_long_mode(t.obj, LV_LABEL_LONG_DOT);
  lv_obj_set_size(t.obj, width, lv_font_get_line_height(f));       // one line: longer text ends in "..." instead of wrapping
  lv_obj_align(t.obj, LV_ALIGN_CENTER, 0, dy);
  return t;
}

struct Lines {                       // what every face shows besides the time
  char time[8], date[20], wx[40], wxShort[12], dateShort[12];
  uint32_t wxColor;
};

inline void makeLines(const ClockView& v, Lines& l) {
  const Snapshot& s = *v.s;
  if (s.timeValid) strftime(l.time, sizeof l.time, "%H:%M", &s.t); else snprintf(l.time, sizeof l.time, "--:--");
  if (s.timeValid) strftime(l.date, sizeof l.date, "%a %d %b", &s.t); else snprintf(l.date, sizeof l.date, "waiting for time");
  if (s.timeValid) strftime(l.dateShort, sizeof l.dateShort, "%a %d", &s.t); else l.dateShort[0] = 0;
  l.wx[0] = 0;
  l.wxShort[0] = 0;
  l.wxColor = 0x9AA0A6;
  if (s.timeValid && weatherFresh(s.wx, s.now)) {      // "28°C Partly cloudy", coloured to hint at the weather
    snprintf(l.wx, sizeof l.wx, "%d" WX_DEG "%c %s", (int)s.wx.temp, s.wx.unit, weatherWords(s.wx.code, s.wx.isDay));
    snprintf(l.wxShort, sizeof l.wxShort, "%d" WX_DEG "%c", (int)s.wx.temp, s.wx.unit);
    l.wxColor = weatherColor(s.wx.code, s.wx.isDay);
  }
}

inline int secOf(const ClockView& v) { return v.s->timeValid ? v.s->t.tm_sec : 0; }

// ---- drawing inside a draw callback
inline void dLine(lv_draw_ctx_t* c, Pt a, Pt b, int w, uint32_t rgb) {
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.color = lv_color_hex(rgb);
  d.opa = LV_OPA_COVER;
  d.width = w;
  d.round_start = 1;
  d.round_end = 1;
  lv_point_t p1, p2;
  p1.x = a.x; p1.y = a.y; p2.x = b.x; p2.y = b.y;
  lv_draw_line(c, &d, &p1, &p2);
}

inline void dDot(lv_draw_ctx_t* c, int cx, int cy, int r, uint32_t rgb) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = lv_color_hex(rgb);
  d.bg_opa = LV_OPA_COVER;
  d.border_width = 0;
  d.radius = LV_RADIUS_CIRCLE;
  lv_area_t a;
  a.x1 = cx - r; a.y1 = cy - r; a.x2 = cx + r; a.y2 = cy + r;
  lv_draw_rect(c, &d, &a);
}

inline void dirtySeg(lv_obj_t* o, Pt a, Pt b, int pad) {
  lv_area_t r;
  r.x1 = (a.x < b.x ? a.x : b.x) - pad; r.y1 = (a.y < b.y ? a.y : b.y) - pad;
  r.x2 = (a.x > b.x ? a.x : b.x) + pad; r.y2 = (a.y > b.y ? a.y : b.y) + pad;
  lv_obj_invalidate_area(o, &r);
}

inline void dirtyDot(lv_obj_t* o, int cx, int cy, int r) {
  lv_area_t a;
  a.x1 = cx - r - 1; a.y1 = cy - r - 1; a.x2 = cx + r + 1; a.y2 = cy + r + 1;
  lv_obj_invalidate_area(o, &a);
}

// a hand: its angle, and where it was last drawn
struct Hand {
  float ang = -1000.f;
  float len = 0, tail = 0;
  int   w = 4;
  uint32_t color = 0xFFFFFF;
  Pt tip() const { return polar(CX, CY, len, ang); }
  Pt end() const { return polar(CX, CY, -tail, ang); }
  void draw(lv_draw_ctx_t* c) const { if (ang > -999.f) dLine(c, end(), tip(), w, color); }
  // moves the hand and invalidates the old and the new position; returns true if it moved
  bool set(lv_obj_t* dial, float a, float eps = 0.04f) {
    if (ang > -999.f && fabsf(a - ang) < eps) return false;
    if (ang > -999.f) dirtySeg(dial, end(), tip(), w / 2 + 2);
    ang = a;
    dirtySeg(dial, end(), tip(), w / 2 + 2);
    return true;
  }
};

// ---- digit fonts: the big one is the main time, the small one a sign or a corner readout
inline const lv_font_t* digitFont(uint8_t f, bool big = true) {
  switch (f) {
    case FONT_STENCIL: return big ? &font_stencil_big : &font_stencil_small;
    case FONT_BUBBLE:  return big ? &font_bubble_big : &font_bubble_small;
    case FONT_HAND:    return big ? &font_hand_big : &font_hand_small;
    case FONT_PIXEL:   return big ? &font_pixel_big : &font_pixel_small;
  }
  return big ? &lv_font_montserrat_48 : &lv_font_montserrat_20;
}

// ---- more drawing inside a draw callback
inline void dText(lv_draw_ctx_t* c, int cx, int cy, const char* s, const lv_font_t* f, uint32_t rgb) {
  lv_draw_label_dsc_t d;
  lv_draw_label_dsc_init(&d);
  d.color = lv_color_hex(rgb);
  d.font = f;
  d.align = LV_TEXT_ALIGN_CENTER;
  int h = lv_font_get_line_height(f);
  lv_area_t a;
  a.x1 = cx - 40; a.x2 = cx + 40; a.y1 = cy - h / 2; a.y2 = a.y1 + h - 1;
  lv_draw_label(c, &d, &a, s, NULL);
}

// A filled ellipse, drawn as two halves: LVGL 8.3 has only 16 mask slots, and a polygon takes one per edge, so
// one many-sided polygon would crash.
inline void dEllipse(lv_draw_ctx_t* c, int cx, int cy, int rx, int ry, uint32_t rgb) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = lv_color_hex(rgb);
  d.bg_opa = LV_OPA_COVER;
  d.border_width = 0;
  const int N = 12;                              // edges round each half
  for (int half = 0; half < 2; half++) {
    lv_point_t p[N + 1];
    for (int i = 0; i <= N; i++) {
      float a = (float)(i + half * N) * (float)M_PI / (float)N;
      p[i].x = cx + (int)lroundf(cosf(a) * rx);
      p[i].y = cy + (int)lroundf(sinf(a) * ry) + ((i == 0 || i == N) ? (half ? 1 : -1) : 0);   // overlap the seam
    }
    lv_draw_polygon(c, &d, p, N + 1);
  }
}

inline void dTri(lv_draw_ctx_t* c, Pt a, Pt b, Pt e, uint32_t rgb) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = lv_color_hex(rgb);
  d.bg_opa = LV_OPA_COVER;
  d.border_width = 0;
  lv_point_t p[3];
  p[0].x = a.x; p[0].y = a.y; p[1].x = b.x; p[1].y = b.y; p[2].x = e.x; p[2].y = e.y;
  lv_draw_polygon(c, &d, p, 3);
}

inline void dRect(lv_draw_ctx_t* c, int x, int y, int w, int h, uint32_t rgb, int radius = 0) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = lv_color_hex(rgb);
  d.bg_opa = LV_OPA_COVER;
  d.border_width = 0;
  d.radius = radius;
  lv_area_t a;
  a.x1 = x; a.y1 = y; a.x2 = x + w - 1; a.y2 = y + h - 1;
  lv_draw_rect(c, &d, &a);
}

// The four quarter marks of a dial: 12/3/6/9 or XII/III/VI/IX at distance r from (cx, cy). Ticks draw nothing here.
inline void dQuarters(lv_draw_ctx_t* c, int cx, int cy, float r, uint8_t marks, const lv_font_t* f, uint32_t rgb) {
  if (marks == MARKS_TICKS) return;
  const char* num[4] = {"12", "3", "6", "9"};
  const char* rom[4] = {"XII", "III", "VI", "IX"};
  for (int i = 0; i < 4; i++) {
    Pt p = polar(cx, cy, r, (float)i * 90.f);
    dText(c, p.x, p.y, marks == MARKS_ROMAN ? rom[i] : num[i], f, rgb);
  }
}

// a transparent full-screen object that draws itself
inline lv_obj_t* canvasObj(lv_obj_t* parent, lv_event_cb_t cb) {
  lv_obj_t* o = plain(parent, 240, 240);
  lv_obj_add_event_cb(o, cb, LV_EVENT_DRAW_MAIN_END, NULL);
  return o;
}

}   // namespace faceui
