import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createHmac } from 'node:crypto';
import { readFileSync } from 'node:fs';
import * as P from '../proto.js';

const header = readFileSync(new URL('../../src/bleproto.h', import.meta.url), 'utf8');

test('the ids and the code alphabet match the firmware', () => {
  for (const [name, value] of [['SERVICE', P.SERVICE], ['CHALLENGE', P.CHALLENGE], ['COMMAND', P.COMMAND], ['STATUS', P.STATUS]]) {
    assert.match(header, new RegExp(`BLEP_${name}_UUID\\s+"${value}"`));
  }
  assert.ok(header.includes('"23456789ABCDEFGHJKLMNPQRSTUVWXYZ"'));
});

test('codes are cleaned up and checked', () => {
  assert.equal(P.cleanCode(' abcd-efgh jklm '), 'ABCDEFGHJKLM');
  assert.equal(P.cleanCode('ABCD-EFGH-JKL0'), null);
  assert.equal(P.cleanCode('ABCD'), null);
});

test('commands are little endian and clamped', () => {
  assert.deepEqual([...P.timerStart(1500)], [2, 0xdc, 0x05, 0, 0]);
  assert.deepEqual([...P.timerStart(1)], [2, 60, 0, 0, 0]);
  assert.deepEqual([...P.brightness(1)], [5, 10]);
  assert.deepEqual([...P.timerToggle()], [3]);
});

test('sign-in sends the first 16 bytes of the HMAC', async () => {
  const nonce = Uint8Array.from({ length: 16 }, (_, i) => i);
  const msg = await P.authMessage('ABCDEFGHJKLM', nonce);
  const want = createHmac('sha256', 'ABCDEFGHJKLM').update(nonce).digest().subarray(0, 16);
  assert.equal(msg[0], 1);
  assert.deepEqual(Buffer.from(msg.subarray(1)), want);
});

test('passkey messages fit in packets and carry each field with its length', () => {
  const msgs = P.blobMessages(P.PASSKEY_ASSERT, [new Uint8Array(37).fill(1), new Uint8Array(3).fill(2)]);
  assert.deepEqual([...msgs[0]], [8]);
  assert.deepEqual([...msgs.at(-1)], [10]);
  assert.ok(msgs.every((m) => m.length <= 20));
  const blob = msgs.slice(1, -1).flatMap((m) => [...m.subarray(1)]);
  assert.equal(blob.length, 2 + 37 + 2 + 3);
  assert.deepEqual(blob.slice(39, 41), [3, 0]);
});

test('status decodes', () => {
  const b = new DataView(new ArrayBuffer(12));
  [1, 3, 1].forEach((v, i) => b.setUint8(i, v));
  b.setUint32(3, 1500, true);
  b.setUint32(7, 61, true);
  b.setUint8(11, 200);
  assert.deepEqual(P.decodeStatus(b), { authed: true, timeValid: true, locked: false, hasPasskey: false, passkeySaved: false, timer: 'running', duration: 1500, remaining: 61, bright: 200 });
  b.setUint8(0, 9);
  assert.equal(P.decodeStatus(b), null);
  assert.equal(P.formatTime(3661), '1:01:01');
});
