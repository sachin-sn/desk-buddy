#pragma once
// Setting the clock without the internet: the knob editor's state and the format of the Bluetooth
// Current Time characteristic. No Arduino, so it is tested on a PC.
#include <stddef.h>
#include <stdint.h>
#include <time.h>

namespace timeset {

enum Field : uint8_t { HOUR = 0, MINUTE, DAY, MONTH, YEAR, FIELDS };

static const int YEAR_MIN = 2025, YEAR_MAX = 2037;    // 32-bit time ends in 2038

inline int daysIn(int year, int month) {              // month 1..12
  static const uint8_t d[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) return 29;
  return d[month - 1];
}

struct Editor {
  int     hour, minute, day, month, year;
  uint8_t field;

  void start(int h, int mi, int d, int mo, int y) {
    hour = h; minute = mi; day = d; month = mo; year = y; field = HOUR;
    if (year < YEAR_MIN) year = YEAR_MIN;
    if (year > YEAR_MAX) year = YEAR_MAX;
    fixDay();
  }
  static int wrap(int v, int lo, int hi) { return v < lo ? hi : v > hi ? lo : v; }
  void fixDay() { if (day > daysIn(year, month)) day = daysIn(year, month); }
  void turn(int dir) {
    switch (field) {
      case HOUR:   hour = wrap(hour + dir, 0, 23); break;
      case MINUTE: minute = wrap(minute + dir, 0, 59); break;
      case DAY:    day = wrap(day + dir, 1, daysIn(year, month)); break;
      case MONTH:  month = wrap(month + dir, 1, 12); fixDay(); break;
      case YEAR:   year = wrap(year + dir, YEAR_MIN, YEAR_MAX); fixDay(); break;
      default: break;
    }
  }
  bool next() {                                        // true when the last field was confirmed
    if (field + 1 >= FIELDS) return true;
    field++;
    return false;
  }
};

// Local time (in the zone set with TZ) to unix seconds.
inline time_t toEpoch(int year, int month, int day, int hour, int minute, int second) {
  tm t = {};
  t.tm_year = year - 1900; t.tm_mon = month - 1; t.tm_mday = day;
  t.tm_hour = hour; t.tm_min = minute; t.tm_sec = second;
  t.tm_isdst = -1;
  return mktime(&t);
}

// The Current Time characteristic (0x2A2B): year (little endian), month, day, hours, minutes, seconds,
// day of week, 1/256ths, adjust reason. It is the other device's LOCAL time.
struct Current { int year, month, day, hour, minute, second; };

inline bool parseCurrentTime(const uint8_t* d, size_t n, Current& c) {
  if (!d || n < 7) return false;
  c.year = d[0] | (d[1] << 8);
  c.month = d[2]; c.day = d[3]; c.hour = d[4]; c.minute = d[5]; c.second = d[6];
  if (c.year < YEAR_MIN || c.year > YEAR_MAX || c.month < 1 || c.month > 12) return false;
  return c.day >= 1 && c.day <= daysIn(c.year, c.month) && c.hour < 24 && c.minute < 60 && c.second < 60;
}

}  // namespace timeset
