#pragma once
// Wraps and unwraps the messages exchanged with the Mac helper (see linkcrypto.h).
#include <Arduino.h>
#include <ArduinoJson.h>

// "POST /action" style label plus the data -> the body to send. False if the clock is not set yet.
bool linkSeal(const char* label, JsonDocument& data, String& body);
// A received body -> the data. False, with a reason, if it cannot be trusted.
bool linkOpen(const char* label, const String& body, JsonDocument& data, const char** why);
