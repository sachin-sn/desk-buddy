#include "check.h"
#include "bleproto.h"

int main() {
  using namespace blep;
  uint8_t rnd[CODE_LEN] = {0, 1, 31, 32, 255, 8, 9, 10, 11, 12, 13, 14};
  char code[CODE_LEN + 1], shown[CODE_LEN + 3];
  codeFromBytes(rnd, code);
  CHECK(codeValid(code));
  CHECK_EQ(code[0], '2');
  CHECK_EQ(code[3], '2');                       // 32 wraps to the start of the alphabet
  CHECK_EQ(code[4], 'Z');
  codeDisplay(code, shown);
  CHECK_EQ(strlen(shown), CODE_LEN + 2);
  CHECK_EQ(shown[4], '-');
  CHECK_EQ(shown[9], '-');
  CHECK(!codeValid(""));
  CHECK(!codeValid("ABCDEFGHJKL"));             // too short
  CHECK(!codeValid("ABCDEFGHJKL0"));            // 0 is not in the alphabet

  Command c;
  const uint8_t start[5] = {OP_TIMER_START, 0xDC, 0x05, 0, 0};       // 1500 s
  CHECK(parse(start, 5, c));
  CHECK_EQ(c.value, 1500);
  CHECK(!parse(start, 4, c));
  const uint8_t tooShort[5] = {OP_TIMER_START, 59, 0, 0, 0};
  CHECK(!parse(tooShort, 5, c));
  const uint8_t dim[2] = {OP_BRIGHT, 9}, ok[2] = {OP_BRIGHT, 10};
  CHECK(!parse(dim, 2, c));
  CHECK(parse(ok, 2, c));
  const uint8_t oldTime[5] = {OP_SET_TIME, 1, 0, 0, 0};
  CHECK(!parse(oldTime, 5, c));
  uint8_t auth[1 + MAC_LEN] = {OP_AUTH};
  CHECK(parse(auth, sizeof auth, c));
  CHECK(c.mac == auth + 1);
  CHECK(!parse(auth, 5, c));
  const uint8_t data[3] = {OP_DATA, 7, 8};
  CHECK(parse(data, 3, c));
  CHECK_EQ(c.len, 2);
  CHECK(!parse(data, 1, c));
  const uint8_t junk[1] = {99};
  CHECK(!parse(junk, 1, c));
  CHECK(!parse(junk, 0, c));

  Status s{F_AUTHED | F_TIME_VALID, 1, 1500, 61, 200};
  uint8_t out[STATUS_LEN];
  encodeStatus(s, out);
  CHECK_EQ(out[0], VERSION);
  CHECK_EQ(out[2], 1);
  CHECK_EQ(get32(out + 3), 1500);
  CHECK_EQ(get32(out + 7), 61);
  CHECK_EQ(out[11], 200);
  s.flags = F_TIME_VALID;                        // not signed in: nothing but the flags
  encodeStatus(s, out);
  CHECK_EQ(get32(out + 3), 0);
  CHECK_EQ(out[11], 0);

  Lockout l;
  for (int i = 0; i < 4; i++) l.result(false, 1000);
  CHECK(!l.locked(1000));
  l.result(false, 1000);
  CHECK(l.locked(1000));
  CHECK(l.locked(30999));
  CHECK(!l.locked(31000));

  Peers p;
  CHECK(p.add(0));                               // the Mac
  CHECK(p.hasKeyboardHost());
  CHECK(p.add(1));                               // the phone
  p.markWeb(1);
  CHECK_EQ(p.count(), 2);
  p.remove(1);
  CHECK(p.hasKeyboardHost());                    // the phone leaving does not lose the Mac
  p.add(1);
  p.markWeb(1);
  p.remove(0);
  CHECK(!p.hasKeyboardHost());                   // a phone alone is not a keyboard host
  CHECK(p.add(2));
  CHECK(p.add(3));
  CHECK(!p.add(4));                              // full

  return finish();
}
