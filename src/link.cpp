#include "link.h"
#include <time.h>
#include <esp_random.h>
#include "linkcrypto.h"
#include "settings.h"

static const time_t CLOCK_OK = 1735689600;       // the same "NTP has answered" line as net.cpp
static linkc::Replay replay;                     // only the web server (one task) receives

bool linkSeal(const char* label, JsonDocument& data, String& body) {
  time_t now = time(nullptr);
  uint8_t key[linkc::KEY_LEN];
  if (now < CLOCK_OK || !linkc::deriveKey(gCfg.apiToken.c_str(), key)) return false;
  JsonDocument in;
  in["t"] = (int64_t)now;
  in["d"] = data.as<JsonVariant>();
  String plain;
  serializeJson(in, plain);
  if (plain.length() > linkc::MAX_PLAIN) return false;
  uint8_t nonce[linkc::NONCE_LEN];
  esp_fill_random(nonce, sizeof nonce);
  uint8_t out[linkc::MAX_PLAIN + linkc::TAG_LEN];
  if (!linkc::seal(key, nonce, label, (const uint8_t*)plain.c_str(), plain.length(), out)) return false;
  char n64[24], c64[(linkc::MAX_PLAIN + linkc::TAG_LEN) * 4 / 3 + 8];
  if (!linkc::b64(nonce, sizeof nonce, n64, sizeof n64) || !linkc::b64(out, plain.length() + linkc::TAG_LEN, c64, sizeof c64)) return false;
  JsonDocument env;
  env["v"] = 1;
  env["n"] = n64;
  env["c"] = c64;
  body = "";
  serializeJson(env, body);
  return true;
}

bool linkOpen(const char* label, const String& body, JsonDocument& data, const char** why) {
  *why = "not an encrypted message (update the Mac helper)";
  JsonDocument env;
  if (body.length() > 2048 || deserializeJson(env, body) || env["v"].as<int>() != 1) return false;
  uint8_t nonce[linkc::NONCE_LEN + 4], enc[linkc::MAX_PLAIN + linkc::TAG_LEN], plain[linkc::MAX_PLAIN + 1];
  size_t nl = 0, cl = 0;
  if (!linkc::unb64(env["n"], nonce, sizeof nonce, &nl) || nl != linkc::NONCE_LEN ||
      !linkc::unb64(env["c"], enc, sizeof enc, &cl) || cl < linkc::TAG_LEN) return false;
  uint8_t key[linkc::KEY_LEN];
  *why = "wrong key (copy config.json again)";
  if (!linkc::deriveKey(gCfg.apiToken.c_str(), key) || !linkc::open(key, nonce, label, enc, cl, plain)) return false;
  JsonDocument in;
  if (deserializeJson(in, (const char*)plain, cl - linkc::TAG_LEN)) return false;
  time_t now = time(nullptr);
  *why = "old or repeated message (check the clocks on the buddy and the Mac)";
  if (now < CLOCK_OK || !replay.accept(nonce, in["t"].as<int64_t>(), now, now - (int64_t)(millis() / 1000) - 5)) return false;
  data.set(in["d"]);
  return true;
}
