// The phone's copy of src/bleproto.h: change both together.
export const SERVICE = '6b1d0001-5d3a-4c2e-9a57-2f4b8c1e7d90';
export const CHALLENGE = '6b1d0002-5d3a-4c2e-9a57-2f4b8c1e7d90';
export const COMMAND = '6b1d0003-5d3a-4c2e-9a57-2f4b8c1e7d90';
export const STATUS = '6b1d0004-5d3a-4c2e-9a57-2f4b8c1e7d90';

export const VERSION = 1;
export const F_AUTHED = 1, F_TIME_VALID = 2, F_LOCKED = 4;
export const TIMER = ['idle', 'running', 'paused', 'done'];

const ALPHABET = '23456789ABCDEFGHJKLMNPQRSTUVWXYZ';
const MAX_TIMER_S = 99 * 3600 + 59 * 60;

// Accepts the code as typed (any case, with or without dashes or spaces); returns null if it cannot be right.
export function cleanCode(text) {
  const c = String(text).toUpperCase().replace(/[\s-]/g, '');
  return c.length === 12 && [...c].every((ch) => ALPHABET.includes(ch)) ? c : null;
}

const byte = (op) => Uint8Array.of(op);
function u32(op, value) {
  const out = new Uint8Array(5);
  out[0] = op;
  new DataView(out.buffer).setUint32(1, value, true);
  return out;
}

export const timerStart = (seconds) => u32(2, Math.min(MAX_TIMER_S, Math.max(60, Math.round(seconds))));
export const timerToggle = () => byte(3);
export const timerReset = () => byte(4);
export const brightness = (v) => Uint8Array.of(5, Math.min(255, Math.max(10, Math.round(v))));
export const setTime = (unixSeconds) => u32(6, Math.floor(unixSeconds));

// The code itself never goes over the air: the buddy sends random bytes and gets back their HMAC.
export async function authMessage(code, nonce) {
  const key = await crypto.subtle.importKey('raw', new TextEncoder().encode(code),
    { name: 'HMAC', hash: 'SHA-256' }, false, ['sign']);
  const mac = new Uint8Array(await crypto.subtle.sign('HMAC', key, nonce));
  const out = new Uint8Array(17);
  out[0] = 1;
  out.set(mac.subarray(0, 16), 1);
  return out;
}

export function decodeStatus(view) {
  if (view.byteLength < 12 || view.getUint8(0) !== VERSION) return null;
  const flags = view.getUint8(1);
  return {
    authed: !!(flags & F_AUTHED),
    timeValid: !!(flags & F_TIME_VALID),
    locked: !!(flags & F_LOCKED),
    timer: TIMER[view.getUint8(2)] || 'idle',
    duration: view.getUint32(3, true),
    remaining: view.getUint32(7, true),
    bright: view.getUint8(11),
  };
}

export function formatTime(s) {
  const two = (n) => String(n).padStart(2, '0');
  const h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60;
  return h ? `${h}:${two(m)}:${two(s % 60)}` : `${two(m)}:${two(s % 60)}`;
}
