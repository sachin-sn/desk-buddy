#include "cts.h"

#ifndef NO_BLE_HID
#include <Arduino.h>
#include <esp_gattc_api.h>
#include <sys/time.h>
#include <string.h>
#include "bleproto.h"
#include "log.h"
#include "timeset.h"

static const uint16_t APP_ID = 0x0C75;
static const uint16_t SERVICE_CURRENT_TIME = 0x1805, CHAR_CURRENT_TIME = 0x2A2B;
static const uint32_t WAIT_MS = 5000;          // let pairing and encryption finish first

// One entry per connection. Filled on the Bluetooth stack's task, asked from the net task.
struct Link {
  bool used, asked;
  uint16_t conn;
  esp_bd_addr_t bda;
  esp_ble_addr_type_t type;
  uint32_t since;
};
static Link links[blep::Peers::MAX];
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static esp_gatt_if_t gattcIf = ESP_GATT_IF_NONE;
static uint16_t svcStart = 0, svcEnd = 0;
static uint8_t value[10];                      // the last answer, guarded by mux
static uint16_t valueLen = 0;
static const char* failure = nullptr;          // why the last try got nothing, guarded by mux

static void fail(const char* why) {
  portENTER_CRITICAL(&mux);
  failure = why;
  portEXIT_CRITICAL(&mux);
}

static void onGattc(esp_gattc_cb_event_t event, esp_gatt_if_t gif, esp_ble_gattc_cb_param_t* p) {
  if (event == ESP_GATTC_REG_EVT) {
    if (p->reg.app_id == APP_ID && p->reg.status == ESP_GATT_OK) gattcIf = gif;
    return;
  }
  if (gattcIf == ESP_GATT_IF_NONE || gif != gattcIf) return;

  switch (event) {
    case ESP_GATTC_OPEN_EVT: {
      if (p->open.status != ESP_GATT_OK) { fail("could not ask the computer"); break; }
      svcStart = svcEnd = 0;
      esp_bt_uuid_t u = {};
      u.len = ESP_UUID_LEN_16;
      u.uuid.uuid16 = SERVICE_CURRENT_TIME;
      esp_ble_gattc_search_service(gif, p->open.conn_id, &u);
      break;
    }
    case ESP_GATTC_SEARCH_RES_EVT:
      if (p->search_res.srvc_id.uuid.len == ESP_UUID_LEN_16 &&
          p->search_res.srvc_id.uuid.uuid.uuid16 == SERVICE_CURRENT_TIME) {
        svcStart = p->search_res.start_handle;
        svcEnd = p->search_res.end_handle;
      }
      break;
    case ESP_GATTC_SEARCH_CMPL_EVT: {
      if (!svcStart) { fail("the computer does not offer its time"); break; }
      esp_bt_uuid_t u = {};
      u.len = ESP_UUID_LEN_16;
      u.uuid.uuid16 = CHAR_CURRENT_TIME;
      esp_gattc_char_elem_t el = {};
      uint16_t count = 1;
      if (esp_ble_gattc_get_char_by_uuid(gif, p->search_cmpl.conn_id, svcStart, svcEnd, u, &el, &count) != ESP_GATT_OK ||
          count == 0 ||
          esp_ble_gattc_read_char(gif, p->search_cmpl.conn_id, el.char_handle, ESP_GATT_AUTH_REQ_NO_MITM) != ESP_OK)
        fail("the computer's time could not be read");
      break;
    }
    case ESP_GATTC_READ_CHAR_EVT: {
      if (p->read.status != ESP_GATT_OK) { fail("the computer refused to give its time"); break; }
      uint16_t n = p->read.value_len < sizeof value ? p->read.value_len : (uint16_t)sizeof value;
      portENTER_CRITICAL(&mux);
      memcpy(value, p->read.value, n);
      valueLen = n;
      portEXIT_CRITICAL(&mux);
      break;
    }
    default: break;
  }
}

void ctsBegin() {
  // Take over the client callback instead of using BLEDevice::setCustomGattcHandler: the library's own
  // handler (2.0.17) treats every computer connected to our server as a BLEClient object, which it is not,
  // and can crash on any client event. Nothing else here is a Bluetooth client.
  if (esp_ble_gattc_register_callback(onGattc) != ESP_OK || esp_ble_gattc_app_register(APP_ID) != ESP_OK) logEvent("clock: cannot ask computers for the time");
}

void ctsConnected(uint16_t conn, const uint8_t* bda, esp_ble_addr_type_t type) {
  portENTER_CRITICAL(&mux);
  for (int i = 0; i < blep::Peers::MAX; i++) {
    Link& l = links[i];
    if (l.used) continue;
    l.used = true; l.asked = false; l.conn = conn; l.type = type; l.since = millis();
    memcpy(l.bda, bda, sizeof l.bda);
    break;
  }
  portEXIT_CRITICAL(&mux);
}

void ctsDisconnected(uint16_t conn) {
  portENTER_CRITICAL(&mux);
  for (int i = 0; i < blep::Peers::MAX; i++)
    if (links[i].used && links[i].conn == conn) links[i].used = false;
  portEXIT_CRITICAL(&mux);
}

void ctsLoop() {
  uint8_t got[sizeof value];
  portENTER_CRITICAL(&mux);
  uint16_t n = valueLen;
  valueLen = 0;
  memcpy(got, value, sizeof got);
  const char* why = failure;
  failure = nullptr;
  portEXIT_CRITICAL(&mux);

  if (why) logEvent("clock: %s", why);
  bool needTime = time(nullptr) <= 1735689600;
  if (n && needTime) {
    timeset::Current c;
    if (timeset::parseCurrentTime(got, n, c)) {
      timeval tv = { timeset::toEpoch(c.year, c.month, c.day, c.hour, c.minute, c.second), 0 };
      settimeofday(&tv, nullptr);
      logEvent("clock: set from the computer over Bluetooth");
      return;
    }
    logEvent("clock: the computer sent a time that makes no sense");
  }
  if (!needTime || gattcIf == ESP_GATT_IF_NONE) return;

  // one question per connection
  Link ask;
  ask.used = false;
  uint32_t now = millis();
  portENTER_CRITICAL(&mux);
  for (int i = 0; i < blep::Peers::MAX; i++) {
    Link& l = links[i];
    if (!l.used || l.asked || now - l.since < WAIT_MS) continue;
    l.asked = true;
    ask = l;
    break;
  }
  portEXIT_CRITICAL(&mux);
  if (ask.used && esp_ble_gattc_open(gattcIf, ask.bda, ask.type, true) != ESP_OK) logEvent("clock: could not ask the computer");
}

#else
void ctsLoop() {}
#endif
