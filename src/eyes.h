#pragma once
// The buddy's face (eyes and mouth): animation state machine + a renderer that only needs a few
// drawing primitives, so it runs on the board (LovyanGFX sprite) and on the host
// (test/host renders PNGs from the very same code).
//
// Required of the canvas type G (all with uint16_t RGB565 colours):
//   fillScreen(c)  fillRoundRect(x,y,w,h,r,c)  fillTriangle(x0,y0,x1,y1,x2,y2,c)
#include <stdint.h>
#include <math.h>

namespace eyes {

// WINK, LOVE and TONGUE are never chosen from what is going on: the buddy pulls them by itself now and then.
enum Mood : uint8_t { NORMAL = 0, HAPPY, TIRED, ANGRY, SURPRISED, SLEEP, FOCUS, DIZZY, WINK, LOVE, TONGUE, MOOD_COUNT };

enum EyeShape : uint8_t { EYES_ROUNDED = 0, EYES_ROUND, EYES_SQUARE, EYE_SHAPE_COUNT };

inline int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }

inline uint16_t rgb565(int r, int g, int b) {
  r = clamp255(r); g = clamp255(g); b = clamp255(b);
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

struct Rgb { float r, g, b; };

inline Rgb moodColor(Mood m) {
  switch (m) {
    case HAPPY:     return {124, 255, 178};
    case TIRED:     return {130, 150, 185};
    case ANGRY:     return {255, 96, 64};
    case SURPRISED: return {255, 255, 255};
    case SLEEP:     return {70, 92, 130};
    case FOCUS:     return {255, 190, 80};
    case DIZZY:     return {190, 140, 255};
    case LOVE:      return {255, 90, 150};
    default:        return {0, 209, 255};
  }
}

// The mouth for each expression, in pixels: half its width, how far the middle sits below the corners
// (negative = frown), how far it is open, and how wavy it is.
struct Mouth { float halfW, curve, open, wave; };

inline Mouth moodMouth(Mood m) {
  switch (m) {
    case HAPPY:     return {24,   8, 13, 0};
    case TIRED:     return {14,  -3,  0, 0};
    case ANGRY:     return {20, -10,  0, 0};
    case SURPRISED: return {11,   0, 18, 0};
    case SLEEP:     return { 7,   0,  4, 0};
    case FOCUS:     return {14,   0,  0, 0};
    case DIZZY:     return {22,   0,  0, 4};
    case WINK:      return {20,  10,  0, 0};
    case LOVE:      return {22,   9,  9, 0};
    case TONGUE:    return {19,   8,  2, 0};
    default:        return {18,   7,  0, 0};
  }
}

struct Rng {
  uint32_t s;
  explicit Rng(uint32_t seed = 2463534242u) : s(seed ? seed : 1u) {}
  uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  float f() { return (next() >> 8) * (1.0f / 16777216.0f); }          // [0,1)
  float range(float a, float b) { return a + (b - a) * f(); }
};

class Engine {
 public:
  // nominal geometry in pixels on the 240x240 screen
  float eyeW = 70, eyeH = 88, radius = 28, gap = 22;
  float maxX = 16, maxY = 10;                                       // how far the gaze can travel

  explicit Engine(uint32_t seed = 1) : rng_(seed) { col_ = moodColor(NORMAL); }

  void setMood(Mood m) { mood_ = m; }
  Mood mood() const { return mood_; }
  Mood shown() const { return (mood_ == NORMAL && antic_ != NORMAL) ? antic_ : mood_; }   // the expression on screen

  void setStyle(EyeShape shape, bool mouth) { shape_ = shape; hasMouth_ = mouth; }
  EyeShape eyeShape() const { return shape_; }
  bool hasMouth() const { return hasMouth_; }
  const Mouth& mouth() const { return mouth_; }

  // Look somewhere for a moment: x,y in -1..1 (right/down positive).
  void lookAt(float x, float y, uint32_t now, uint32_t holdMs = 900) {
    tx_ = clamp1(x); ty_ = clamp1(y);
    holdUntil_ = now + holdMs;
  }
  void blink(uint32_t now) { blinking_ = true; blinkStart_ = now; }
  void poke(uint32_t now) { pokeUntil_ = now + 700; }

  void update(uint32_t now) {
    if (!started_) { started_ = true; last_ = now; nextBlink_ = now + 1500; nextLook_ = now + 1200; nextAntic_ = now + 15000; }
    float dt = (float)(uint32_t)(now - last_);
    if (dt < 1.f) dt = 1.f;
    if (dt > 100.f) dt = 100.f;
    last_ = now;

    // now and then, when nothing is going on, pull a face for a moment
    if (antic_ != NORMAL && (now >= anticUntil_ || mood_ != NORMAL)) antic_ = NORMAL;
    if (now >= nextAntic_) {
      if (mood_ == NORMAL) {
        static const Mood kAntics[3] = { WINK, LOVE, TONGUE };
        antic_ = kAntics[rng_.next() % 3];
        anticUntil_ = now + 1800;
      }
      nextAntic_ = now + (uint32_t)rng_.range(20000.f, 60000.f);
    }
    const Mood face = shown();

    const bool asleep = mood_ == SLEEP;
    const bool poking = now < pokeUntil_;

    // blinking (with an occasional quick double blink)
    if (!asleep && !poking && !blinking_ && now >= nextBlink_) {
      blinking_ = true; blinkStart_ = now;
      nextBlink_ = now + (uint32_t)rng_.range(2200.f, 6500.f);
      if (rng_.f() < 0.15f) nextBlink_ = now + 330;
    }
    float open = 1.f;
    if (blinking_) {
      float t = (float)(uint32_t)(now - blinkStart_) / blinkMs();
      if (t >= 1.f) blinking_ = false;
      else open = 1.f - (t < 0.5f ? t * 2.f : (1.f - t) * 2.f);   // 1 -> 0 -> 1
    }
    if (asleep) open = 0.07f + 0.03f * sinf((float)now * 0.0017f);  // slow breathing
    open_ = open;

    // gaze: wander when nobody is steering it
    if (asleep) { tx_ = 0; ty_ = 0.4f; }
    else if (now >= holdUntil_ && now >= nextLook_) {
      if (rng_.f() < 0.35f) { tx_ = 0; ty_ = 0; }
      else { tx_ = rng_.range(-1.f, 1.f); ty_ = rng_.range(-0.7f, 0.7f); }
      nextLook_ = now + (uint32_t)rng_.range(1200.f, 4200.f);
    }
    const float ag = 1.f - expf(-dt / 120.f);
    ox_ += (tx_ * maxX - ox_) * ag;
    oy_ += (ty_ * maxY - oy_) * ag;

    // mood morphing: lids, size and colour ease toward the target
    const float am = 1.f - expf(-dt / 150.f);
    lidTired_ += ((face == TIRED ? 1.f : 0.f) - lidTired_) * am;
    lidAngry_ += ((face == ANGRY ? 1.f : face == FOCUS ? 0.35f : 0.f) - lidAngry_) * am;
    lidHappy_ += ((face == HAPPY ? 1.f : 0.f) - lidHappy_) * am;
    const float st = (poking || face == SURPRISED) ? 1.10f : 1.f;
    scale_ += (st - scale_) * am;
    const Mouth mt = moodMouth(face);
    mouth_.halfW += (mt.halfW - mouth_.halfW) * am;
    mouth_.curve += (mt.curve - mouth_.curve) * am;
    mouth_.open  += (mt.open  - mouth_.open)  * am;
    mouth_.wave  += (mt.wave  - mouth_.wave)  * am;
    wobble_ = (float)(now % 100000u) * 0.008f;
    const Rgb c = moodColor(face);
    col_.r += (c.r - col_.r) * am; col_.g += (c.g - col_.g) * am; col_.b += (c.b - col_.b) * am;
  }

  float ox() const { return ox_; }
  float oy() const { return oy_; }
  float openAmt() const { return open_; }
  float scale() const { return scale_; }
  float lidTired() const { return lidTired_; }
  float lidAngry() const { return lidAngry_; }
  float lidHappy() const { return lidHappy_; }
  float wobble() const { return wobble_; }                          // phase of the wavy mouth
  uint16_t color565() const { return rgb565((int)(col_.r + 0.5f), (int)(col_.g + 0.5f), (int)(col_.b + 0.5f)); }

 private:
  static float clamp1(float v) { return v < -1.f ? -1.f : (v > 1.f ? 1.f : v); }
  static float blinkMs() { return 170.f; }   // (function, not a constexpr member: the board builds as C++11)

  Rng rng_;
  Mood mood_ = NORMAL;
  bool started_ = false, blinking_ = false;
  uint32_t last_ = 0, nextBlink_ = 0, nextLook_ = 0, blinkStart_ = 0, holdUntil_ = 0, pokeUntil_ = 0;
  float tx_ = 0, ty_ = 0, ox_ = 0, oy_ = 0, open_ = 1;
  float lidTired_ = 0, lidAngry_ = 0, lidHappy_ = 0, scale_ = 1, wobble_ = 0;
  Mouth mouth_{18, 7, 0, 0};
  Mood antic_ = NORMAL;
  uint32_t anticUntil_ = 0, nextAntic_ = 0;
  EyeShape shape_ = EYES_ROUNDED;
  bool hasMouth_ = true;
  Rgb col_{0, 209, 255};
};

// A thick straight stroke, for the crossed-out dizzy eyes.
template <class G>
void stroke(G& g, int x0, int y0, int x1, int y1, int t, uint16_t c) {
  const int h = t / 2;
  g.fillTriangle(x0 - h, y0, x0 + h, y0, x1 - h, y1, c);
  g.fillTriangle(x0 + h, y0, x1 + h, y1, x1 - h, y1, c);
}

// The mouth is built from narrow vertical slices, so one routine covers smiles, frowns, an "O" and a wave.
template <class G>
void drawMouth(G& g, const Engine& e, float mx, float my, uint16_t fg) {
  const Mouth& m = e.mouth();
  const float th = 6.f;
  const int half = (int)lroundf(m.halfW);
  if (half < 2) return;
  if (e.shown() == TONGUE) {
    g.fillRoundRect((int)mx - 3, (int)(my + m.curve * 0.5f) - 2, 18, 20, 9, rgb565(255, 110, 140));
  }
  for (int dx = -half; dx <= half; dx += 2) {
    const float t = (float)dx / (float)half;                // -1 .. 1 across the mouth
    const float bend = m.curve * (0.5f - t * t) + m.wave * sinf(t * 7.f + e.wobble());
    const float deep = m.open * sqrtf(1.f - t * t > 0.f ? 1.f - t * t : 0.f);
    const int top = (int)lroundf(my + bend - deep * 0.4f - th * 0.5f);
    g.fillRoundRect((int)mx + dx - 2, top, 5, (int)lroundf(th + deep), 2, fg);
  }
}

// Draws one frame of the face. The banner area (bottom) is left empty for the caller's text.
template <class G>
void draw(G& g, const Engine& e, uint16_t bg) {
  const float C = 120.f;
  g.fillScreen(bg);

  const bool mouth = e.hasMouth();
  const Mood face = e.shown();
  const float sc = e.scale() * (mouth ? 0.9f : 1.f);        // the eyes give up a little room to the mouth
  float ew = e.eyeW, eh = e.eyeH, er = e.radius;
  if (e.eyeShape() == EYES_ROUND)  { ew = eh = 76.f; er = 38.f; }
  if (e.eyeShape() == EYES_SQUARE) { ew = 66.f; eh = 82.f; er = 12.f; }   // sharp corners reach further out
  const float w = ew * sc;
  const float hFull = eh * sc;
  float h = hFull * e.openAmt();
  if (h < 5.f) h = 5.f;
  float rad = er * sc;
  if (rad > w * 0.5f) rad = w * 0.5f;
  if (rad > h * 0.5f) rad = h * 0.5f;

  const float cx = C + e.ox();
  const float cy = C + e.oy() - (mouth ? 22.f : 8.f);       // above centre: room for the mouth and the banner
  const int lx = (int)lroundf(cx - e.gap * 0.5f - w);
  const int rx = (int)lroundf(cx + e.gap * 0.5f);
  const int y = (int)lroundf(cy - h * 0.5f);
  const int iw = (int)lroundf(w), ih = (int)lroundf(h), ir = (int)lroundf(rad);
  const uint16_t fg = e.color565();

  if (face == LOVE) {                                       // two hearts instead of eyes
    const int lobe = iw / 2 + 3;
    for (int i = 0; i < 2; i++) {
      const int x = i ? rx : lx;
      const int top = (int)cy - iw / 2;
      g.fillRoundRect(x, top, lobe, lobe, lobe / 2, fg);
      g.fillRoundRect(x + iw - lobe, top, lobe, lobe, lobe / 2, fg);
      g.fillTriangle(x + 1, top + lobe * 2 / 3, x + iw - 2, top + lobe * 2 / 3, x + iw / 2, top + iw - 2, fg);
    }
  } else if (face == DIZZY) {                               // crossed-out eyes
    for (int i = 0; i < 2; i++) {
      const int x = i ? rx : lx;
      const int r = iw / 2 - 8;
      const int mx = x + iw / 2, my = (int)cy;
      stroke(g, mx - r, my - r, mx + r, my + r, 16, fg);
      stroke(g, mx + r, my - r, mx - r, my + r, 16, fg);
    }
  } else {
    g.fillRoundRect(lx, y, iw, ih, ir, fg);
    if (face == WINK) g.fillRoundRect(rx, (int)cy - 4, iw, 9, 4, fg);
    else g.fillRoundRect(rx, y, iw, ih, ir, fg);

    const float lidMax = h * 0.55f;
    const int tired = (int)lroundf(lidMax * e.lidTired());
    const int angry = (int)lroundf(lidMax * e.lidAngry());
    const int happy = (int)lroundf(h * 0.42f * e.lidHappy());
    if (tired > 0) {                                  // outer corners droop
      g.fillTriangle(lx, y - 1, lx + iw, y - 1, lx, y + tired, bg);
      g.fillTriangle(rx, y - 1, rx + iw, y - 1, rx + iw, y + tired, bg);
    }
    if (angry > 0) {                                  // inner corners dive
      g.fillTriangle(lx, y - 1, lx + iw, y - 1, lx + iw, y + angry, bg);
      g.fillTriangle(rx, y - 1, rx + iw, y - 1, rx, y + angry, bg);
    }
    if (happy > 0) {                                  // cheeks push the lower lid up
      g.fillRoundRect(lx - 1, y + ih - happy + 1, iw + 2, ih, ir, bg);
      g.fillRoundRect(rx - 1, y + ih - happy + 1, iw + 2, ih, ir, bg);
    }
  }

  if (mouth) drawMouth(g, e, cx - e.ox() * 0.3f, 166.f + e.oy() * 0.5f, fg);
}

// ---- which mood fits right now ----
struct MoodInput {
  int  hour = -1;          // local hour 0..23, -1 = time not known yet
  int  sleepFrom = 23, sleepTo = 7;
  int  minsToMeeting = -1; // minutes until the next meeting starts, -1 = none soon
  int  cpu = -1;           // Mac CPU %, -1 = unknown
  bool justTouched = false;
  bool dizzy = false;       // the knob was just spun fast
  bool timing = false;      // a countdown is running
  unsigned idleMinutes = 0;
};

inline bool inSleepWindow(int hour, int from, int to) {
  if (hour < 0 || from == to) return false;
  return from < to ? (hour >= from && hour < to) : (hour >= from || hour < to);
}

inline Mood chooseMood(const MoodInput& in) {
  if (in.minsToMeeting >= 0 && in.minsToMeeting <= 10) return SURPRISED;   // heads up
  if (inSleepWindow(in.hour, in.sleepFrom, in.sleepTo)) return SLEEP;
  if (in.dizzy) return DIZZY;
  if (in.cpu >= 85) return ANGRY;                                          // Mac working hard
  if (in.justTouched) return HAPPY;
  if (in.timing) return FOCUS;
  if (in.hour >= 0 && in.idleMinutes >= 45 && (in.hour >= 21 || in.hour < 7)) return TIRED;
  return NORMAL;
}

}  // namespace eyes
