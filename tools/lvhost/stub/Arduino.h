#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#ifdef __cplusplus
extern "C"
#endif
uint32_t millis();
#ifdef __cplusplus
class String {};     // photostore.h mentions it in signatures the renderer never calls
#endif
