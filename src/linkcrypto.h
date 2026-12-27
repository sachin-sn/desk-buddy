#pragma once
// The encrypted link between the buddy and the Mac helper (helper/link.js is the other end).
//
//   key      = SHA-256("desk-buddy-link-v1|" + access token)      the token itself is never sent
//   message  = {"v":1,"n":base64(12 byte nonce),"c":base64(AES-256-GCM ciphertext + 16 byte tag)}
//   AAD      = "POST /path", so a message cannot be replayed at another address
//   inside   = {"t": unix seconds, "d": the data}
//
// The receiver refuses a message that is older than WINDOW seconds, was made before it started, or was seen
// before. Only needs mbedTLS, so it is tested on a PC.
#include <stdint.h>
#include <string.h>
#include <mbedtls/base64.h>
#include <mbedtls/gcm.h>
#include <mbedtls/md.h>

namespace linkc {

static const size_t KEY_LEN = 32, NONCE_LEN = 12, TAG_LEN = 16, MAX_PLAIN = 1024;
static const int32_t WINDOW = 60;

inline bool deriveKey(const char* token, uint8_t out[KEY_LEN]) {
  char in[96] = "desk-buddy-link-v1|";
  if (!token || !*token || strlen(token) > sizeof in - 21) return false;
  strcat(in, token);
  return mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), (const uint8_t*)in, strlen(in), out) == 0;
}

// out receives ciphertext followed by the tag (n + TAG_LEN bytes)
inline bool seal(const uint8_t key[KEY_LEN], const uint8_t nonce[NONCE_LEN], const char* aad,
                 const uint8_t* plain, size_t n, uint8_t* out) {
  mbedtls_gcm_context g;
  mbedtls_gcm_init(&g);
  bool ok = mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, key, KEY_LEN * 8) == 0 &&
            mbedtls_gcm_crypt_and_tag(&g, MBEDTLS_GCM_ENCRYPT, n, nonce, NONCE_LEN, (const uint8_t*)aad, strlen(aad),
                                      plain, out, TAG_LEN, out + n) == 0;
  mbedtls_gcm_free(&g);
  return ok;
}

// in is ciphertext followed by the tag; out receives n - TAG_LEN bytes
inline bool open(const uint8_t key[KEY_LEN], const uint8_t nonce[NONCE_LEN], const char* aad,
                 const uint8_t* in, size_t n, uint8_t* out) {
  if (n < TAG_LEN) return false;
  mbedtls_gcm_context g;
  mbedtls_gcm_init(&g);
  bool ok = mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, key, KEY_LEN * 8) == 0 &&
            mbedtls_gcm_auth_decrypt(&g, n - TAG_LEN, nonce, NONCE_LEN, (const uint8_t*)aad, strlen(aad),
                                     in + n - TAG_LEN, TAG_LEN, in, out) == 0;
  mbedtls_gcm_free(&g);
  return ok;
}

inline bool b64(const uint8_t* in, size_t n, char* out, size_t cap) {
  size_t len = 0;
  return mbedtls_base64_encode((uint8_t*)out, cap, &len, in, n) == 0;    // adds the terminating 0
}
inline bool unb64(const char* in, uint8_t* out, size_t cap, size_t* len) {
  return in && mbedtls_base64_decode(out, cap, len, (const uint8_t*)in, strlen(in)) == 0;
}

// Remembers recent nonces. Call accept() only for a message whose tag has already been checked.
struct Replay {
  static const int N = 128;                       // more than can arrive within the window
  uint8_t seen[N][NONCE_LEN];
  int next, used;
  Replay() : next(0), used(0) {}
  bool accept(const uint8_t nonce[NONCE_LEN], int64_t t, int64_t now, int64_t startedAt) {
    if (t < now - WINDOW || t > now + WINDOW || t < startedAt) return false;
    for (int i = 0; i < used; i++) if (!memcmp(seen[i], nonce, NONCE_LEN)) return false;
    memcpy(seen[next], nonce, NONCE_LEN);
    next = (next + 1) % N;
    if (used < N) used++;
    return true;
  }
};

}  // namespace linkc
