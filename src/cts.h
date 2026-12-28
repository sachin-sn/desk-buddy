#pragma once
// Reads the time from a connected computer over the Bluetooth link that already carries the keyboard,
// using the standard Current Time Service. Only while the buddy has no time of its own.
#include <stdint.h>

#ifndef NO_BLE_HID
#include <esp_gap_ble_api.h>

void ctsBegin();                                                     // after BLEDevice::init
void ctsConnected(uint16_t conn, const uint8_t* bda, esp_ble_addr_type_t type);
void ctsDisconnected(uint16_t conn);
#endif
void ctsLoop();                                                      // on the net task
