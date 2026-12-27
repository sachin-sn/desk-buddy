'use strict';
// The encrypted link between this helper and the buddy. The other end is src/linkcrypto.h.
const crypto = require('node:crypto');

const WINDOW_SEC = 60;

const deriveKey = token => crypto.createHash('sha256').update('desk-buddy-link-v1|' + token).digest();

function seal(key, label, data, { now = Date.now(), nonce = crypto.randomBytes(12) } = {}) {
  const c = crypto.createCipheriv('aes-256-gcm', key, nonce);
  c.setAAD(Buffer.from(label));
  const enc = Buffer.concat([c.update(JSON.stringify({ t: Math.floor(now / 1000), d: data }), 'utf8'), c.final(), c.getAuthTag()]);
  return JSON.stringify({ v: 1, n: nonce.toString('base64'), c: enc.toString('base64') });
}

// Returns a function that opens messages, refusing forged, old and repeated ones.
function createOpener(key, { now = Date.now } = {}) {
  const startedAt = Math.floor(now() / 1000) - 5;
  const seen = new Map();                                  // nonce -> time in the message
  return function open(label, env) {
    let msg, nonce;
    try {
      if (!env || env.v !== 1) throw new Error('not encrypted');
      nonce = Buffer.from(String(env.n), 'base64');
      const enc = Buffer.from(String(env.c), 'base64');
      if (nonce.length !== 12 || enc.length < 16) throw new Error('bad size');
      const d = crypto.createDecipheriv('aes-256-gcm', key, nonce);
      d.setAAD(Buffer.from(label));
      d.setAuthTag(enc.subarray(enc.length - 16));
      msg = JSON.parse(Buffer.concat([d.update(enc.subarray(0, enc.length - 16)), d.final()]).toString('utf8'));
    } catch (_) { return { ok: false, forged: true, error: 'wrong key or not an encrypted message' }; }
    const sec = Math.floor(now() / 1000);
    for (const [n, t] of seen) if (t < sec - WINDOW_SEC) seen.delete(n);
    const id = nonce.toString('base64');
    if (!(Math.abs(sec - msg.t) <= WINDOW_SEC) || msg.t < startedAt || seen.has(id)) {
      return { ok: false, error: 'old or repeated message (check the clocks)' };
    }
    seen.set(id, msg.t);
    return { ok: true, data: msg.d };
  };
}

module.exports = { WINDOW_SEC, deriveKey, seal, createOpener };
