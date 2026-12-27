// Renders every clock face with the real LVGL into PPM files (see Makefile).
#include <string.h>
#include <string>
#include "faceids.h"
#include "photostore.h"
#include "ui_internal.h"

void photoStubSet(bool present);

static uint32_t fakeMs = 100000;
extern "C" uint32_t millis() { return fakeMs; }

static lv_color_t fb[240 * 240];
static lv_disp_draw_buf_t drawBuf;
static lv_disp_drv_t drv;
static lv_color_t buf[240 * 40];

static void flush(lv_disp_drv_t* d, const lv_area_t* a, lv_color_t* c) {
  for (int y = a->y1; y <= a->y2; y++) for (int x = a->x1; x <= a->x2; x++) fb[y * 240 + x] = *c++;
  lv_disp_flush_ready(d);
}
static void dump(const std::string& path) {
  FILE* f = fopen(path.c_str(), "wb");
  fprintf(f, "P6\n240 240\n255\n");
  for (int i = 0; i < 240 * 240; i++) {
    uint32_t c = lv_color_to32(fb[i]);
    fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f);
  }
  fclose(f);
}

static Snapshot snapAt(int h, int m, int s, bool weather = true) {
  Snapshot sn;
  memset(&sn, 0, sizeof sn);
  sn.timeValid = true;
  sn.now = 1790000000;
  sn.t.tm_hour = h; sn.t.tm_min = m; sn.t.tm_sec = s;
  sn.t.tm_year = 126; sn.t.tm_mon = 9; sn.t.tm_mday = 26; sn.t.tm_wday = 1;
  if (weather) {
    sn.wx.valid = true; sn.wx.isDay = true; sn.wx.unit = 'C'; sn.wx.code = 2;
    sn.wx.temp = 27; sn.wx.hi = 31; sn.wx.lo = 22; sn.wx.fetched = sn.now - 120;
  }
  return sn;
}

struct Opt {
  uint32_t accent = ACCENT_DEFAULT;
  int dim = PHOTO_DIM_DEFAULT;
  const char* next = "Standup  in 12m";
  uint32_t nextColor = 0xFFB020;
  int style = -1;                    // a packed FaceStyle, or -1 for the face's default
};

static ClockView view(const Snapshot& sn, int face, const Opt& o) {
  ClockView v;
  v.s = &sn; v.nextLine = o.next; v.nextColor = o.nextColor; v.nowMs = fakeMs;
  v.face = (uint8_t)face;
  v.style = o.style < 0 ? faceStyleDefault(face) : faceStyleUnpack(face, (uint8_t)o.style);
  v.accent = o.accent; v.photoDim = (uint8_t)o.dim;
  return v;
}

static void settle() { for (int i = 0; i < 8; i++) lv_timer_handler(); }

// draws the face for the time `sn`, `glideMs` after the second started; optionally a second frame later
// the Classic looks, by the names of the faces they replaced
static Opt look(uint8_t style, uint8_t marks, uint8_t minimal, uint8_t rolling, uint8_t font = FONT_CLASSIC) {
  Opt o; FaceStyle s = {style, marks, font, minimal, rolling}; o.style = faceStylePack(s); return o;
}

static Opt styled(Opt o, Opt l) { o.style = l.style; return o; }

static void shot(const std::string& out, const char* name, int face, const Snapshot& sn, uint32_t glideMs = 0, Opt o = Opt()) {
  fakeMs += 5000;
  clockEnter(fakeMs);
  clockRefresh(view(sn, face, o));          // builds the face; seconds start now
  fakeMs += glideMs;
  clockRefresh(view(sn, face, o));
  lv_scr_load(screenFor(MODE_CLOCK));
  lv_obj_invalidate(lv_scr_act());
  settle();
  dump(out + "/lv_" + name + ".ppm");
}

int main(int argc, char** argv) {
  std::string out = argc > 1 ? argv[1] : ".";
  lv_init();
  lv_disp_draw_buf_init(&drawBuf, buf, NULL, 240 * 40);
  lv_disp_drv_init(&drv);
  drv.hor_res = 240; drv.ver_res = 240; drv.flush_cb = flush; drv.draw_buf = &drawBuf;
  lv_disp_drv_register(&drv);
  screensBuild();

  Snapshot a = snapAt(10, 8, 37);
  shot(out, "classic", FACE_CLASSIC, a);
  shot(out, "analog", FACE_CLASSIC, a, 450, look(STYLE_ANALOG, MARKS_NUMBERS, 0, 0));
  shot(out, "minimal", FACE_CLASSIC, a, 450, look(STYLE_ANALOG, MARKS_TICKS, 1, 0));
  shot(out, "tacho", FACE_TACHO, a, 450);            // 450 ms into the entry rev, so the needle is up
  shot(out, "roll", FACE_CLASSIC, a, 0, look(STYLE_DIGITAL, MARKS_NUMBERS, 0, 1));
  shot(out, "photo", FACE_PHOTO, a);

  for (int f = FACE_SOLAR; f < FACE_COUNT; f++) if (!faceRetired(f)) shot(out, faceKey(f), f, a);

  // every digit font and every kind of hour mark
  for (int f = 0; f < FONT_COUNT; f++) {
    Opt o; FaceStyle s = {STYLE_DIGITAL, MARKS_NUMBERS, (uint8_t)f, 0, 0}; o.style = faceStylePack(s);
    for (int face : {(int)FACE_CLASSIC, (int)FACE_VILLAGE, (int)FACE_PHOTO}) {
      char n[48]; snprintf(n, sizeof n, "font_%s_%s", faceKey(face), fontKey(f));
      shot(out, n, face, snapAt(20, 48, 36), 0, o);
    }
  }
  for (int m = 0; m < MARKS_COUNT; m++) {
    Opt o; FaceStyle s = {STYLE_ANALOG, (uint8_t)m, FONT_CLASSIC, 0, 0}; o.style = faceStylePack(s);
    for (int face = 0; face < FACE_COUNT; face++) {
      if (!faceHasMarks(face) || faceRetired(face)) continue;
      char n[48]; snprintf(n, sizeof n, "marks_%s_%s", faceKey(face), marksKey(m));
      shot(out, n, face, a, 0, o);
    }
  }
  for (int h : {6, 12, 17, 19, 0, 4}) {
    char n[32]; snprintf(n, sizeof n, "village_%02d", h);
    shot(out, n, FACE_VILLAGE, snapAt(h, h == 6 ? 20 : 0, 0));
  }

  // other situations
  Snapshot b = snapAt(3, 15, 0, false);
  Opt none; none.next = "";
  shot(out, "classic_bare", FACE_CLASSIC, b, 0, none);
  shot(out, "analog_bare", FACE_CLASSIC, b, 0, styled(none, look(STYLE_ANALOG, MARKS_NUMBERS, 0, 0)));
  shot(out, "minimal_bare", FACE_CLASSIC, b, 0, styled(none, look(STYLE_ANALOG, MARKS_TICKS, 1, 0)));
  shot(out, "tacho_bare", FACE_TACHO, b, 2000, none);  // after the rev: needle at the second
  shot(out, "roll_bare", FACE_CLASSIC, b, 0, styled(none, look(STYLE_DIGITAL, MARKS_NUMBERS, 0, 1)));
  Opt orange; orange.accent = 0xFF7A18;
  shot(out, "analog_orange", FACE_CLASSIC, snapAt(10, 10, 30), 0, styled(orange, look(STYLE_ANALOG, MARKS_NUMBERS, 0, 0)));
  shot(out, "tacho_orange", FACE_TACHO, snapAt(23, 59, 52), 2500, orange);
  shot(out, "minimal_orange", FACE_CLASSIC, snapAt(7, 45, 15), 0, styled(orange, look(STYLE_ANALOG, MARKS_TICKS, 1, 0)));
  Snapshot nt = snapAt(0, 0, 0); nt.timeValid = false;
  shot(out, "classic_notime", FACE_CLASSIC, nt);
  shot(out, "analog_notime", FACE_CLASSIC, nt, 0, look(STYLE_ANALOG, MARKS_NUMBERS, 0, 0));
  shot(out, "tacho_notime", FACE_TACHO, nt, 2000);
  shot(out, "roll_notime", FACE_CLASSIC, nt, 0, look(STYLE_DIGITAL, MARKS_NUMBERS, 0, 1));
  shot(out, "photo_notime", FACE_PHOTO, nt);
  Opt dim0; dim0.dim = 0;
  shot(out, "photo_dim0", FACE_PHOTO, a, 0, dim0);
  Opt dim70; dim70.dim = 70;
  shot(out, "photo_dim70", FACE_PHOTO, a, 0, dim70);
  photoStubSet(false);
  shot(out, "photo_empty", FACE_PHOTO, a);
  photoStubSet(true);

  // the roll animation, caught mid-way: 10:07 -> 10:08
  {
    Snapshot t1 = snapAt(10, 7, 59), t2 = snapAt(10, 8, 0);
    Opt o = look(STYLE_DIGITAL, MARKS_NUMBERS, 0, 1);
    fakeMs += 5000; clockEnter(fakeMs);
    clockRefresh(view(t1, FACE_CLASSIC, o));
    fakeMs += 1000;
    clockRefresh(view(t1, FACE_CLASSIC, o));
    fakeMs += 33;
    clockRefresh(view(t2, FACE_CLASSIC, o));              // the minute changes now
    fakeMs += 45;
    clockRefresh(view(t2, FACE_CLASSIC, o));
    lv_scr_load(screenFor(MODE_CLOCK)); lv_obj_invalidate(lv_scr_act()); settle();
    dump(out + "/lv_roll_early.ppm");
    fakeMs += 75;
    clockRefresh(view(t2, FACE_CLASSIC, o));
    lv_scr_load(screenFor(MODE_CLOCK)); lv_obj_invalidate(lv_scr_act()); settle();
    dump(out + "/lv_roll_mid.ppm");
    fakeMs += 400;
    clockRefresh(view(t2, FACE_CLASSIC, o));
    settle();
    dump(out + "/lv_roll_done.ppm");
  }
  for (int face : {(int)FACE_CAT, (int)FACE_DOG, (int)FACE_MONKEY})
    for (int h = 1; h <= 12; h++) {
      char n[32]; snprintf(n, sizeof n, "pose_%s_%02d", faceKey(face), h);
      shot(out, n, face, snapAt(h % 12, (h * 25) % 60, 0));
    }
  const int times[][2] = {{6, 30}, {12, 0}, {18, 15}, {22, 42}};
  for (auto& t : times) {
    char n[32]; snprintf(n, sizeof n, "scene_%02d%02d", t[0], t[1]);
    shot(out, n, FACE_VILLAGE, snapAt(t[0], t[1], 0));
  }

  // Partial redraws: let every face run across a minute change, then compare with a full redraw. A difference
  // means something moved without its old or new place being invalidated (a smear on the real screen).
  int smears = 0;
  for (int face = 0; face < FACE_COUNT; face++) {
    for (int mode = 0; mode < STYLE_COUNT * 2; mode++) {      // each clock kind, plain and the other look
      int kind = mode % STYLE_COUNT, alt = mode / STYLE_COUNT;
      if (faceRetired(face) || !faceHasStyle(face, kind) || (alt && !faceHasLooks(face))) continue;
      Opt o; FaceStyle s = faceStyleDefault(face); s.style = kind; s.minimal = s.rolling = alt; o.style = faceStylePack(s);
      Snapshot t = snapAt(10, 59, 50);
      fakeMs += 5000; clockEnter(fakeMs);
      clockRefresh(view(t, face, o));
      lv_scr_load(screenFor(MODE_CLOCK)); lv_obj_invalidate(lv_scr_act()); settle();
      for (int step = 0; step < 20 * 30; step++) {        // 20 seconds at 30 frames a second
        int sec = 50 + step / 30;
        t = snapAt(sec < 60 ? 10 : 11, sec < 60 ? 59 : 0, sec % 60);
        fakeMs += 33;
        clockRefresh(view(t, face, o));
        lv_timer_handler();
      }
      lv_refr_now(NULL);
      static lv_color_t partial[240 * 240];
      memcpy(partial, fb, sizeof fb);
      lv_obj_invalidate(lv_scr_act()); lv_refr_now(NULL);
      int bad = 0;
      for (int i = 0; i < 240 * 240; i++) bad += partial[i].full != fb[i].full;
      if (bad) { printf("SMEAR %s (%s): %d pixels differ\n", faceKey(face), styleKey(kind), bad); smears++; }
    }
  }
  printf("partial redraw check: %d faces with smears\n", smears);

  // face changes: each build and teardown, many times, to catch leaks and crashes
  for (int i = 0; i < 60; i++) { fakeMs += 100; clockRefresh(view(a, faceClamp(i % FACE_COUNT), Opt())); settle(); }
  printf("rendered\n");
  return 0;
}
