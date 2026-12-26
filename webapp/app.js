import * as P from './proto.js';

const $ = (id) => document.getElementById(id);
const STORE = 'buddy-code';
const CRED = 'buddy-passkey';      // the passkey's id (not a secret)
const PHONE = 'buddy-phone';        // random id, so the buddy keeps one passkey per phone
const canPasskey = !!window.PublicKeyCredential;

let device = null;
let chars = null;
let last = null;                 // last decoded status
let waiting = null;              // resolves with the next status (used while signing in)
let chain = Promise.resolve();   // Web Bluetooth allows one GATT operation at a time

const load = (k) => { try { return localStorage.getItem(k) || ''; } catch { return ''; } };
const save = (k, v) => { try { v ? localStorage.setItem(k, v) : localStorage.removeItem(k); } catch { /* private mode */ } };
const toBase64 = (buf) => btoa(String.fromCharCode(...new Uint8Array(buf)));
const fromBase64 = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));

function say(text, bad = false) {
  $('msg').textContent = text;
  $('msg').className = bad ? 'bad' : '';
}

const gatt = (fn) => (chain = chain.catch(() => {}).then(fn));

function show(view) {
  $('connectView').hidden = view !== 'connect';
  $('codeView').hidden = view !== 'code';
  $('unlockView').hidden = view !== 'unlock';
  $('remoteView').hidden = view !== 'remote';
}

function onStatus(view) {
  const s = P.decodeStatus(view);
  if (!s) return say('The buddy speaks a different version of the protocol. Update the app and the firmware.', true);
  last = s;
  if (waiting && waiting.until(s)) { waiting.resolve(s); waiting = null; }
  if (!s.authed) return;
  $('time').textContent = P.formatTime(s.remaining);
  $('state').textContent = s.timer;
  $('toggle').textContent = s.timer === 'running' ? 'Pause' : s.timer === 'paused' ? 'Resume' : 'Start';
  if (document.activeElement !== $('bright')) $('bright').value = s.bright;
}

const send = (bytes) => gatt(() => chars.command.writeValueWithResponse(bytes))
  .catch((e) => say(`Could not send: ${e.message}`, true));

// The next status that passes `until`, or null after 10 s (the buddy can be busy fetching the calendar).
function statusWhen(until = () => true) {
  return new Promise((resolve) => {
    const w = { until, resolve };
    waiting = w;
    setTimeout(() => { if (waiting === w) waiting = null; resolve(null); }, 10000);
  });
}

const readChallenge = () => gatt(() => chars.challenge.readValue()).then((v) => new Uint8Array(v.buffer));

function phoneId() {
  if (!load(PHONE)) save(PHONE, toBase64(crypto.getRandomValues(new Uint8Array(16))));
  return fromBase64(load(PHONE));
}

async function sendAll(messages) {
  for (const m of messages) await send(m);
}

async function signedIn(s) {
  show('remote');
  say('Connected');
  $('passkey').hidden = !canPasskey;
  $('passkey').textContent = s.hasPasskey && load(CRED) ? 'Set up fingerprint unlock again' : 'Set up fingerprint unlock';
  if (!s.timeValid) await send(P.setTime(Date.now() / 1000));
}

function refused(s) {
  if (!s) return say('The buddy did not answer. Try again.', true);
  say(s.locked ? 'Too many failed attempts. Wait 30 seconds.' : 'The buddy did not accept that.', true);
}

async function signIn(code) {
  const msg = await P.authMessage(code, await readChallenge());
  const answer = statusWhen();
  await send(msg);
  const s = await answer;
  if (s && s.authed) {
    if (!(s.hasPasskey && load(CRED))) save(STORE, code);
    return signedIn(s);
  }
  save(STORE, '');
  show('code');
  refused(s);
}

// Fingerprint, face or screen lock: the phone signs the buddy's random challenge.
async function unlock() {
  const challenge = await readChallenge();
  const cred = await navigator.credentials.get({ publicKey: {
    challenge,
    allowCredentials: [{ type: 'public-key', id: fromBase64(load(CRED)) }],
    userVerification: 'required',
  } });
  const r = cred.response;
  const messages = P.blobMessages(P.PASSKEY_ASSERT, [phoneId(), r.authenticatorData, r.clientDataJSON, r.signature]);
  const last = messages.pop();
  await sendAll(messages);
  const answer = statusWhen();
  await send(last);
  const s = await answer;
  if (s && s.authed) return signedIn(s);
  refused(s);
}

async function setUpPasskey() {
  const cred = await navigator.credentials.create({ publicKey: {
    rp: { name: 'Desk Buddy' },
    user: { id: crypto.getRandomValues(new Uint8Array(16)), name: 'Desk Buddy', displayName: 'Desk Buddy' },
    challenge: crypto.getRandomValues(new Uint8Array(16)),     // no attestation is checked
    pubKeyCredParams: [{ type: 'public-key', alg: -7 }],       // P-256, what the buddy can verify
    authenticatorSelection: { userVerification: 'required', residentKey: 'preferred' },
  } });
  const r = cred.response;
  const messages = P.blobMessages(P.PASSKEY_REGISTER, [
    phoneId(), r.getPublicKey(), new TextEncoder().encode(location.origin), r.getAuthenticatorData().slice(0, 37),
  ]);
  const last = messages.pop();
  await sendAll(messages);
  const answer = statusWhen((s) => s.passkeySaved);
  await send(last);
  if (!(await answer)) return say('The buddy did not save the passkey. See its Logs tab.', true);
  save(CRED, toBase64(cred.rawId));
  save(STORE, '');              // from now on, getting in takes your fingerprint or the code on the screen
  $('passkey').textContent = 'Set up fingerprint unlock again';
  say('Fingerprint unlock is on');
}

async function open() {
  say('Connecting...');
  const server = await device.gatt.connect();
  const service = await server.getPrimaryService(P.SERVICE);
  chars = {
    challenge: await service.getCharacteristic(P.CHALLENGE),
    command: await service.getCharacteristic(P.COMMAND),
    status: await service.getCharacteristic(P.STATUS),
  };
  chars.status.addEventListener('characteristicvaluechanged', (e) => onStatus(e.target.value));
  await chars.status.startNotifications();
  const first = P.decodeStatus(await gatt(() => chars.status.readValue()));
  if (first?.hasPasskey && canPasskey && load(CRED)) {
    show('unlock');
    return say('Unlock to control the buddy.');
  }
  const code = load(STORE);
  if (code) return signIn(code);
  askForCode();
}

function askForCode() {
  show('code');
  say('Long-press the knob: the code is the last line of the screen.');
}

async function connect() {
  try {
    device = await navigator.bluetooth.requestDevice({
      filters: [{ name: 'CrowPanel Buddy' }],
      optionalServices: [P.SERVICE],
    });
    device.addEventListener('gattserverdisconnected', () => {
      chars = null;
      last = null;
      show('connect');
      say('Disconnected');
    });
    await open();
  } catch (e) {
    say(e.name === 'NotFoundError' ? 'No buddy chosen.' : `Could not connect: ${e.message}`, true);
    if (device && device.gatt.connected) device.gatt.disconnect();
  }
}

$('connect').addEventListener('click', connect);
$('codeForm').addEventListener('submit', (e) => {
  e.preventDefault();
  const code = P.cleanCode($('code').value);
  if (!code) return say('The code is 12 letters and digits.', true);
  signIn(code).catch((err) => say(`Could not sign in: ${err.message}`, true));
});
for (const b of document.querySelectorAll('[data-min]')) {
  b.addEventListener('click', () => send(P.timerStart(Number(b.dataset.min) * 60)));
}
$('customForm').addEventListener('submit', (e) => {
  e.preventDefault();
  const min = Number($('minutes').value);
  if (min >= 1) send(P.timerStart(min * 60));
});
$('toggle').addEventListener('click', () => send(P.timerToggle()));
$('reset').addEventListener('click', () => send(P.timerReset()));
$('bright').addEventListener('change', () => send(P.brightness(Number($('bright').value))));
// `id` empty = every phone's passkey.
async function forget(id) {
  await sendAll(P.blobMessages(P.PASSKEY_FORGET, [id]));
  save(STORE, '');
  save(CRED, '');
  device?.gatt.disconnect();
}
$('forget').addEventListener('click', () => forget(phoneId()));
$('forgetAll').addEventListener('click', () => {
  if (confirm('Remove fingerprint unlock for every phone?')) forget(new Uint8Array());
});
const failed = (e) => say(e.name === 'NotAllowedError' ? 'Cancelled.' : `Passkey did not work: ${e.message}`, true);
$('unlock').addEventListener('click', () => unlock().catch(failed));
$('passkey').addEventListener('click', () => setUpPasskey().catch(failed));
$('useCode').addEventListener('click', askForCode);

if (!navigator.bluetooth) {
  $('connect').disabled = true;
  say('This browser has no Web Bluetooth. Use Chrome on Android, or Chrome or Edge on a computer.', true);
}
if ('serviceWorker' in navigator) navigator.serviceWorker.register('./sw.js').catch(() => {});
