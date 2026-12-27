// The encrypted link to the Mac helper. The vector below was made by helper/link.js, and the helper's tests
// check the same one, so the two ends cannot drift apart.
#include <cstdio>
#include <cstring>
#include "linkcrypto.h"

static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

int main() {
  using namespace linkc;
  uint8_t key[KEY_LEN], other[KEY_LEN], back_key[KEY_LEN];
  CHECK(deriveKey("abcdef0123456789abcdef01", key));
  CHECK(deriveKey("abcdef0123456789abcdef02", other));
  CHECK(!deriveKey("", back_key));
  CHECK(memcmp(key, other, KEY_LEN) != 0);

  uint8_t nonce[NONCE_LEN];
  for (int i = 0; i < (int)NONCE_LEN; i++) nonce[i] = (uint8_t)i;
  const char* plain = "{\"t\":1800000000,\"d\":{\"id\":\"vscode\"}}";
  const size_t n = strlen(plain);
  uint8_t out[128], back[128];
  CHECK(seal(key, nonce, "POST /action", (const uint8_t*)plain, n, out));
  char b[200];
  CHECK(b64(out, n + TAG_LEN, b, sizeof b));
  CHECK(!strcmp(b, "OXRyj/lKHxD4F+BMf0k4IpDp6HzdBBbqpW0MmjI31k0Sf6X3QgN1WizL8rBwZxzgQIvejA=="));

  uint8_t in[128];
  size_t len = 0;
  CHECK(unb64(b, in, sizeof in, &len) && len == n + TAG_LEN);
  CHECK(open(key, nonce, "POST /action", in, len, back) && !memcmp(back, plain, n));
  CHECK(!open(other, nonce, "POST /action", in, len, back));
  CHECK(!open(key, nonce, "POST /notify", in, len, back));
  in[3] ^= 1;
  CHECK(!open(key, nonce, "POST /action", in, len, back));
  CHECK(!open(key, nonce, "POST /action", in, 5, back));

  Replay r;
  const int64_t now = 1800000000, start = now - 1000;
  CHECK(r.accept(nonce, now, now, start));
  CHECK(!r.accept(nonce, now, now, start));                 // seen
  nonce[0] = 9;
  CHECK(!r.accept(nonce, now - WINDOW - 1, now, start));    // old
  CHECK(!r.accept(nonce, now + WINDOW + 1, now, start));    // from the future
  CHECK(!r.accept(nonce, now - 10, now, now - 5));          // made before the buddy started
  CHECK(r.accept(nonce, now - 10, now, start));

  if (fails) { printf("%d check(s) failed\n", fails); return 1; }
  printf("link: all checks passed\n");
  return 0;
}
