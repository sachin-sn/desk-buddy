#pragma once
#include <Arduino.h>
#include "faceids.h"
#include "wifilist.h"

// Persistent settings (NVS). Strings are only touched from core 0; the single-byte
// fields are read from core 1 as well (single-byte reads are atomic).
struct Settings {
  WifiList wifi;                 // saved WiFi networks, in priority order (up to WIFI_MAX)
  String adminPass, host, tz;
  String calUrl;                 // Google Apps Script web-app URL including ?t=TOKEN
  String helperHost;             // Mac helper: hostname.local or IPv4
  uint16_t helperPort = 8765;
  String apiToken;               // shared secret between this device and the Mac helper
  String bleKey;                 // pairing code for the phone remote, shown on the settings screen
  uint8_t pkKey[91] = {0};       // the phone's passkey (public key); pkKeyLen 0 = none registered
  uint8_t pkKeyLen = 0;
  uint8_t pkRp[32] = {0};        // SHA-256 of the web app's host name
  String pkOrigin;               // the web app's address, e.g. https://name.github.io

  uint8_t bright      = 200;     // 10..255
  uint8_t nightBright = 12;      // used while the buddy sleeps
  uint8_t sleepFrom   = 23;      // hour the buddy goes to sleep
  uint8_t sleepTo     = 7;       // hour it wakes up
  uint8_t leadMin     = 10;      // meeting warning, minutes before the start (0 = off)
  uint8_t clockSecs   = 15;      // clock screen returns to the buddy after this many seconds
  bool    ledOn       = true;    // WS2812 ring
  bool    bleHid      = true;
  uint8_t eyeShape    = 0;       // the buddy's eyes: eyes::EyeShape
  bool    mouth       = true;    // the buddy has a mouth

  uint8_t  face       = FACE_CLASSIC;    // clock face, see faceids.h
  uint32_t accent     = ACCENT_DEFAULT;  // 0xRRGGBB highlight colour of the faces
  uint8_t  photoDim   = PHOTO_DIM_DEFAULT;   // percent the Photo face darkens the picture

  bool    weatherOn   = false;   // show the weather on the clock and the weather screen
  float   wLat        = 0;       // chosen in the web editor (city search)
  float   wLon        = 0;
  String  wPlace;                // display name; the weather screen shows the part before the first comma
  char    wUnit       = 'C';     // 'C' or 'F'
};

extern Settings gCfg;

void settingsLoad();
void settingsSave();                       // core 0 only
String settingsLoadLayoutJson();           // "" if none saved
void settingsSaveLayoutJson(const String& json);

// Timer persistence (core 0 only). state: 0 idle, 1 running, 2 paused, 3 done.
struct SavedTimer { uint8_t state; uint32_t dur; uint32_t rem; uint32_t savedAt; };
SavedTimer settingsLoadTimer();
void settingsSaveTimer(uint8_t state, uint32_t dur, uint32_t rem, uint32_t nowEpoch);
