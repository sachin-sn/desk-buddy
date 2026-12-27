#pragma once
// The phone remote: a Bluetooth LE service next to the keyboard, used by the web app in webapp/.
// See bleproto.h for the messages. Only built when the Bluetooth keyboard is (no NO_BLE_HID).
#ifndef NO_BLE_HID
#include <BLEServer.h>

void webbleAttach(BLEServer* server);       // from the keyboard library's onStarted, before advertising
void webbleConnected(uint16_t connId);      // Bluetooth task
void webbleDisconnected(uint16_t connId);   // Bluetooth task
int  webblePeerCount();
bool webbleHasKeyboardHost();               // is something other than a phone remote connected?

// Keystrokes are notified to every connection. These take the phones out of the server's list while the
// keyboard is typing, so a shortcut (which may contain typed text) is never sent to them.
void webbleHidePhones();
void webbleShowPhones();
#endif

void webbleLoop();                          // net task: handle commands, publish status
