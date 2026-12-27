// The faces built from pictures (art_data.cpp): space, cat, dog, monkey and the village. The picture is put
// together in one 240x240 buffer when the minute changes; marks, text and the orbiting planets are drawn over
// it by LVGL.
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
  lv_obj_t *img = nullptr, *rings = nullptr, *hourImg = nullptr, *minImg = nullptr, *top = nullptr;
  uint8_t   face = FACE_CAT;
  FaceStyle style = {0, 0, 0, 0, 0};
  int       hour = 10, min = 10;
  char      date[12] = "";           // "Sun 27", empty until the clock is set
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

// The day and date sit at the bottom, where the 6 would be, on a dark label so they read on any picture.
void dateLabel(lv_draw_ctx_t* c, int y, int w, const char* text) {
  lv_draw_rect_dsc_t bg;
  lv_draw_rect_dsc_init(&bg);
  bg.bg_color = lv_color_hex(0x17202B);
  bg.bg_opa = LV_OPA_80;
  bg.radius = LV_RADIUS_CIRCLE;
  bg.border_color = lv_color_hex(0x9AA8B8);
  bg.border_width = 1;
  bg.border_opa = LV_OPA_50;
  lv_area_t a;
  a.x1 = CX - w / 2; a.x2 = a.x1 + w - 1; a.y1 = y - 10; a.y2 = y + 9;
  lv_draw_rect(c, &bg, &a);
  dText(c, CX, y, text, &lv_font_montserrat_14, 0xFFFFFF);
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
    if (pic.date[0] && i >= 27 && i <= 33) continue;                 // the date sits there
    dLine(c, polar(CX, CY, big ? 100 : 110, i * 6.f), polar(CX, CY, 114, i * 6.f), big ? 4 : 1, brown);
  }
  if (pic.style.marks == MARKS_TICKS) return;
  const char* roman[12] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII"};
  for (int h = 1; h <= 12; h++) {
    if (h == 6 && pic.date[0]) continue;
    Pt p = polar(CX, CY, 103, h * 30.f);
    if (pic.style.marks == MARKS_ROMAN) {
      dText(c, p.x, p.y, roman[h - 1], &lv_font_montserrat_14, brown);
    } else {
      char t[4];
      snprintf(t, sizeof t, "%d", h);
      dText(c, p.x, p.y, t, &lv_font_montserrat_20, brown);
    }
  }
  if (pic.date[0]) dateLabel(c, CY + 101, 62, pic.date);
}

// ---- space: a planet in the middle, and two things in orbit for the hour and the minute
struct World {
  const uint8_t* bg;
  const Art *planet, *hour, *minute;
  uint32_t ink, ring;
  uint8_t  orbit;               // radius of the circle the hour and minute objects go round on
  bool     readout;             // the time in figures where the 6 would be, as on the reference sheet
};

World worldOf(uint8_t face) {
  switch (face) {
    case FACE_EARTH:   return {art_bg_earth, &art_planet_earth, &art_moon_obj, &art_earth_sat, 0xC4D8EE, 0x5C7FA8, 72, true};
    case FACE_MOON:    return {art_bg_moon, &art_planet_moon, &art_lunar_sat, &art_rock_moon, 0xC4D8EE, 0x4C6788, 72, true};
    case FACE_MARS:    return {art_bg_mars, &art_planet_mars, &art_phobos, &art_rock_mars, 0xF0BC98, 0x8A5A44, 72, false};
    case FACE_JUPITER: return {art_bg_jupiter, &art_planet_jupiter, &art_io, &art_rock_trojan, 0xE8C99A, 0x6E665A, 73, true};
    case FACE_SATURN:  return {art_bg_saturn, &art_planet_saturn, &art_titan, &art_rock_ring, 0xE8C99A, 0x6E665A, 76, false};
  }
  return {art_bg_solar, &art_planet_solar, &art_voyager1, &art_voyager2, 0xC4D8EE, 0x3A5270, 60, true};
}

// the solar system's planets, going round: orbit radius, size, colour, lit side, seconds for one turn, start
struct Orbiter { uint8_t orbit, r; uint32_t color, light; uint16_t period; float start; };
const Orbiter PLANETS[] = {
  {22, 2, 0xA8753C, 0xE3B878, 60, 70},   {28, 2, 0x7E848C, 0xC9CDD3, 95, 120},  {35, 3, 0x4E7E8C, 0x9CC9CE, 140, 160},
  {43, 4, 0x8E3B24, 0xD1704A, 200, 130}, {51, 3, 0x7C5446, 0xC08A72, 290, 60},  {66, 4, 0x2D6298, 0x79B4E4, 420, 250},
  {79, 3, 0x2C5F9C, 0x6CA8DC, 600, 105}};
const int PLANET_COUNT = sizeof PLANETS / sizeof PLANETS[0];

struct Orbits { Pt at[PLANET_COUNT]; } orbits;

void composeSpace() {
  World w = worldOf(pic.face);
  art::radialFill(canvas, w.bg);
  const Pt stars[] = {{52, 62}, {186, 58}, {196, 96}, {40, 112}, {50, 172}, {188, 176}, {128, 40}, {86, 196},
                      {160, 192}, {202, 138}, {34, 138}, {150, 48}, {82, 46}};
  for (const Pt& s : stars) canvas[s.y * art::SCREEN + s.x] = art::blend565(canvas[s.y * art::SCREEN + s.x], 0xFFFF, 0.45f);
  art::blitCentred(canvas, *w.planet, CX, CY);
}

// The hour and minute objects are images of their own, above the live rings and planets.
struct HandImg { uint8_t* px = nullptr; uint32_t cap = 0; lv_img_dsc_t dsc; } handImg[2];

// Unpacks a picture into LVGL's colour-plus-alpha form (3 bytes a pixel).
bool loadHand(HandImg& h, const Art& a) {
  uint32_t n = (uint32_t)a.w * a.h;
  if (h.cap < n) {
    free(h.px);
    h.px = (uint8_t*)malloc(n * 3);
    h.cap = h.px ? n : 0;
  }
  if (!h.px || !art::unpackAlpha(h.px, a)) return false;
  memset(&h.dsc, 0, sizeof h.dsc);
  h.dsc.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
  h.dsc.header.w = a.w;
  h.dsc.header.h = a.h;
  h.dsc.data_size = n * 3;
  h.dsc.data = h.px;
  return true;
}

void placeHands() {
  World w = worldOf(pic.face);
  float ha = hourAngle(pic.hour, pic.min, 0), ma = minuteAngle(pic.min, 0);
  int hourR = scene::orbitRadius(ha, ma, w.orbit, pic.face == FACE_SOLAR ? 28 : 18);
  Pt hp = polar(CX, CY, hourR, ha), mp = polar(CX, CY, w.orbit, ma);
  if (pic.hourImg) lv_obj_set_pos(pic.hourImg, hp.x - w.hour->w / 2, hp.y - w.hour->h / 2);
  if (pic.minImg) lv_obj_set_pos(pic.minImg, mp.x - w.minute->w / 2, mp.y - w.minute->h / 2);
}

// Moves the solar system's planets; only the little boxes they left and arrived in are redrawn.
void movePlanets(time_t now, bool all) {
  for (int i = 0; i < PLANET_COUNT; i++) {
    Pt p = polar(CX, CY, PLANETS[i].orbit, scene::orbitAngle(now, PLANETS[i].period, PLANETS[i].start));
    if (!all && p.x == orbits.at[i].x && p.y == orbits.at[i].y) continue;
    if (!all) dirtyDot(pic.rings, orbits.at[i].x, orbits.at[i].y, PLANETS[i].r + 3);
    orbits.at[i] = p;
    if (!all) dirtyDot(pic.rings, p.x, p.y, PLANETS[i].r + 3);
  }
}

void spaceRings(lv_draw_ctx_t* c) {
  World w = worldOf(pic.face);
  lv_draw_arc_dsc_t a;
  lv_draw_arc_dsc_init(&a);
  lv_point_t centre; centre.x = CX; centre.y = CY;
  a.color = lv_color_hex(w.ring);
  a.width = 1;
  if (pic.face == FACE_SOLAR) {
    a.opa = LV_OPA_80;
    for (const Orbiter& p : PLANETS) lv_draw_arc(c, &a, &centre, p.orbit, 0, 360);
    for (int i = 0; i < PLANET_COUNT; i++) {
      Pt p = orbits.at[i];
      dDot(c, p.x, p.y, PLANETS[i].r, PLANETS[i].color);
      dDot(c, p.x - 1, p.y - 1, PLANETS[i].r / 2, PLANETS[i].light);
    }
  } else if (pic.face == FACE_EARTH) {
    for (int d = 0; d < 360; d += 9) lv_draw_arc(c, &a, &centre, w.orbit, d, d + 5);
  } else {
    lv_draw_arc(c, &a, &centre, w.orbit, 0, 360);
  }
}

void spaceMarks(lv_draw_ctx_t* c) {
  World w = worldOf(pic.face);
  lv_draw_arc_dsc_t a;
  lv_draw_arc_dsc_init(&a);
  lv_point_t centre; centre.x = CX; centre.y = CY;
  a.color = lv_color_hex(w.ring);
  a.width = 2;
  lv_draw_arc(c, &a, &centre, 120, 0, 360);
  for (int i = 0; i < 60; i++) {
    bool five = i % 5 == 0;
    bool big = five && pic.style.marks == MARKS_TICKS;
    if (five && !big) {
      dLine(c, polar(CX, CY, 108, i * 6.f), polar(CX, CY, 114, i * 6.f), 3, w.ink);
      continue;
    }
    if ((w.readout || pic.date[0]) && i >= 27 && i <= 33) continue;
    dLine(c, polar(CX, CY, big ? 98 : 110, i * 6.f), polar(CX, CY, 114, i * 6.f), big ? 4 : 1, w.ink);
  }
  const char* roman[12] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII"};
  for (int h = 1; h <= 12 && pic.style.marks != MARKS_TICKS; h++) {
    if (h == 6 && (w.readout || pic.date[0])) continue;
    Pt p = polar(CX, CY, 93, h * 30.f);
    char t[4];
    if (pic.style.marks == MARKS_ROMAN) {
      dText(c, p.x, p.y, roman[h - 1], &lv_font_montserrat_14, w.ink);
    } else {
      snprintf(t, sizeof t, "%d", h);
      dText(c, p.x, p.y, t, &lv_font_montserrat_20, w.ink);
    }
  }
  if (w.readout) {
    char t[24];
    snprintf(t, sizeof t, "%02d:%02d", pic.hour, pic.min);
    int y = CY + (pic.style.marks == MARKS_TICKS ? 88 : 95);
    if (pic.date[0]) {                                  // date and time share one label
      snprintf(t, sizeof t, "%s %02d:%02d", pic.date, pic.hour, pic.min);
      dateLabel(c, CY + 100, 104, t);             // low enough to clear the 5 and 7
    } else {
      dText(c, CX, y, t, &lv_font_montserrat_20, 0xEAF2FB);
    }
  } else if (pic.date[0]) {
    dateLabel(c, CY + 95, 62, pic.date);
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

  if (pic.date[0]) dateLabel(c, digital ? 176 : 187, 62, pic.date);    // above the time label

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

bool isSpace() { return pic.face >= FACE_SOLAR && pic.face <= FACE_SATURN; }

void ringsEvent(lv_event_t* e) { spaceRings(lv_event_get_draw_ctx(e)); }

void marksEvent(lv_event_t* e) {
  lv_draw_ctx_t* c = lv_event_get_draw_ctx(e);
  if (pic.face == FACE_VILLAGE) villageMarks(c);
  else if (isSpace()) spaceMarks(c);
  else animalMarks(c);
}

}   // namespace

void artBuild(uint8_t face, lv_obj_t* root, const ClockView& v) {
  pic = Picture();
  pic.face = face;
  lv_img_cache_invalidate_src(&handImg[0].dsc);
  lv_img_cache_invalidate_src(&handImg[1].dsc);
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
  if (isSpace()) {
    World w = worldOf(face);
    pic.rings = canvasObj(root, ringsEvent);
    if (loadHand(handImg[0], *w.hour)) { pic.hourImg = lv_img_create(root); lv_img_set_src(pic.hourImg, &handImg[0].dsc); }
    if (loadHand(handImg[1], *w.minute)) { pic.minImg = lv_img_create(root); lv_img_set_src(pic.minImg, &handImg[1].dsc); }
  }
  pic.top = canvasObj(root, marksEvent);
}

void artUpdate(const ClockView& v) {
  const Snapshot& s = *v.s;
  if (!pic.img) return;
  pic.hour = s.timeValid ? s.t.tm_hour : 10;
  pic.min = s.timeValid ? s.t.tm_min : 10;
  char date[sizeof pic.date] = "";
  if (s.timeValid) strftime(date, sizeof date, "%a %d", &s.t);
  bool newDate = strcmp(date, pic.date) != 0;
  if (newDate) strcpy(pic.date, date);
  int key = pic.hour * 60 + pic.min;
  if (pic.face == FACE_SOLAR) movePlanets(s.now, pic.drawn < 0);
  if (key == pic.drawn && !newDate) return;                       // only the planets move between minutes
  pic.drawn = key;
  if (pic.face == FACE_VILLAGE) composeVillage();
  else if (isSpace()) { composeSpace(); placeHands(); }
  else composeAnimal();
  lv_img_cache_invalidate_src(&canvasDsc);
  lv_obj_invalidate(pic.img);
  lv_obj_invalidate(pic.top);
}
