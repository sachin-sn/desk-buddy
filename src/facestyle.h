#pragma once
// How each face can be customised: analog or digital, what marks the hour positions, and which font the digits
// use. Every face supports only some of these. Pure (no Arduino, no LVGL) so it is unit-tested on a PC.
#include <stdint.h>
#include <string.h>
#include "faceids.h"

enum ClockStyle : uint8_t { STYLE_ANALOG = 0, STYLE_DIGITAL, STYLE_COUNT };
enum HourMarks  : uint8_t { MARKS_NUMBERS = 0, MARKS_ROMAN, MARKS_TICKS, MARKS_COUNT };
enum DigitFont  : uint8_t { FONT_CLASSIC = 0, FONT_STENCIL, FONT_BUBBLE, FONT_HAND, FONT_PIXEL, FONT_COUNT };

// minimal: the bare analog dial (dots, thin hands). rolling: digits that flip over. Both only on Classic.
struct FaceStyle { uint8_t style, marks, font, minimal, rolling; };

inline const char* styleKey(uint8_t s)  { return s == STYLE_DIGITAL ? "digital" : "analog"; }
inline const char* marksKey(uint8_t m)  { const char* k[MARKS_COUNT] = {"numbers", "roman", "ticks"}; return k[m < MARKS_COUNT ? m : 0]; }
inline const char* marksName(uint8_t m) { const char* k[MARKS_COUNT] = {"Numbers", "Roman", "Ticks"}; return k[m < MARKS_COUNT ? m : 0]; }
inline const char* fontKey(uint8_t f)   { const char* k[FONT_COUNT] = {"classic", "stencil", "bubble", "hand", "pixel"}; return k[f < FONT_COUNT ? f : 0]; }
inline const char* fontName(uint8_t f)  { const char* k[FONT_COUNT] = {"Classic", "Stencil", "Bubble", "Handwritten", "Pixel"}; return k[f < FONT_COUNT ? f : 0]; }

// key -> value, or -1 when unknown
inline int styleFromKey(const char* s) { for (int i = 0; s && i < STYLE_COUNT; i++) if (!strcmp(s, styleKey(i))) return i; return -1; }
inline int marksFromKey(const char* s) { for (int i = 0; s && i < MARKS_COUNT; i++) if (!strcmp(s, marksKey(i))) return i; return -1; }
inline int fontFromKey(const char* s)  { for (int i = 0; s && i < FONT_COUNT; i++)  if (!strcmp(s, fontKey(i)))  return i; return -1; }

inline const char* dialKey(uint8_t v)    { return v ? "minimal" : "detailed"; }
inline const char* dialName(uint8_t v)   { return v ? "Minimal" : "Detailed"; }
inline const char* motionKey(uint8_t v)  { return v ? "rolling" : "still"; }
inline const char* motionName(uint8_t v) { return v ? "Rolling" : "Still"; }
inline int dialFromKey(const char* s)    { for (int i = 0; s && i < 2; i++) if (!strcmp(s, dialKey(i)))   return i; return -1; }
inline int motionFromKey(const char* s)  { for (int i = 0; s && i < 2; i++) if (!strcmp(s, motionKey(i))) return i; return -1; }

// ---- what each face supports
inline bool faceHasStyle(uint8_t face, uint8_t style) {
  switch (face) {
    case FACE_CLASSIC: case FACE_PHOTO: case FACE_VILLAGE: return style < STYLE_COUNT;
    default: return style == STYLE_ANALOG;
  }
}
// the Tacho's numbers are its seconds scale, so they stay as they are
inline bool faceHasMarks(uint8_t face) { return faceHasStyle(face, STYLE_ANALOG) && face != FACE_TACHO; }
inline bool faceHasFont(uint8_t face)  { return faceHasStyle(face, STYLE_DIGITAL); }
inline bool faceHasLooks(uint8_t face) { return face == FACE_CLASSIC; }     // the dial and motion choices

// the look each face has until it is changed
inline FaceStyle faceStyleDefault(uint8_t face) {
  FaceStyle s = {STYLE_ANALOG, MARKS_NUMBERS, FONT_CLASSIC, 0, 0};
  if (face == FACE_CLASSIC || face == FACE_PHOTO) s.style = STYLE_DIGITAL;
  return s;
}

// drops anything the face cannot do
inline FaceStyle faceStyleFix(uint8_t face, FaceStyle s) {
  FaceStyle d = faceStyleDefault(face);
  if (!faceHasStyle(face, s.style)) s.style = d.style;
  if (s.marks >= MARKS_COUNT || !faceHasMarks(face)) s.marks = d.marks;
  if (s.font >= FONT_COUNT || !faceHasFont(face)) s.font = d.font;
  s.minimal = faceHasLooks(face) && s.minimal ? 1 : 0;
  s.rolling = faceHasLooks(face) && s.rolling ? 1 : 0;
  return s;
}

// one byte per face, for saving: bit 0 style, bits 1-2 marks, bits 3-5 font, bit 6 minimal, bit 7 rolling
inline uint8_t faceStylePack(FaceStyle s) {
  return (uint8_t)((s.style & 1) | ((s.marks & 3) << 1) | ((s.font & 7) << 3) | ((s.minimal & 1) << 6) | ((s.rolling & 1) << 7));
}
inline FaceStyle faceStyleUnpack(uint8_t face, uint8_t b) {
  if (b == 0xFF) return faceStyleDefault(face);        // never saved (no real choice packs to this)
  FaceStyle s = {(uint8_t)(b & 1), (uint8_t)((b >> 1) & 3), (uint8_t)((b >> 3) & 7), (uint8_t)((b >> 6) & 1), (uint8_t)(b >> 7)};
  return faceStyleFix(face, s);
}

// A buddy that was showing a retired face moves to the Classic look that replaced it, with the marks or font
// chosen there. `packed` holds the saved byte of every face.
inline uint8_t faceMigrate(uint8_t face, uint8_t packed[FACE_COUNT]) {
  if (!faceRetired(face)) return faceClamp(face);
  if (face == FACE_OWL) return FACE_CLASSIC;
  uint8_t b = packed[face];
  uint8_t marks = face == FACE_MINIMAL ? MARKS_TICKS : MARKS_NUMBERS, font = FONT_CLASSIC;
  if (b != 0xFF) { marks = (b >> 1) & 3; font = (b >> 3) & 7; }
  FaceStyle s = faceStyleUnpack(FACE_CLASSIC, packed[FACE_CLASSIC]);
  if (face == FACE_ROLL) { s.style = STYLE_DIGITAL; s.font = font; s.rolling = 1; }
  else { s.style = STYLE_ANALOG; s.marks = marks; s.minimal = face == FACE_MINIMAL; }
  packed[FACE_CLASSIC] = faceStylePack(faceStyleFix(FACE_CLASSIC, s));
  return FACE_CLASSIC;
}
