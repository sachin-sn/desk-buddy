#pragma once
// Checks a WebAuthn passkey ("fingerprint unlock") from the phone remote. Needs only mbedTLS, so it is
// tested on a PC (test/host/test_passkey.cpp). The buddy is the relying party: it stores the public key,
// the web app's origin and its RP id hash at registration, and later verifies signed challenges.
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <mbedtls/md.h>
#include <mbedtls/pk.h>

namespace passkey {

const size_t KEY_LEN        = 91;    // DER SubjectPublicKeyInfo of a P-256 key
const size_t AUTHDATA_LEN   = 37;    // RP id hash (32), flags (1), signature counter (4)
const size_t MAX_ORIGIN     = 80;
const size_t MAX_BLOB       = 600;
const uint8_t F_PRESENT     = 0x01;
const uint8_t F_VERIFIED    = 0x04;  // fingerprint, face or screen lock was checked

struct Field { const uint8_t* p; size_t n; };

const int    MAX_PHONES = 5;
const size_t ID_LEN     = 16;        // a random id the web app keeps, so a phone has one entry

struct Phone {
  uint8_t id[ID_LEN];
  uint8_t key[KEY_LEN];
  uint8_t rp[32];                    // SHA-256 of the web app's host name
  char    origin[MAX_ORIGIN + 1];    // the web app's address, e.g. https://name.github.io
};

// The registered phones, oldest first. All bytes, so it is saved to flash as it is.
struct Phones {
  uint8_t n;
  Phone   p[MAX_PHONES];

  int find(const uint8_t* id) const {
    for (int i = 0; i < n; i++) if (memcmp(p[i].id, id, ID_LEN) == 0) return i;
    return -1;
  }
  bool remove(const uint8_t* id) {
    int i = find(id);
    if (i < 0) return false;
    memmove(&p[i], &p[i + 1], (size_t)(n - i - 1) * sizeof(Phone));
    memset(&p[--n], 0, sizeof(Phone));
    return true;
  }
  // Replaces the same phone's entry; when full, the oldest registration makes room.
  void add(const Phone& ph) {
    remove(ph.id);
    if (n == MAX_PHONES) { uint8_t oldest[ID_LEN]; memcpy(oldest, p[0].id, ID_LEN); remove(oldest); }
    p[n++] = ph;
  }
  void clear() { memset(this, 0, sizeof *this); }
};

// A blob is a row of fields, each a little endian 16 bit length followed by that many bytes.
inline bool split(const uint8_t* d, size_t n, Field* out, int count) {
  size_t at = 0;
  for (int i = 0; i < count; i++) {
    if (n - at < 2) return false;
    size_t len = (size_t)d[at] | ((size_t)d[at + 1] << 8);
    at += 2;
    if (len > n - at) return false;
    out[i].p = d + at;
    out[i].n = len;
    at += len;
  }
  return at == n;
}

// base64url without padding; `out` needs (n * 4 + 2) / 3 + 1 bytes.
inline void base64url(const uint8_t* d, size_t n, char* out) {
  static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  size_t o = 0;
  uint32_t acc = 0;
  int bits = 0;
  for (size_t i = 0; i < n; i++) {
    acc = (acc << 8) | d[i];
    bits += 8;
    while (bits >= 6) { bits -= 6; out[o++] = T[(acc >> bits) & 63]; }
  }
  if (bits) out[o++] = T[(acc << (6 - bits)) & 63];
  out[o] = 0;
}

inline bool originOk(const uint8_t* s, size_t n) {
  if (n > MAX_ORIGIN) return false;
  for (size_t i = 0; i < n; i++) if (s[i] <= ' ' || s[i] > '~' || s[i] == '"' || s[i] == '\\') return false;
  return (n > 8 && memcmp(s, "https://", 8) == 0) || (n >= 16 && memcmp(s, "http://localhost", 16) == 0);
}

// The WebAuthn spec fixes how browsers write clientDataJSON ("limited verification algorithm"): these
// members come first, in this order. So an exact prefix check does, with no JSON parser to fool.
inline bool clientDataOk(const uint8_t* json, size_t n, const uint8_t* nonce, size_t nonceLen, const char* origin) {
  char challenge[48];
  if (nonceLen > 32 || strlen(origin) > MAX_ORIGIN) return false;
  base64url(nonce, nonceLen, challenge);
  const char* part[] = {"{\"type\":\"webauthn.get\",\"challenge\":\"", challenge, "\",\"origin\":\"", origin, "\",\"crossOrigin\":false"};
  size_t at = 0;
  for (const char* s : part) {
    size_t len = strlen(s);
    if (len > n - at || memcmp(json + at, s, len) != 0) return false;
    at += len;
  }
  return at < n && (json[at] == ',' || json[at] == '}');
}

inline bool authDataOk(const uint8_t* ad, size_t n, const uint8_t rpHash[32]) {
  const uint8_t need = F_PRESENT | F_VERIFIED;
  return n >= AUTHDATA_LEN && memcmp(ad, rpHash, 32) == 0 && (ad[32] & need) == need;
}

inline bool sha256(const uint8_t* d, size_t n, uint8_t out[32]) {
  return mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), d, n, out) == 0;
}

inline bool parseKey(mbedtls_pk_context* k, const uint8_t* der, size_t n) {
  return n == KEY_LEN && mbedtls_pk_parse_public_key(k, der, n) == 0 &&
         mbedtls_pk_can_do(k, MBEDTLS_PK_ECDSA) && mbedtls_pk_get_bitlen(k) == 256;
}

inline bool keyOk(const uint8_t* der, size_t n) {
  mbedtls_pk_context k;
  mbedtls_pk_init(&k);
  bool ok = parseKey(&k, der, n);
  mbedtls_pk_free(&k);
  return ok;
}

// The whole sign-in check. The signature covers authData followed by SHA-256(clientDataJSON).
inline bool verify(const uint8_t* key, size_t keyLen, const uint8_t rpHash[32], const char* origin,
                   const uint8_t* nonce, size_t nonceLen,
                   const Field& authData, const Field& clientData, const Field& sig) {
  if (!authDataOk(authData.p, authData.n, rpHash)) return false;
  if (!clientDataOk(clientData.p, clientData.n, nonce, nonceLen, origin)) return false;
  uint8_t signedData[160], hash[32];
  if (authData.n + 32 > sizeof signedData) return false;
  memcpy(signedData, authData.p, authData.n);
  if (!sha256(clientData.p, clientData.n, signedData + authData.n)) return false;
  if (!sha256(signedData, authData.n + 32, hash)) return false;
  mbedtls_pk_context k;
  mbedtls_pk_init(&k);
  bool ok = parseKey(&k, key, keyLen) && mbedtls_pk_verify(&k, MBEDTLS_MD_SHA256, hash, sizeof hash, sig.p, sig.n) == 0;
  mbedtls_pk_free(&k);
  return ok;
}

}  // namespace passkey
