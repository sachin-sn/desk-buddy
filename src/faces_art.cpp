// The faces built from pictures (art_data.cpp): cat, dog, monkey and the village. The picture is put together
// in one 240x240 buffer when the minute changes; marks and text are drawn over it by LVGL.
#include <stdlib.h>
#include "art_data.h"
#include "faces_common.h"
#include "faces_extra.h"
#include "scene.h"

using namespace faceui;

namespace {

uint16_t*    canvas = nullptr;       // 240x240; large, so it lands in PSRAM; kept once made
lv_img_dsc_t canvasDsc;

struct Picture {
  lv_obj_t *img = nullptr, *top = nullptr;
  uint8_t   face = FACE_CAT;
  FaceStyle style = {0, 0, 0};
  int       hour = 10, min = 10;
  int       drawn = -1;              // minute of the day that is on screen
} pic;

// ---- animals: a new pose every hour; one object marks the hour and another the minute
struct Cast { const Art* const* pose; const Art* const* hours; const Art* hour; const Art* minute; uint16_t bg; };

Cast castOf(uint8_t face) {
  if (face == FACE_DOG) return {DOG_POSES, nullptr, &art_dog_hour, &art_dog_minute, ART_DOG_BG};
  if (face == FACE_MONKEY) return {MONKEY_POSES, nullptr, &art_monkey_hour, &art_monkey_minute, ART_MONKEY_BG};
  return {CAT_POSES, CAT_HOURS, nullptr, &art_cat_minute, ART_CAT_BG};
}

void composeAnimal() {
  Cast k = castOf(pic.face);
  art::fill(canvas, k.bg);
  int h12 = pic.hour % 12;
  int hi = h12 == 0 ? 11 : h12 - 1;                    // the poses are numbered 1..12
  art::blitCentred(canvas, *k.pose[hi], CX, CY + 2);
  if (pic.face == FACE_MONKEY) {
    for (int i = 0; i < 4; i++) {
      Pt p = polar(CX, CY, 101, 45.f + 90.f * i);
      art::blitCentred(canvas, art_leaf, p.x, p.y);
    }
  }
  float ha = (float)h12 * 30.f, ma = (float)pic.min * 6.f;
  Pt hp = polar(CX, CY, scene::hourItemRadius(ha, ma), ha), mp = polar(CX, CY, 80, ma);
  art::blitCentred(canvas, k.hours ? *k.hours[hi] : *k.hour, hp.x, hp.y);
  art::blitCentred(canvas, *k.minute, mp.x, mp.y);
}

void animalMarks(lv_draw_ctx_t* c) {
  const uint32_t brown = 0x4A2E1C, rim = 0x9C7A58;
  lv_draw_arc_dsc_t a;
  lv_draw_arc_dsc_init(&a);
  a.color = lv_color_hex(rim);
  a.width = 4;
  lv_point_t centre; centre.x = CX; centre.y = CY;
  lv_draw_arc(c, &a, &centre, 120, 0, 360);
  for (int i = 0; i < 60; i++) {
    bool five = i % 5 == 0;
    bool big = five && pic.style.marks == MARKS_TICKS;
    if (five && !big) continue;
    dLine(c, polar(CX, CY, big ? 100 : 110, i * 6.f), polar(CX, CY, 114, i * 6.f), big ? 4 : 1, brown);
  }
  if (pic.style.marks == MARKS_TICKS) return;
  const char* roman[12] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII"};
  for (int h = 1; h <= 12; h++) {
    Pt p = polar(CX, CY, 103, h * 30.f);
    if (pic.style.marks == MARKS_ROMAN) {
      dText(c, p.x, p.y, roman[h - 1], &lv_font_montserrat_14, brown);
    } else {
      char t[4];
      snprintf(t, sizeof t, "%d", h);
      dText(c, p.x, p.y, t, &lv_font_montserrat_20, brown);
    }
  }
}

// ---- village: the scene follows the time of day, the sun or moon crosses the sky, the tower clock runs
const Pt TOWER_R = {128, 85}, TOWER_L = {107, 86};

const Art& sceneArt(int phase) {
  switch (phase) {
    case scene::PHASE_SUNRISE: return art_village_sunrise;
    case scene::PHASE_DAY:     return art_village_day;
    case scene::PHASE_SUNSET:  return art_village_sunset;
  }
  return art_village_night;
}

void composeVillage() {
  art::blit(canvas, sceneArt(scene::villagePhase(pic.hour, pic.min)), 0, 0, false);
  float p = scene::skyProgress(pic.hour, pic.min);
  art::skyBody(canvas, art_village_sky, scene::skyX(p), scene::skyY(p), scene::isDay(pic.hour));
}

void towerClock(lv_draw_ctx_t* c, Pt at, int rx, int ry, uint32_t dial) {
  dEllipse(c, at.x, at.y, rx, ry, dial);
  Pt h = polar(at.x, at.y, ry * 0.5f, hourAngle(pic.hour, pic.min, 0));
  Pt m = polar(at.x, at.y, ry * 0.85f, minuteAngle(pic.min, 0));
  dLine(c, at, {at.x + (h.x - at.x) * rx / ry, h.y}, 2, 0x17120D);
  dLine(c, at, {at.x + (m.x - at.x) * rx / ry, m.y}, 1, 0x17120D);
}

void villageMarks(lv_draw_ctx_t* c) {
  int phase = scene::villagePhase(pic.hour, pic.min);
  bool dark = phase == scene::PHASE_NIGHT || phase == scene::PHASE_SUNSET;
  uint32_t dial = phase == scene::PHASE_NIGHT ? 0xFFE3A0 : 0xF3EAD8;
  towerClock(c, TOWER_R, 7, 9, dial);
  towerClock(c, TOWER_L, 5, 8, dial);

  bool digital = pic.style.style == STYLE_DIGITAL;
  if (!digital) {
    uint32_t ink = dark ? 0xF4F1EA : 0x26323F;
    for (int i = 0; i < 60; i++) {
      bool five = i % 5 == 0;
      bool big = five && pic.style.marks == MARKS_TICKS;
      if ((five && !big) || (i >= 24 && i <= 36)) continue;          // none behind the time label
      dLine(c, polar(CX, CY, big ? 104 : 114, i * 6.f), polar(CX, CY, 118, i * 6.f), big ? 3 : 1, ink);
    }
    const char* roman[12] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII"};
    for (int h = 1; h <= 12 && pic.style.marks != MARKS_TICKS; h++) {
      if (h == 6) continue;                                          // the time label sits there
      Pt p = polar(CX, CY, 105, h * 30.f);
      char t[6];
      if (pic.style.marks == MARKS_ROMAN) snprintf(t, sizeof t, "%s", roman[h - 1]);
      else snprintf(t, sizeof t, "%d", h);
      dText(c, p.x, p.y, t, &lv_font_montserrat_14, ink);
    }
  }

  char t[40];
  int w = digital ? 100 : 164, h = digital ? 30 : 20, y = digital ? 204 : 209;
  lv_draw_rect_dsc_t bg;
  lv_draw_rect_dsc_init(&bg);
  bg.bg_color = lv_color_hex(0x17202B);
  bg.bg_opa = LV_OPA_80;
  bg.radius = LV_RADIUS_CIRCLE;
  bg.border_color = lv_color_hex(0x9AA8B8);
  bg.border_width = 1;
  bg.border_opa = LV_OPA_50;
  lv_area_t a;
  a.x1 = CX - w / 2; a.x2 = a.x1 + w - 1; a.y1 = y - h / 2; a.y2 = a.y1 + h - 1;
  lv_draw_rect(c, &bg, &a);
  if (digital) {
    snprintf(t, sizeof t, "%02d:%02d", pic.hour, pic.min);
    dText(c, CX, y, t, digitFont(pic.style.font, false), 0xFFFFFF);
  } else {
    int h12 = pic.hour % 12;
    snprintf(t, sizeof t, "%d:%02d %s  " LV_SYMBOL_BULLET "  %s", h12 ? h12 : 12, pic.min, pic.hour < 12 ? "AM" : "PM",
             scene::phaseName(pic.hour, pic.min));
    dText(c, CX, y, t, &lv_font_montserrat_14, 0xFFFFFF);
  }
}

void marksEvent(lv_event_t* e) {
  lv_draw_ctx_t* c = lv_event_get_draw_ctx(e);
  if (pic.face == FACE_VILLAGE) villageMarks(c); else animalMarks(c);
}

}   // namespace

void artBuild(uint8_t face, lv_obj_t* root, const ClockView& v) {
  pic = Picture();
  pic.face = face;
  pic.style = v.style;
  if (!canvas) canvas = (uint16_t*)malloc(art::SCREEN * art::SCREEN * sizeof(uint16_t));
  if (!canvas) return;
  memset(&canvasDsc, 0, sizeof canvasDsc);
  canvasDsc.header.cf = LV_IMG_CF_TRUE_COLOR;
  canvasDsc.header.w = art::SCREEN;
  canvasDsc.header.h = art::SCREEN;
  canvasDsc.data_size = art::SCREEN * art::SCREEN * sizeof(uint16_t);
  canvasDsc.data = (const uint8_t*)canvas;
  art::fill(canvas, 0);
  pic.img = lv_img_create(root);
  lv_obj_set_pos(pic.img, 0, 0);
  lv_img_set_src(pic.img, &canvasDsc);
  pic.top = canvasObj(root, marksEvent);
}

void artUpdate(const ClockView& v) {
  const Snapshot& s = *v.s;
  if (!pic.img) return;
  pic.hour = s.timeValid ? s.t.tm_hour : 10;
  pic.min = s.timeValid ? s.t.tm_min : 10;
  int key = pic.hour * 60 + pic.min;
  if (key == pic.drawn) return;                       // nothing moves between minutes
  pic.drawn = key;
  if (pic.face == FACE_VILLAGE) composeVillage(); else composeAnimal();
  lv_img_cache_invalidate_src(&canvasDsc);
  lv_obj_invalidate(pic.img);
  lv_obj_invalidate(pic.top);
}
