#pragma once
// The faces from Solar system on (see faceids.h): planets, pictures (cat, dog, monkey, village) and the owl. One exists at a time.
#include "ui_internal.h"

void artBuild(uint8_t face, lv_obj_t* root, const ClockView& v);
void artUpdate(const ClockView& v);
void owlBuild(lv_obj_t* root, const ClockView& v);
void owlUpdate(const ClockView& v);

inline void extraBuild(uint8_t face, lv_obj_t* root, const ClockView& v) {
  if (face == FACE_OWL) owlBuild(root, v);
  else artBuild(face, root, v);
}
inline void extraUpdate(uint8_t face, const ClockView& v) {
  if (face == FACE_OWL) owlUpdate(v);
  else artUpdate(v);
}
