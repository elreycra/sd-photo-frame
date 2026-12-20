// Uploads that go wrong, and uploads at the same time. These write to the
// network by hand, because a normal client does not let you break off half way.

import assert from "node:assert/strict";
import { randomBytes } from "node:crypto";
import { connect } from "node:net";
import { test } from "node:test";
import { setTimeout as wait } from "node:timers/promises";
import { randomToken, startMailbox, storedBytes } from "./helpers.js";

const { url, newBox } = await startMailbox();

/** Opens a connection, sends the start of an upload, and lets the test go on from there. */
async function upload(box, ...headers) {
  const socket = connect(url.port, url.hostname);
  const answer = new Promise((resolve) => {
    let text = "";
    const isWhole = () => {
      const [head, body] = text.split("\r\n\r\n");
      return body?.length >= Number(/Content-Length: (\d+)/i.exec(head)?.[1]);
    };
    socket.on("data", (data) => ((text += data), isWhole() && resolve(text)));
    socket.on("close", () => resolve(text));
    socket.on("error", () => {});
  });
  const lines = [`POST ${box.items} HTTP/1.1`, `Host: ${url.host}`, `Authorization: Bearer ${box.sender}`, ...headers];
  socket.write(`${lines.join("\r\n")}\r\n\r\n`);
  const send = (data) => new Promise((resolve) => socket.write(data, resolve));
  const sendChunk = async (data) => {
    await send(`${data.length.toString(16)}\r\n`);
    await send(data);
    await send("\r\n");
  };
  return { socket, answer, send, sendChunk };
}

const isEmpty = async (box) => {
  assert.deepEqual(await box.list(), []);
  assert.deepEqual(await box.sql("SELECT COUNT(*) AS n FROM pieces"), [{ n: 0 }]);
};

test("an upload that breaks off leaves nothing behind", async () => {
  const box = await newBox();
  const photo = randomBytes(3_000_000);
  for (const headers of [["Content-Length: 3000000"], ["Transfer-Encoding: chunked"]]) {
    for (let i = 0; i < 10; i++) {
      const { socket, send, sendChunk } = await upload(box, ...headers);
      await (headers[0].startsWith("Content") ? send : sendChunk)(photo.subarray(0, 2_000_000));
      await wait(20);
      socket.destroy();
    }
  }
  await wait(300);
  await isEmpty(box);
  assert.ok(!storedBytes().includes(photo.subarray(0, 64)), "not one byte reached the disk");

  const { json } = await box.send(photo);
  assert.ok((await box.get(json.id)).bytes.equals(photo), "the next try works");
  await box.delete();
});

test("an upload that gets too long is stopped, without waiting for its end", async () => {
  const box = await newBox();
  // It names no length, sends one byte too many, and never says that it is done.
  const { socket, answer, sendChunk } = await upload(box, "Transfer-Encoding: chunked");
  for (let i = 0; i < 10; i++) await sendChunk(randomBytes(500_000));
  await sendChunk(randomBytes(1));
  const text = await answer;
  assert.match(text, /^HTTP\/1.1 413 /);
  assert.match(text, /too_large/);
  socket.destroy();
  await isEmpty(box);
  await box.delete();
});

test("two uploads at once do not mix", async () => {
  const box = await newBox();
  const photos = [randomBytes(3_000_000), randomBytes(2_200_000)];
  const uploads = await Promise.all(photos.map((photo) => upload(box, `Content-Length: ${photo.length}`)));
  // A bit of one, a bit of the other, until both are done.
  for (let at = 0; at < 3_000_000; at += 100_000) {
    for (const [i, { send }] of uploads.entries()) {
      const part = photos[i].subarray(at, at + 100_000);
      if (part.length) await send(part);
    }
  }
  for (const [i, { answer, socket }] of uploads.entries()) {
    const text = await answer;
    assert.match(text, /^HTTP\/1.1 201 /);
    const { id } = JSON.parse(/\{.*\}/.exec(text)[0]);
    assert.ok((await box.get(id)).bytes.equals(photos[i]));
    socket.destroy();
  }
  assert.equal((await box.list()).length, 2);
  await box.delete();
});

test("a reset also stops an upload that has already started", async () => {
  const box = await newBox();
  const { socket, answer, send } = await upload(box, "Content-Length: 200000");
  await send(randomBytes(100_000));
  await wait(100);
  box.sender = randomToken();
  await box.setTokens();
  await send(randomBytes(100_000));
  assert.match(await answer, /^HTTP\/1.1 401 /);
  socket.destroy();
  await isEmpty(box);
  await box.delete();
});
