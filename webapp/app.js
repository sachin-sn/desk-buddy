import * as P from './proto.js';

const $ = (id) => document.getElementById(id);
const STORE = 'buddy-code';

let device = null;
let chars = null;
let last = null;                 // last decoded status
let waiting = null;              // resolves with the next status (used while signing in)
let chain = Promise.resolve();   // Web Bluetooth allows one GATT operation at a time

const load = () => { try { return localStorage.getItem(STORE) || ''; } catch { return ''; } };
const save = (v) => { try { v ? localStorage.setItem(STORE, v) : localStorage.removeItem(STORE); } catch { /* private mode */ } };

function say(text, bad = false) {
  $('msg').textContent = text;
  $('msg').className = bad ? 'bad' : '';
}

const gatt = (fn) => (chain = chain.catch(() => {}).then(fn));

function show(view) {
  $('connectView').hidden = view !== 'connect';
  $('codeView').hidden = view !== 'code';
  $('remoteView').hidden = view !== 'remote';
}

function onStatus(view) {
  const s = P.decodeStatus(view);
  if (!s) return say('The buddy speaks a different version of the protocol. Update the app and the firmware.', true);
  last = s;
  if (waiting) { waiting(s); waiting = null; }
  if (!s.authed) return;
  $('time').textContent = P.formatTime(s.remaining);
  $('state').textContent = s.timer;
  $('toggle').textContent = s.timer === 'running' ? 'Pause' : s.timer === 'paused' ? 'Resume' : 'Start';
  if (document.activeElement !== $('bright')) $('bright').value = s.bright;
}

const send = (bytes) => gatt(() => chars.command.writeValueWithResponse(bytes))
  .catch((e) => say(`Could not send: ${e.message}`, true));

async function signIn(code) {
  const nonce = await gatt(() => chars.challenge.readValue());
  const msg = await P.authMessage(code, new Uint8Array(nonce.buffer));
  const answer = new Promise((resolve) => {
    waiting = resolve;
    setTimeout(() => resolve(null), 10000);     // the buddy can be busy fetching the calendar
  });
  await send(msg);
  const s = await answer;
  waiting = null;
  if (s && s.authed) {
    save(code);
    show('remote');
    say('Connected');
    if (!s.timeValid) await send(P.setTime(Date.now() / 1000));
    return;
  }
  save('');
  show('code');
  if (!s) say('The buddy did not answer. Try again.', true);
  else say(s.locked ? 'Too many wrong codes. Wait 30 seconds.' : 'That code was not accepted.', true);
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
  const code = load();
  if (code) return signIn(code);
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
$('forget').addEventListener('click', () => { save(''); device?.gatt.disconnect(); });

if (!navigator.bluetooth) {
  $('connect').disabled = true;
  say('This browser has no Web Bluetooth. Use Chrome on Android, or Chrome or Edge on a computer.', true);
}
if ('serviceWorker' in navigator) navigator.serviceWorker.register('./sw.js').catch(() => {});
