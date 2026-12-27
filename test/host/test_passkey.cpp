// Test vector: a throwaway P-256 key and one signature made with it (no private key is kept).
#include "check.h"
#include "passkey.h"

static const uint8_t KEY[] = {48,89,48,19,6,7,42,134,72,206,61,2,1,6,8,42,134,72,206,61,3,1,7,3,66,0,4,190,155,162,3,185,208,86,74,200,222,43,73,159,189,201,113,237,228,138,179,129,20,76,71,19,49,37,252,241,216,126,141,11,64,55,208,209,54,207,79,241,10,43,157,253,141,92,135,155,80,112,108,169,90,221,82,146,101,95,254,209,203,66,215};
static const uint8_t RP[] = {142,47,227,19,94,245,108,100,32,236,21,97,84,40,23,230,94,131,214,53,145,175,208,110,19,172,199,144,68,128,144,234};
static const uint8_t AD[] = {142,47,227,19,94,245,108,100,32,236,21,97,84,40,23,230,94,131,214,53,145,175,208,110,19,172,199,144,68,128,144,234,5,0,0,0,0};
static const uint8_t SIG[] = {48,68,2,32,32,109,17,25,23,18,158,121,13,155,102,9,116,145,67,33,32,95,95,103,187,207,214,187,99,233,51,46,31,43,221,37,2,32,19,16,125,203,212,161,234,15,131,226,22,45,86,225,191,98,213,61,180,16,125,36,211,129,229,61,38,87,117,192,48,147};
static const char CLIENT[] = "{\"type\":\"webauthn.get\",\"challenge\":\"AAECAwQFBgcICQoLDA0ODw\",\"origin\":\"https://example.github.io\",\"crossOrigin\":false}";
static const char ORIGIN[] = "https://example.github.io";

int main() {
  using namespace passkey;
  uint8_t nonce[16];
  for (int i = 0; i < 16; i++) nonce[i] = (uint8_t)i;
  Field ad{AD, sizeof AD}, cd{(const uint8_t*)CLIENT, strlen(CLIENT)}, sig{SIG, sizeof SIG};

  CHECK(keyOk(KEY, sizeof KEY));
  CHECK(!keyOk(KEY, sizeof KEY - 1));
  CHECK(verify(KEY, sizeof KEY, RP, ORIGIN, nonce, 16, ad, cd, sig));
  CHECK(!verify(KEY, sizeof KEY, RP, "https://evil.example", nonce, 16, ad, cd, sig));
  nonce[0] ^= 1;                                         // a replayed answer to an older challenge
  CHECK(!verify(KEY, sizeof KEY, RP, ORIGIN, nonce, 16, ad, cd, sig));
  nonce[0] ^= 1;
  uint8_t bad[sizeof SIG];
  memcpy(bad, SIG, sizeof SIG);
  bad[sizeof SIG - 1] ^= 1;
  CHECK(!verify(KEY, sizeof KEY, RP, ORIGIN, nonce, 16, ad, cd, Field{bad, sizeof bad}));
  uint8_t noUv[sizeof AD];
  memcpy(noUv, AD, sizeof AD);
  noUv[32] = F_PRESENT;                                  // no fingerprint or screen lock
  CHECK(!authDataOk(noUv, sizeof noUv, RP));
  CHECK(!authDataOk(AD, 36, RP));

  char b64[32];
  base64url((const uint8_t*)"\xfb\xff", 2, b64);
  CHECK_STR(b64, "-_8");
  CHECK(originOk((const uint8_t*)ORIGIN, strlen(ORIGIN)));
  CHECK(originOk((const uint8_t*)"http://localhost:8000", 21));
  CHECK(!originOk((const uint8_t*)"http://example.com", 18));

  const uint8_t blob[] = {1, 0, 'a', 2, 0, 'b', 'c'};
  Field f[2];
  CHECK(split(blob, sizeof blob, f, 2));
  CHECK_EQ(f[1].n, 2);
  CHECK(!split(blob, sizeof blob - 1, f, 2));
  CHECK(!split(blob, sizeof blob, f, 1));                // trailing bytes

  static Phones ph;
  ph.clear();
  Phone one = {};
  for (int i = 1; i <= MAX_PHONES; i++) { one.id[0] = (uint8_t)i; ph.add(one); }
  CHECK_EQ(ph.n, MAX_PHONES);
  one.id[0] = 1;                                         // the same phone again takes no new place
  ph.add(one);
  CHECK_EQ(ph.n, MAX_PHONES);
  CHECK_EQ(ph.p[0].id[0], 2);
  one.id[0] = 9;                                         // one too many: the oldest goes
  ph.add(one);
  CHECK_EQ(ph.n, MAX_PHONES);
  uint8_t gone[ID_LEN] = {2};
  CHECK_EQ(ph.find(gone), -1);
  CHECK(ph.remove(one.id));
  CHECK_EQ(ph.n, MAX_PHONES - 1);
  CHECK(!ph.remove(one.id));

  return finish();
}
