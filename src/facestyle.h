#pragma once
// How each face can be customised: analog or digital, what marks the hour positions, and which font the digits
// use. Every face supports only some of these. Pure (no Arduino, no LVGL) so it is unit-tested on a PC.
#include <stdint.h>
#include <string.h>
#include "faceids.h"

enum ClockStyle : uint8_t { STYLE_ANALOG = 0, STYLE_DIGITAL, STYLE_COUNT };
enum HourMarks  : uint8_t { MARKS_NUMBERS = 0, MARKS_ROMAN, MARKS_TICKS, MARKS_COUNT };
enum DigitFont  : uint8_t { FONT_CLASSIC = 0, FONT_STENCIL, FONT_BUBBLE, FONT_HAND, FONT_PIXEL, FONT_COUNT };

struct FaceStyle { uint8_t style, marks, font; };

inline const char* styleKey(uint8_t s)  { return s == STYLE_DIGITAL ? "digital" : "analog"; }
inline const char* marksKey(uint8_t m)  { const char* k[MARKS_COUNT] = {"numbers", "roman", "ticks"}; return k[m < MARKS_COUNT ? m : 0]; }
inline const char* marksName(uint8_t m) { const char* k[MARKS_COUNT] = {"Numbers", "Roman", "Ticks"}; return k[m < MARKS_COUNT ? m : 0]; }
inline const char* fontKey(uint8_t f)   { const char* k[FONT_COUNT] = {"classic", "stencil", "bubble", "hand", "pixel"}; return k[f < FONT_COUNT ? f : 0]; }
inline const char* fontName(uint8_t f)  { const char* k[FONT_COUNT] = {"Classic", "Stencil", "Bubble", "Handwritten", "Pixel"}; return k[f < FONT_COUNT ? f : 0]; }

// key -> value, or -1 when unknown
inline int styleFromKey(const char* s) { for (int i = 0; s && i < STYLE_COUNT; i++) if (!strcmp(s, styleKey(i))) return i; return -1; }
inline int marksFromKey(const char* s) { for (int i = 0; s && i < MARKS_COUNT; i++) if (!strcmp(s, marksKey(i))) return i; return -1; }
inline int fontFromKey(const char* s)  { for (int i = 0; s && i < FONT_COUNT; i++)  if (!strcmp(s, fontKey(i)))  return i; return -1; }

// ---- what each face supports
inline bool faceHasStyle(uint8_t face, uint8_t style) {
  switch (face) {
    case FACE_CLASSIC: case FACE_PHOTO: case FACE_VILLAGE: return style < STYLE_COUNT;
    case FACE_ROLL: return style == STYLE_DIGITAL;
    default:        return style == STYLE_ANALOG;
  }
}
// the Tacho's numbers are its seconds scale, so they stay as they are
inline bool faceHasMarks(uint8_t face) { return faceHasStyle(face, STYLE_ANALOG) && face != FACE_TACHO; }
inline bool faceHasFont(uint8_t face)  { return faceHasStyle(face, STYLE_DIGITAL); }

// the look each face has until it is changed
inline FaceStyle faceStyleDefault(uint8_t face) {
  FaceStyle s;
  s.style = faceHasStyle(face, STYLE_DIGITAL) && face != FACE_VILLAGE ? STYLE_DIGITAL : STYLE_ANALOG;
  s.marks = (face == FACE_MINIMAL || (face >= FACE_SOLAR && face <= FACE_SATURN)) ? MARKS_TICKS : MARKS_NUMBERS;
  s.font = FONT_CLASSIC;
  return s;
}

// drops anything the face cannot do
inline FaceStyle faceStyleFix(uint8_t face, FaceStyle s) {
  FaceStyle d = faceStyleDefault(face);
  if (!faceHasStyle(face, s.style)) s.style = d.style;
  if (s.marks >= MARKS_COUNT || !faceHasMarks(face)) s.marks = d.marks;
  if (s.font >= FONT_COUNT || !faceHasFont(face)) s.font = d.font;
  return s;
}

// one byte per face, for saving: bit 0 style, bits 1-2 marks, bits 3-5 font
inline uint8_t faceStylePack(FaceStyle s) { return (uint8_t)((s.style & 1) | ((s.marks & 3) << 1) | ((s.font & 7) << 3)); }
inline FaceStyle faceStyleUnpack(uint8_t face, uint8_t b) {
  if (b & 0xC0) return faceStyleDefault(face);        // 0xFF = never saved
  FaceStyle s;
  s.style = b & 1; s.marks = (b >> 1) & 3; s.font = (b >> 3) & 7;
  return faceStyleFix(face, s);
}
