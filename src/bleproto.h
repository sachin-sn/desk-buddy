#pragma once
// The phone remote's Bluetooth protocol: command parsing, status encoding, the lockout and the list of
// connected devices. No Arduino dependencies, so it is tested on a PC (test/host/test_bleproto.cpp).
// webapp/proto.js is the phone's copy of the same rules: change both together.
//
// Every message is at most 20 bytes, so it fits the smallest Bluetooth LE packet. Numbers are little endian.
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define BLEP_SERVICE_UUID   "6b1d0001-5d3a-4c2e-9a57-2f4b8c1e7d90"
#define BLEP_CHALLENGE_UUID "6b1d0002-5d3a-4c2e-9a57-2f4b8c1e7d90"   // read: 16 random bytes
#define BLEP_COMMAND_UUID   "6b1d0003-5d3a-4c2e-9a57-2f4b8c1e7d90"   // write
#define BLEP_STATUS_UUID    "6b1d0004-5d3a-4c2e-9a57-2f4b8c1e7d90"   // read + notify

namespace blep {

const uint8_t  VERSION    = 1;
const size_t   NONCE_LEN  = 16;
const size_t   MAC_LEN    = 16;          // HMAC-SHA256(pairing code, nonce), first 16 bytes
const size_t   MAX_MSG    = 20;
const size_t   STATUS_LEN = 12;
const size_t   CODE_LEN   = 12;          // pairing code characters, without the dashes
const uint32_t MAX_TIMER_S = 99u * 3600u + 59u * 60u;

// No 0, 1, I or O: the code is read off a small round screen and typed on a phone.
static const char CODE_ALPHABET[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";    // 32 characters

enum Op : uint8_t { OP_AUTH = 1, OP_TIMER_START = 2, OP_TIMER_TOGGLE = 3, OP_TIMER_RESET = 4, OP_BRIGHT = 5, OP_SET_TIME = 6,
  // Passkey messages are longer than one packet: CLEAR, then DATA pieces, then REGISTER or ASSERT.
  OP_DATA = 7, OP_CLEAR = 8, OP_PK_REGISTER = 9, OP_PK_ASSERT = 10, OP_PK_FORGET = 11 };
enum Flag : uint8_t { F_AUTHED = 1, F_TIME_VALID = 2, F_LOCKED = 4, F_HAS_PASSKEY = 8, F_PASSKEY_SAVED = 16 };

inline bool codeValid(const char* c) {
  if (!c || strlen(c) != CODE_LEN) return false;
  for (size_t i = 0; i < CODE_LEN; i++) if (!strchr(CODE_ALPHABET, c[i])) return false;
  return true;
}

// `rnd` holds CODE_LEN random bytes. 256 is a multiple of 32, so every character is equally likely.
inline void codeFromBytes(const uint8_t* rnd, char out[CODE_LEN + 1]) {
  for (size_t i = 0; i < CODE_LEN; i++) out[i] = CODE_ALPHABET[rnd[i] & 31];
  out[CODE_LEN] = 0;
}

// "ABCD-EFGH-JKLM"
inline void codeDisplay(const char* code, char out[CODE_LEN + 3]) {
  size_t o = 0;
  for (size_t i = 0; i < CODE_LEN && code[i]; i++) {
    if (i && i % 4 == 0) out[o++] = '-';
    out[o++] = code[i];
  }
  out[o] = 0;
}

struct Command {
  uint8_t        op;
  uint32_t       value;      // seconds, brightness or unix time
  const uint8_t* mac;        // OP_AUTH only: MAC_LEN bytes inside the message
  const uint8_t* data;       // OP_DATA only
  size_t         len;
};

inline uint32_t get32(const uint8_t* p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
inline void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

// Exact lengths only, and values are range checked here so the rest of the firmware can trust them.
inline bool parse(const uint8_t* d, size_t n, Command& c) {
  if (!d || n < 1) return false;
  c.op = d[0];
  c.value = 0;
  c.mac = nullptr;
  c.data = nullptr;
  c.len = 0;
  switch (c.op) {
    case OP_AUTH:
      if (n != 1 + MAC_LEN) return false;
      c.mac = d + 1;
      return true;
    case OP_TIMER_START:
      if (n != 5) return false;
      c.value = get32(d + 1);
      return c.value >= 60 && c.value <= MAX_TIMER_S;
    case OP_DATA:
      if (n < 2 || n > MAX_MSG) return false;
      c.data = d + 1;
      c.len = n - 1;
      return true;
    case OP_CLEAR:
    case OP_PK_REGISTER:
    case OP_PK_ASSERT:
    case OP_PK_FORGET:
    case OP_TIMER_TOGGLE:
    case OP_TIMER_RESET:
      return n == 1;
    case OP_BRIGHT:
      if (n != 2) return false;
      c.value = d[1];
      return c.value >= 10;
    case OP_SET_TIME:
      if (n != 5) return false;
      c.value = get32(d + 1);
      return c.value > 1735689600u;          // 2025-01-01, the same test the clock uses
    default:
      return false;
  }
}

struct Status {
  uint8_t  flags;
  uint8_t  timerState;       // Countdown::State
  uint32_t dur, rem;         // seconds
  uint8_t  bright;
};

// Anything that is not signed in gets the version and flags only.
inline void encodeStatus(const Status& s, uint8_t out[STATUS_LEN]) {
  memset(out, 0, STATUS_LEN);
  out[0] = VERSION;
  out[1] = s.flags;
  if (!(s.flags & F_AUTHED)) return;
  out[2] = s.timerState;
  put32(out + 3, s.dur);
  put32(out + 7, s.rem);
  out[11] = s.bright;
}

inline bool sameBytes(const uint8_t* a, const uint8_t* b, size_t n) {      // constant time
  uint8_t diff = 0;
  for (size_t i = 0; i < n; i++) diff |= (uint8_t)(a[i] ^ b[i]);
  return diff == 0;
}

// Five wrong codes in a row block signing in for 30 s.
struct Lockout {
  uint8_t  fails = 0;
  uint32_t since = 0;
  bool     active = false;
  bool locked(uint32_t nowMs) {
    if (active && nowMs - since >= 30000u) active = false;
    return active;
  }
  void result(bool ok, uint32_t nowMs) {
    if (ok) { fails = 0; return; }
    if (++fails >= 5) { fails = 0; active = true; since = nowMs; }
  }
};

// Who is connected. A device counts as a keyboard host (the Mac) until it touches the phone service.
struct Peers {
  static const int MAX = 3;
  struct Peer { uint16_t id; bool used; bool web; };
  Peer p[MAX];
  Peers() { memset(p, 0, sizeof p); }
  int find(uint16_t id) const {
    for (int i = 0; i < MAX; i++) if (p[i].used && p[i].id == id) return i;
    return -1;
  }
  bool add(uint16_t id) {
    int i = find(id);
    for (int k = 0; i < 0 && k < MAX; k++) if (!p[k].used) i = k;
    if (i < 0) return false;
    p[i].id = id; p[i].used = true; p[i].web = false;
    return true;
  }
  void remove(uint16_t id) { int i = find(id); if (i >= 0) p[i].used = false; }
  void markWeb(uint16_t id) { int i = find(id); if (i >= 0) p[i].web = true; }
  int count() const { int n = 0; for (int i = 0; i < MAX; i++) n += p[i].used ? 1 : 0; return n; }
  bool hasKeyboardHost() const {
    for (int i = 0; i < MAX; i++) if (p[i].used && !p[i].web) return true;
    return false;
  }
};

}  // namespace blep
