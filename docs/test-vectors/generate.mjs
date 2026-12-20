// Makes envelope.json, the shared examples for section 5 of docs/interfaces.md.
//
//   node docs/test-vectors/generate.mjs           writes envelope.json
//   node docs/test-vectors/generate.mjs --check   only compares, for tests
//
// Needs Node 20 or newer and nothing else. It uses WebCrypto, the same
// functions the app uses in a browser.

import { readFileSync, writeFileSync } from 'node:fs';
import { createHash, webcrypto } from 'node:crypto';

const { subtle } = webcrypto;
const bytes = (...parts) => Buffer.concat(parts.map((p) => Buffer.from(p)));
const sha256 = (data) => createHash('sha256').update(data).digest();
const text = (data) => Buffer.from(data).toString('base64url');

// These two keys are published here, so they must never protect a real photo.
const KEY = Buffer.from(Array.from({ length: 32 }, (_, i) => i));
const OTHER_KEY = Buffer.from(KEY).fill(0xff, 31);

// A real 16 x 16 baseline JPEG, 4:2:0.
const JPEG = Buffer.from([
  '/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAA0JCgsKCA0LCgsODg0PEyAVExISEyccHhcgLikxMC4pLSwzOko+MzZGNywt',
  'QFdBRkxOUlNSMj5aYVpQYEpRUk//2wBDAQ4ODhMREyYVFSZPNS01T09PT09PT09PT09PT09PT09PT09PT09PT09PT09P',
  'T09PT09PT09PT09PT09PT09PT0//wAARCAAQABADASIAAhEBAxEB/8QAFQABAQAAAAAAAAAAAAAAAAAABQb/xAAYEAAC',
  'AwAAAAAAAAAAAAAAAAAABAUiMf/EABUBAQEAAAAAAAAAAAAAAAAAAAAC/8QAGhEAAgIDAAAAAAAAAAAAAAAAAAUDBCEx',
  'Yf/aAAwDAQACEQMRAD8AmFY7Ki6sdlRdWOyowrHZUqe90KmOsn//2Q==',
].join(''), 'base64');

const u32 = (n) => { const b = Buffer.alloc(4); b.writeUInt32BE(n); return b; };
// Fixed per case, so the file does not change each time. A real sender must use
// a new random IV for every photo: crypto.getRandomValues(new Uint8Array(12)).
const ivFor = (name) => sha256(`photo frame test vector ${name}`).subarray(0, 12);
const content = (json, photo = JPEG) => bytes(u32(Buffer.byteLength(json)), Buffer.from(json), photo);

async function seal(name, plain, { key = KEY, version = 1, aad = Buffer.from([version]) } = {}) {
  const iv = ivFor(name);
  const k = await subtle.importKey('raw', key, 'AES-GCM', false, ['encrypt']);
  const sealed = await subtle.encrypt({ name: 'AES-GCM', iv, additionalData: aad, tagLength: 128 }, k, plain);
  return bytes([version], iv, Buffer.from(sealed));
}

const cases = [];

async function good(name, what, json, meta) {
  const item = await seal(name, content(json));
  cases.push({
    name, what, expect: 'ok', key: text(KEY), iv: text(ivFor(name)), json, item: text(item),
    meta: { takenAt: '', caption: '', sender: '', ...meta },
  });
}

function bad(name, what, expect, item, key = KEY) {
  cases.push({ name, what, expect, key: text(key), item: text(item) });
}

function flip(item, index) {
  const copy = Buffer.from(item);
  copy[index < 0 ? copy.length + index : index] ^= 0x01;
  return copy;
}

await good('all-fields', 'the example from interfaces.md',
  '{"takenAt":"2026-12-20T15:30:12Z","caption":"","sender":"Ana"}',
  { takenAt: '2026-12-20T15:30:12Z', sender: 'Ana' });
await good('no-fields', 'every field is optional', '{}', {});
await good('unicode', 'text is UTF-8 and is not changed',
  JSON.stringify({ caption: 'Año nuevo 🎆 "¡olé!" \\ עברית\nline 2', sender: 'José 李' }),
  { caption: 'Año nuevo 🎆 "¡olé!" \\ עברית\nline 2', sender: 'José 李' });
await good('escaped-unicode', 'the same characters written as \\u escapes',
  '{"caption":"\\ud83c\\udf86 \\u00e9","sender":"\\u674e"}', { caption: '🎆 é', sender: '李' });
await good('unknown-fields', 'fields from a later version are ignored, also nested ones',
  '{"album":{"name":"x","tags":[1,2.5e3,null,true]},"sender":"Ana"}', { sender: 'Ana' });
await good('wrong-kind-of-field', 'a field of the wrong kind counts as missing',
  '{"takenAt":20261220,"caption":null,"sender":"Ana"}', { sender: 'Ana' });
await good('milliseconds', 'what Date.toISOString() writes. The fraction is dropped',
  '{"takenAt":"2026-12-20T15:30:12.345Z"}', { takenAt: '2026-12-20T15:30:12Z' });
await good('impossible-date', 'a date that does not exist counts as missing',
  '{"takenAt":"2026-02-30T15:30:12Z","sender":"Ana"}', { sender: 'Ana' });
await good('spaces-and-order', 'spaces and the order of fields do not matter',
  ' { "sender" : "Ana" ,\r\n\t"takenAt" : "2026-12-20T15:30:12Z" } ',
  { takenAt: '2026-12-20T15:30:12Z', sender: 'Ana' });

const whole = await seal('whole', content('{"sender":"Ana"}'));
bad('wrong-key', 'a valid item opened with another key', 'auth_failed', whole, OTHER_KEY);
bad('changed-iv', 'one bit changed in the IV', 'auth_failed', flip(whole, 1));
bad('changed-first-byte', 'one bit changed at the start of the ciphertext', 'auth_failed', flip(whole, 13));
bad('changed-last-byte', 'one bit changed at the end of the ciphertext', 'auth_failed', flip(whole, -17));
bad('changed-tag', 'one bit changed in the tag', 'auth_failed', flip(whole, -1));
bad('cut-short', 'the last byte is missing', 'auth_failed', whole.subarray(0, -1));
bad('cut-in-half', 'the download stopped half way', 'auth_failed', whole.subarray(0, whole.length >> 1));
bad('extra-byte', 'one byte too many', 'auth_failed', bytes(whole, [0]));
bad('version-byte-not-signed', 'sealed without the version byte as additional data', 'auth_failed',
  await seal('version-byte-not-signed', content('{}'), { aad: Buffer.alloc(0) }));
bad('version-0', 'version byte 0', 'bad_version', bytes([0], whole.subarray(1)));
bad('version-2', 'a later version, correctly sealed', 'bad_version',
  await seal('version-2', content('{}'), { version: 2 }));
bad('empty', 'no bytes at all', 'too_short', Buffer.alloc(0));
bad('one-byte-too-short', '28 bytes cannot hold version, IV and tag', 'too_short', whole.subarray(0, 28));

// Everything below is correctly sealed with the right key, but wrong inside.
const inside = async (name, what, plain) => bad(name, what, 'bad_format', await seal(name, plain));
await inside('nothing-inside', 'no content', Buffer.alloc(0));
await inside('length-cut', 'only 3 bytes of content', Buffer.from([0, 0, 0]));
await inside('json-longer-than-content', 'the JSON length is one more than what follows',
  bytes(u32(3 + JPEG.length), Buffer.from('{}'), JPEG));
await inside('json-length-huge', 'the largest JSON length', bytes([255, 255, 255, 255], Buffer.from('{}'), JPEG));
await inside('json-length-little-endian', 'the JSON length in the wrong byte order',
  bytes([2, 0, 0, 0], Buffer.from('{}'), JPEG));
await inside('json-empty', 'JSON of length 0. Without fields it has to be {}', bytes(u32(0), JPEG));
await inside('json-broken', 'JSON that is cut off', content('{"sender":"An'));
await inside('json-not-object', 'JSON, but a list', content('["Ana"]'));
await inside('json-bad-utf8', 'a byte that is not UTF-8',
  bytes(u32(15), Buffer.from('{"caption":"'), [0xff], Buffer.from('"}'), JPEG));
await inside('no-photo', 'JSON and then nothing', content('{}', Buffer.alloc(0)));

const out = `${JSON.stringify({
  about: 'Shared test vectors for docs/interfaces.md section 5. Made by generate.mjs, do not edit. ' +
    'All binary values are base64url without padding. The keys are public, never use them.',
  photo: text(JPEG),
  photoSha256: sha256(JPEG).toString('hex'),
  cases,
}, null, 1)}\n`;

const file = new URL('envelope.json', import.meta.url);
if (process.argv.includes('--check')) {
  if (readFileSync(file, 'utf8') !== out) {
    console.error('envelope.json does not match generate.mjs. Run it without --check.');
    process.exit(1);
  }
  console.log(`envelope.json matches generate.mjs, ${cases.length} cases`);
} else {
  writeFileSync(file, out);
  console.log(`wrote ${cases.length} cases`);
}
