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
#include "passkey.h"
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
static uint8_t            blob[passkey::MAX_BLOB];    // a passkey message being assembled (net task only)
static size_t             blobLen = 0;
static int                blobConn = -1;
static bool               passkeySaved = false;       // the last registration worked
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
  if (gCfg.phones.n) s.flags |= blep::F_HAS_PASSKEY;
  if (authed && passkeySaved) s.flags |= blep::F_PASSKEY_SAVED;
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
  if (!rx) rx = xQueueCreate(40, sizeof(RxMsg));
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

static bool takeNonce(uint16_t conn, uint8_t out[blep::NONCE_LEN]) {
  portENTER_CRITICAL(&mux);
  bool mine = nonceConn == (int)conn;
  memcpy(out, nonce, blep::NONCE_LEN);
  nonceConn = -1;                                      // one attempt per nonce
  portEXIT_CRITICAL(&mux);
  return mine;
}

static bool codeMatches(uint16_t conn, const uint8_t* mac) {
  uint8_t n[blep::NONCE_LEN], full[32];
  if (!takeNonce(conn, n) || !blep::codeValid(gCfg.bleKey.c_str())) return false;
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

static void signedIn(uint16_t conn, bool ok, const char* how) {
  lockout.result(ok, millis());
  if (ok) { authedConn = conn; passkeySaved = false; logEvent("phone: signed in with %s", how); netPostToast("Phone connected"); }
  else logEvent("phone: %s not accepted%s", how, lockout.locked(millis()) ? ", blocked for 30 s" : "");
}

static bool passkeyMatches(uint16_t conn) {
  uint8_t n[blep::NONCE_LEN];
  passkey::Field f[4];                                 // phone id, authenticatorData, clientDataJSON, signature
  if (!takeNonce(conn, n) || blobConn != (int)conn || !passkey::split(blob, blobLen, f, 4) || f[0].n != passkey::ID_LEN) return false;
  int i = gCfg.phones.find(f[0].p);
  if (i < 0) return false;
  const passkey::Phone& ph = gCfg.phones.p[i];
  return passkey::verify(ph.key, sizeof ph.key, ph.rp, ph.origin, n, sizeof n, f[1], f[2], f[3]);
}

// Only a phone already signed in (with the code, or its passkey) may add one.
static void registerPasskey(uint16_t conn) {
  passkey::Field f[4];                                 // phone id, public key, origin, authenticatorData
  if (blobConn != (int)conn || !passkey::split(blob, blobLen, f, 4)) return;
  if (f[0].n != passkey::ID_LEN || !passkey::keyOk(f[1].p, f[1].n) || !passkey::originOk(f[2].p, f[2].n) ||
      f[3].n < passkey::AUTHDATA_LEN ||
      !passkey::authDataOk(f[3].p, f[3].n, f[3].p)) {  // the RP id hash is taken from it; the flags are checked
    logEvent("phone: passkey was not saved, the phone sent something unexpected");
    return;
  }
  passkey::Phone ph = {};
  memcpy(ph.id, f[0].p, f[0].n);
  memcpy(ph.key, f[1].p, f[1].n);
  memcpy(ph.origin, f[2].p, f[2].n);
  memcpy(ph.rp, f[3].p, sizeof ph.rp);
  gCfg.phones.add(ph);
  settingsSave();
  passkeySaved = true;
  logEvent("phone: passkey saved (%d of %d)", (int)gCfg.phones.n, passkey::MAX_PHONES);
  netPostToast("Passkey saved");
}

// Removes this phone's passkey, or every phone's if no id is sent.
static void forgetPasskeys(uint16_t conn) {
  passkey::Field f[1];
  if (blobConn != (int)conn || !passkey::split(blob, blobLen, f, 1)) return;
  if (f[0].n == 0) gCfg.phones.clear();
  else if (f[0].n != passkey::ID_LEN || !gCfg.phones.remove(f[0].p)) return;
  passkeySaved = false;
  settingsSave();
  logEvent("phone: passkey removed, %d left", (int)gCfg.phones.n);
}

// Returns true if the phone is waiting for an answer, so the status is sent even if nothing changed.
static bool handle(const RxMsg& m) {
  blep::Command c;
  if (!blep::parse(m.data, m.len, c)) return false;

  switch (c.op) {
    case blep::OP_AUTH:
      if (!lockout.locked(millis())) signedIn(m.conn, codeMatches(m.conn, c.mac), "the pairing code");
      return true;
    case blep::OP_CLEAR:
      blobConn = m.conn;
      blobLen = 0;
      passkeySaved = false;
      return false;
    case blep::OP_DATA:
      if (blobConn == (int)m.conn && blobLen + c.len <= sizeof blob) {
        memcpy(blob + blobLen, c.data, c.len);
        blobLen += c.len;
      }
      return false;
    case blep::OP_PK_ASSERT:
      if (!lockout.locked(millis())) signedIn(m.conn, passkeyMatches(m.conn), "the passkey");
      blobConn = -1;
      return true;
    default: break;
  }
  if ((int)m.conn != authedConn) return false;         // everything else needs a signed-in phone

  switch (c.op) {
    case blep::OP_PK_REGISTER:  registerPasskey(m.conn); blobConn = -1; break;
    case blep::OP_PK_FORGET:    forgetPasskeys(m.conn); blobConn = -1; break;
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
  return true;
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
  while (xQueueReceive(rx, &m, 0) == pdTRUE) got = handle(m) || got;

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
