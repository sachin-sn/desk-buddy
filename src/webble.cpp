#include "webble.h"

#ifndef NO_BLE_HID
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLE2902.h>
#include <esp_system.h>
#include <mbedtls/md.h>
#include <sys/time.h>
#include <time.h>
#include "bleproto.h"
#include "log.h"
#include "net.h"
#include "settings.h"
#include "state.h"

// Threads: the callbacks below run on the Bluetooth stack's task and only touch the connection list, the
// nonce and the queue (under `mux`). Everything else happens in webbleLoop() on the net task.
struct RxMsg { uint16_t conn; uint8_t len; uint8_t data[blep::MAX_MSG]; };

static BLEServer*         server = nullptr;
static BLECharacteristic* chStatus = nullptr;
static QueueHandle_t      rx = nullptr;
static portMUX_TYPE       mux = portMUX_INITIALIZER_UNLOCKED;
static blep::Peers        peers;
static blep::Lockout      lockout;
static uint8_t            nonce[blep::NONCE_LEN];
static int                nonceConn = -1;      // who the nonce was handed to (-1 = nobody)
static int                authedConn = -1;     // the signed-in phone (-1 = nobody)
static uint16_t           hidden[blep::Peers::MAX];
static int                nHidden = 0;

static void markPhone(uint16_t conn) {
  portENTER_CRITICAL(&mux);
  peers.markWeb(conn);
  portEXIT_CRITICAL(&mux);
}

static void currentStatus(bool authed, uint8_t out[blep::STATUS_LEN]) {
  blep::Status s{};
  portENTER_CRITICAL(&gMux);
  TimerStatus t = gTimer;
  portEXIT_CRITICAL(&gMux);
  if (authed) s.flags |= blep::F_AUTHED;
  if (time(nullptr) > 1735689600) s.flags |= blep::F_TIME_VALID;
  if (lockout.locked(millis())) s.flags |= blep::F_LOCKED;
  s.timerState = t.state;
  s.dur = t.dur;
  s.rem = t.rem;
  s.bright = gCfg.bright;
  blep::encodeStatus(s, out);
}

class ChallengeCb : public BLECharacteristicCallbacks {
  void onRead(BLECharacteristic* c, esp_ble_gatts_cb_param_t* p) override {
    markPhone(p->read.conn_id);
    uint8_t fresh[blep::NONCE_LEN];
    esp_fill_random(fresh, sizeof fresh);
    portENTER_CRITICAL(&mux);
    memcpy(nonce, fresh, sizeof nonce);
    nonceConn = p->read.conn_id;
    portEXIT_CRITICAL(&mux);
    c->setValue(fresh, sizeof fresh);
  }
};

class CommandCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c, esp_ble_gatts_cb_param_t* p) override {
    markPhone(p->write.conn_id);
    std::string v = c->getValue();
    if (v.empty() || v.size() > blep::MAX_MSG) return;
    RxMsg m{};
    m.conn = p->write.conn_id;
    m.len = (uint8_t)v.size();
    memcpy(m.data, v.data(), v.size());
    xQueueSend(rx, &m, 0);
  }
};

class StatusCb : public BLECharacteristicCallbacks {
  void onRead(BLECharacteristic* c, esp_ble_gatts_cb_param_t* p) override {
    markPhone(p->read.conn_id);
    uint8_t out[blep::STATUS_LEN];
    currentStatus((int)p->read.conn_id == authedConn, out);
    c->setValue(out, sizeof out);
  }
};

void webbleAttach(BLEServer* s) {
  server = s;
  if (!rx) rx = xQueueCreate(8, sizeof(RxMsg));
  BLEService* svc = s->createService(BLEP_SERVICE_UUID);
  BLECharacteristic* chal = svc->createCharacteristic(BLEP_CHALLENGE_UUID, BLECharacteristic::PROPERTY_READ);
  BLECharacteristic* cmd = svc->createCharacteristic(BLEP_COMMAND_UUID, BLECharacteristic::PROPERTY_WRITE);
  chStatus = svc->createCharacteristic(BLEP_STATUS_UUID, BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  chal->setCallbacks(new ChallengeCb());
  cmd->setCallbacks(new CommandCb());
  chStatus->setCallbacks(new StatusCb());
  chStatus->addDescriptor(new BLE2902());
  svc->start();
}

void webbleConnected(uint16_t conn) {
  portENTER_CRITICAL(&mux);
  peers.add(conn);
  portEXIT_CRITICAL(&mux);
}

void webbleDisconnected(uint16_t conn) {
  portENTER_CRITICAL(&mux);
  peers.remove(conn);
  if (authedConn == (int)conn) authedConn = -1;
  if (nonceConn == (int)conn) nonceConn = -1;
  portEXIT_CRITICAL(&mux);
}

int webblePeerCount() {
  portENTER_CRITICAL(&mux);
  int n = peers.count();
  portEXIT_CRITICAL(&mux);
  return n;
}

bool webbleHasKeyboardHost() {
  portENTER_CRITICAL(&mux);
  bool b = peers.hasKeyboardHost();
  portEXIT_CRITICAL(&mux);
  return b;
}

void webbleHidePhones() {
  nHidden = 0;
  if (!server) return;
  portENTER_CRITICAL(&mux);
  for (int i = 0; i < blep::Peers::MAX; i++)
    if (peers.p[i].used && peers.p[i].web) hidden[nHidden++] = peers.p[i].id;
  portEXIT_CRITICAL(&mux);
  for (int i = 0; i < nHidden; i++) server->removePeerDevice(hidden[i], false);
}

void webbleShowPhones() {
  for (int i = 0; i < nHidden; i++) {
    portENTER_CRITICAL(&mux);
    bool still = peers.find(hidden[i]) >= 0;           // it may have left while we were typing
    portEXIT_CRITICAL(&mux);
    if (still) server->addPeerDevice((void*)server, false, hidden[i]);
  }
  nHidden = 0;
}

static bool codeMatches(uint16_t conn, const uint8_t* mac) {
  uint8_t n[blep::NONCE_LEN], full[32];
  portENTER_CRITICAL(&mux);
  bool mine = nonceConn == (int)conn;
  memcpy(n, nonce, sizeof n);
  nonceConn = -1;                                      // one attempt per nonce
  portEXIT_CRITICAL(&mux);
  if (!mine || !blep::codeValid(gCfg.bleKey.c_str())) return false;
  if (mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                      (const unsigned char*)gCfg.bleKey.c_str(), gCfg.bleKey.length(),
                      n, sizeof n, full) != 0) return false;
  return blep::sameBytes(full, mac, blep::MAC_LEN);
}

static void postTimer(UiMsgType type, uint32_t value) {
  UiMsg m{};
  m.type = type;
  m.n = value;
  xQueueSend(qToUi, &m, pdMS_TO_TICKS(50));
}

static void handle(const RxMsg& m) {
  blep::Command c;
  if (!blep::parse(m.data, m.len, c)) return;

  if (c.op == blep::OP_AUTH) {
    if (lockout.locked(millis())) return;
    bool ok = codeMatches(m.conn, c.mac);
    lockout.result(ok, millis());
    if (ok) { authedConn = m.conn; logEvent("phone: signed in"); netPostToast("Phone connected"); }
    else logEvent("phone: wrong pairing code%s", lockout.locked(millis()) ? ", blocked for 30 s" : "");
    return;
  }
  if ((int)m.conn != authedConn) return;               // everything else needs a signed-in phone

  switch (c.op) {
    case blep::OP_TIMER_START:  postTimer(UI_TIMER_START, c.value); break;
    case blep::OP_TIMER_TOGGLE: postTimer(UI_TIMER_TOGGLE, 0); break;
    case blep::OP_TIMER_RESET:  postTimer(UI_TIMER_RESET, 0); break;
    case blep::OP_BRIGHT:       postTimer(UI_BRIGHT, c.value); break;
    case blep::OP_SET_TIME:
      if (time(nullptr) <= 1735689600) {               // the internet time wins whenever we have it
        timeval tv = { (time_t)c.value, 0 };
        settimeofday(&tv, nullptr);
        logEvent("clock: set from the phone");
      }
      break;
    default: break;
  }
}

// Sends the status when it changes. The notification goes to every connection, so it only carries the
// timer and brightness while a phone is signed in.
static void publish(bool force) {
  static uint8_t last[blep::STATUS_LEN];
  uint8_t out[blep::STATUS_LEN];
  currentStatus(authedConn >= 0, out);
  if (!force && memcmp(out, last, sizeof out) == 0) return;
  memcpy(last, out, sizeof out);
  chStatus->setValue(out, sizeof out);
  chStatus->notify();
}

void webbleLoop() {
  if (!rx || !chStatus) return;
  RxMsg m;
  bool got = false;
  while (xQueueReceive(rx, &m, 0) == pdTRUE) { handle(m); got = true; }

  static uint32_t lastAt = 0;
  bool phone;
  portENTER_CRITICAL(&mux);
  phone = false;
  for (int i = 0; i < blep::Peers::MAX; i++) if (peers.p[i].used && peers.p[i].web) phone = true;
  portEXIT_CRITICAL(&mux);
  if (phone && (got || millis() - lastAt >= 500)) {    // `got` answers a sign-in at once, right or wrong
    lastAt = millis();
    publish(got);
  }
}

#else
void webbleLoop() {}
#endif
