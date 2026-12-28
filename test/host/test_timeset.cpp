#include <stdlib.h>
#include "timeset.h"
#include "check.h"

using namespace timeset;

int main() {
  setenv("TZ", "IST-5:30", 1);
  tzset();

  CHECK(daysIn(2028, 2) == 29);
  CHECK(daysIn(2027, 2) == 28);

  Editor e;
  e.start(23, 59, 31, 1, 2027);
  e.turn(+1); CHECK(e.hour == 0);
  e.turn(-1); CHECK(e.hour == 23);
  CHECK(!e.next()); e.turn(+1); CHECK(e.minute == 0);
  CHECK(!e.next()); e.turn(+1); CHECK(e.day == 1);
  e.turn(-1); CHECK(e.day == 31);
  CHECK(!e.next()); e.turn(+1); CHECK(e.month == 2 && e.day == 28);   // the day follows the month
  CHECK(!e.next()); e.turn(+1); CHECK(e.year == 2028);
  CHECK(e.next());

  e.start(10, 0, 1, 1, 1970);
  CHECK(e.year == YEAR_MIN);

  // 2026-12-28 20:05:00 IST is 14:35:00 UTC
  CHECK(toEpoch(2026, 12, 28, 20, 5, 0) == (time_t)1798468500);

  const uint8_t good[10] = {0xEA, 0x07, 12, 28, 20, 5, 9, 1, 0, 0};
  Current c;
  CHECK(parseCurrentTime(good, sizeof good, c));
  CHECK(c.year == 2026 && c.month == 12 && c.day == 28 && c.hour == 20 && c.minute == 5 && c.second == 9);
  CHECK(!parseCurrentTime(good, 6, c));
  const uint8_t bad[7] = {0xEA, 0x07, 13, 1, 0, 0, 0};
  CHECK(!parseCurrentTime(bad, sizeof bad, c));
  const uint8_t unknown[7] = {0, 0, 0, 0, 0, 0, 0};
  CHECK(!parseCurrentTime(unknown, sizeof unknown, c));

  return finish();
}
