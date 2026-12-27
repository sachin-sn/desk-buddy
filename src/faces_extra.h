#pragma once
// The faces from Solar system on (see faceids.h) are built from pictures: space, village and animals.
#include "ui_internal.h"

void artBuild(uint8_t face, lv_obj_t* root, const ClockView& v);
void artUpdate(const ClockView& v);
