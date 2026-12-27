#pragma once
// The faces from Solar system on (see faceids.h): planets, village and animals. One exists at a time.
#include "ui_internal.h"

void spaceBuild(uint8_t face, lv_obj_t* root, const ClockView& v);
void spaceUpdate(const ClockView& v);
void villageBuild(lv_obj_t* root, const ClockView& v);
void villageUpdate(const ClockView& v);
void animalBuild(uint8_t face, lv_obj_t* root, const ClockView& v);
void animalUpdate(const ClockView& v);

inline void extraBuild(uint8_t face, lv_obj_t* root, const ClockView& v) {
  if (face <= FACE_SATURN) spaceBuild(face, root, v);
  else if (face == FACE_VILLAGE) villageBuild(root, v);
  else animalBuild(face, root, v);
}
inline void extraUpdate(uint8_t face, const ClockView& v) {
  if (face <= FACE_SATURN) spaceUpdate(v);
  else if (face == FACE_VILLAGE) villageUpdate(v);
  else animalUpdate(v);
}
