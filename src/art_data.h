#pragma once
// Made by tools/art/make_art.py from the pictures in tools/art/ref. Do not edit by hand.
#include "art.h"

#define ART_CAT_BG 0xFFBC
#define ART_DOG_BG 0xFFBB
#define ART_MONKEY_BG 0xFFBB

extern const Art art_cat_01;
extern const Art art_cat_02;
extern const Art art_cat_03;
extern const Art art_cat_04;
extern const Art art_cat_05;
extern const Art art_cat_06;
extern const Art art_cat_07;
extern const Art art_cat_08;
extern const Art art_cat_09;
extern const Art art_cat_10;
extern const Art art_cat_11;
extern const Art art_cat_12;
extern const Art art_dog_01;
extern const Art art_dog_02;
extern const Art art_dog_03;
extern const Art art_dog_04;
extern const Art art_dog_05;
extern const Art art_dog_06;
extern const Art art_dog_07;
extern const Art art_dog_08;
extern const Art art_dog_09;
extern const Art art_dog_10;
extern const Art art_dog_11;
extern const Art art_dog_12;
extern const Art art_monkey_01;
extern const Art art_monkey_02;
extern const Art art_monkey_03;
extern const Art art_monkey_04;
extern const Art art_monkey_05;
extern const Art art_monkey_06;
extern const Art art_monkey_07;
extern const Art art_monkey_08;
extern const Art art_monkey_09;
extern const Art art_monkey_10;
extern const Art art_monkey_11;
extern const Art art_monkey_12;
extern const Art art_cat_hour_01;
extern const Art art_cat_hour_02;
extern const Art art_cat_hour_03;
extern const Art art_cat_hour_04;
extern const Art art_cat_hour_05;
extern const Art art_cat_hour_06;
extern const Art art_cat_hour_07;
extern const Art art_cat_hour_08;
extern const Art art_cat_hour_09;
extern const Art art_cat_hour_10;
extern const Art art_cat_hour_11;
extern const Art art_cat_hour_12;
extern const Art art_cat_minute;
extern const Art art_dog_hour;
extern const Art art_dog_minute;
extern const Art art_monkey_hour;
extern const Art art_monkey_minute;
extern const Art art_leaf;
extern const Art art_planet_earth;
extern const Art art_planet_moon;
extern const Art art_planet_mars;
extern const Art art_planet_jupiter;
extern const Art art_planet_saturn;
extern const Art art_planet_solar;
extern const Art art_moon_obj;
extern const Art art_earth_sat;
extern const Art art_lunar_sat;
extern const Art art_rock_moon;
extern const Art art_phobos;
extern const Art art_rock_mars;
extern const Art art_io;
extern const Art art_rock_trojan;
extern const Art art_titan;
extern const Art art_rock_ring;
extern const Art art_voyager1;
extern const Art art_voyager2;
extern const Art art_village_sunrise;
extern const Art art_village_day;
extern const Art art_village_sunset;
extern const Art art_village_night;
extern const uint8_t art_bg_earth[171 * 3];   // colour at each distance from the middle
extern const uint8_t art_bg_moon[171 * 3];   // colour at each distance from the middle
extern const uint8_t art_bg_mars[171 * 3];   // colour at each distance from the middle
extern const uint8_t art_bg_jupiter[171 * 3];   // colour at each distance from the middle
extern const uint8_t art_bg_saturn[171 * 3];   // colour at each distance from the middle
extern const uint8_t art_bg_solar[171 * 3];   // colour at each distance from the middle

extern const uint8_t art_village_sky[240 * 30];

static const Art* const CAT_POSES[12] = {&art_cat_01, &art_cat_02, &art_cat_03, &art_cat_04, &art_cat_05, &art_cat_06, &art_cat_07, &art_cat_08, &art_cat_09, &art_cat_10, &art_cat_11, &art_cat_12};
static const Art* const DOG_POSES[12] = {&art_dog_01, &art_dog_02, &art_dog_03, &art_dog_04, &art_dog_05, &art_dog_06, &art_dog_07, &art_dog_08, &art_dog_09, &art_dog_10, &art_dog_11, &art_dog_12};
static const Art* const MONKEY_POSES[12] = {&art_monkey_01, &art_monkey_02, &art_monkey_03, &art_monkey_04, &art_monkey_05, &art_monkey_06, &art_monkey_07, &art_monkey_08, &art_monkey_09, &art_monkey_10, &art_monkey_11, &art_monkey_12};
static const Art* const CAT_HOURS[12] = {&art_cat_hour_01, &art_cat_hour_02, &art_cat_hour_03, &art_cat_hour_04, &art_cat_hour_05, &art_cat_hour_06, &art_cat_hour_07, &art_cat_hour_08, &art_cat_hour_09, &art_cat_hour_10, &art_cat_hour_11, &art_cat_hour_12};
