// One photo all the way: locked like the app does it, through the mailbox, and
// opened like the frame does it. The format is section 5 of docs/interfaces.md,
// and the examples are the shared ones that the app and the firmware use too.

import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";
import { startMailbox, storedBytes } from "./helpers.js";

const { newBox } = await startMailbox();
const vectors = JSON.parse(readFileSync(new URL("../../docs/test-vectors/envelope.json", import.meta.url)));
const bytes = (text) => Buffer.from(text, "base64url");
const VERSION = Buffer.from([1]);
const aes = (iv) => ({ name: "AES-GCM", iv, additionalData: VERSION, tagLength: 128 });
const importKey = (key) => crypto.subtle.importKey("raw", key, "AES-GCM", false, ["encrypt", "decrypt"]);

async function lock(key, iv, json, photo) {
  const length = Buffer.alloc(4);
  length.writeUInt32BE(Buffer.byteLength(json));
  const content = Buffer.concat([length, Buffer.from(json), photo]);
  return Buffer.concat([VERSION, iv, Buffer.from(await crypto.subtle.encrypt(aes(iv), await importKey(key), content))]);
}

async function unlock(key, item) {
  assert.equal(item[0], 1);
  const content = Buffer.from(await crypto.subtle.decrypt(aes(item.subarray(1, 13)), await importKey(key), item.subarray(13)));
  const end = 4 + content.readUInt32BE(0);
  return { json: content.subarray(4, end).toString(), photo: content.subarray(end) };
}

const photo = bytes(vectors.photo);

test("a photo arrives unchanged, and the mailbox never has it in the open", async () => {
  const box = await newBox();
  for (const example of vectors.cases.filter((one) => one.expect === "ok")) {
    const item = await lock(bytes(example.key), bytes(example.iv), example.json, photo);
    assert.ok(item.equals(bytes(example.item)), `${example.name}: locked exactly like the shared example`);

    const { id } = (await box.send(item)).json;
    const stored = storedBytes();
    assert.ok(stored.includes(item.subarray(0, 200)), "the test looks in the right place");
    for (let at = 0; at + 16 <= photo.length; at += 16) {
      assert.ok(!stored.includes(photo.subarray(at, at + 16)), "a part of the photo is readable");
    }
    assert.ok(!stored.includes(bytes(example.key)));
    assert.ok(!stored.includes(example.key));
    if (example.json.length > 10) assert.ok(!stored.includes(example.json), "the caption is readable");

    const opened = await unlock(bytes(example.key), (await box.get(id)).bytes);
    assert.ok(opened.photo.equals(photo));
    assert.equal(opened.json, example.json);
    await box.remove(id);
  }
  await box.delete();
});

test("the mailbox hands back damaged items as they are, the frame refuses them", async () => {
  const box = await newBox();
  for (const example of vectors.cases.filter((one) => one.expect === "auth_failed")) {
    const item = bytes(example.item);
    const { id } = (await box.send(item)).json;
    const back = (await box.get(id)).bytes;
    assert.ok(back.equals(item));
    await assert.rejects(unlock(bytes(example.key), back), example.name);
  }
  await box.delete();
});
