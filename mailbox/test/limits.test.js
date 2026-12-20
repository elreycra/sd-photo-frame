// Sizes, numbers, days and guesses.

import assert from "node:assert/strict";
import { randomBytes } from "node:crypto";
import { test } from "node:test";
import { SqliteBox } from "../src/store.js";
import { PASSWORD, randomToken, sha256, startMailbox, until } from "./helpers.js";

const { call, newBox } = await startMailbox();
const DAY = 24 * 60 * 60 * 1000;

const isFull = (answer) => {
  assert.equal(answer.status, 507);
  assert.equal(answer.json.error.code, "box_full");
};

test("one photo: 5,000,000 bytes fit, one more does not", async () => {
  const box = await newBox();
  const largest = randomBytes(5_000_000);
  const { status, json } = await box.send(largest);
  assert.equal(status, 201);
  assert.ok((await box.get(json.id)).bytes.equals(largest));

  const tooLarge = await box.send(randomBytes(5_000_001));
  assert.equal(tooLarge.status, 413);
  assert.equal(tooLarge.json.error.code, "too_large");
  assert.equal((await box.list()).length, 1);
  assert.deepEqual(await box.sql("SELECT COUNT(*) AS n FROM pieces"), [{ n: 5 }]);
  await box.delete();
});

test("one box: 1,000 photos fit, one more does not", async () => {
  const box = await newBox();
  await box.sql(`WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 999)
    INSERT INTO items (id, bytes, added) SELECT 'old-' || i, 1, ${Date.now()} FROM n`);
  assert.equal((await box.send("number 1000")).status, 201);
  isFull(await box.send("number 1001"));
  await box.remove("old-1");
  assert.equal((await box.send("there is room again")).status, 201);
  await box.delete();
});

test("one box: 1 GB fits, one byte more does not", async () => {
  const box = await newBox();
  await box.sql("INSERT INTO items (id, bytes, added) VALUES ('large', 999999990, ?)", Date.now());
  isFull(await box.send("11 bytes...")); // 11 bytes
  assert.equal((await box.send("10 bytes..")).status, 201); // 10 bytes
  isFull(await box.send("1"));
  await box.delete();
});

test("five uploads for the last place: one gets it", async () => {
  const box = await newBox();
  await box.sql(`WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 999)
    INSERT INTO items (id, bytes, added) SELECT 'old-' || i, 1, ${Date.now()} FROM n`);
  const answers = await Promise.all([1, 2, 3, 4, 5].map(() => box.send(randomBytes(100_000))));
  assert.deepEqual(answers.map((answer) => answer.status).sort(), [201, 507, 507, 507, 507]);
  await box.delete();
});

test("a disk that is full counts as a full box", () => {
  // Cloudflare's free plan gives one object 1 GB, and SQLite needs a little of it.
  const sql = {
    exec(query) {
      if (query.startsWith("INSERT")) throw new Error("database or disk is full: SQLITE_FULL");
      return { one: () => ({ count: 1, total: 1 }) };
    },
  };
  const box = new SqliteBox({ sql, transactionSync: (run) => run() });
  assert.equal(box.add([new Uint8Array(10)], 0), undefined);
});

test("one mailbox: four boxes fit, a fifth does not", async () => {
  const boxes = [await newBox(), await newBox(), await newBox(), await newBox()];
  assert.deepEqual(boxes.map((box) => box.made.status), [204, 204, 204, 204]);
  const fifth = await newBox();
  assert.equal(fifth.made.status, 507);
  assert.equal(fifth.made.json.error.code, "too_many_boxes");
  assert.equal((await fifth.send("x")).status, 401, "it was not made");

  assert.equal((await boxes[0].setTokens()).status, 204, "the others still take new tokens");
  await boxes[0].delete();
  assert.equal((await fifth.setTokens()).status, 204, "now there is room");
  for (const box of [...boxes, fifth]) await box.delete();
});

test("photos are deleted after 30 days, by themselves", async () => {
  const box = await newBox();
  const old = (await box.send(randomBytes(1_500_000))).json.id;
  const younger = (await box.send("29 days old")).json.id;
  const today = (await box.send("of today")).json.id;
  await box.sql("UPDATE items SET added = ? WHERE id = ?", Date.now() - 30 * DAY - 1000, old);
  await box.sql("UPDATE items SET added = ? WHERE id = ?", Date.now() - 29 * DAY, younger);

  // The frame looks in. That moves the real alarm to the right time, which is
  // now. After that only the alarm itself can delete anything.
  await box.list();
  await until(async () => (await box.sql("SELECT id FROM items")).length === 2);
  assert.deepEqual((await box.sql("SELECT id FROM items ORDER BY number")).map((item) => item.id), [younger, today]);
  assert.deepEqual((await box.sql("SELECT DISTINCT id FROM pieces")).map((piece) => piece.id).sort(), [younger, today].sort());

  // The alarm set itself again for the next photo.
  await box.sql("UPDATE items SET added = ? WHERE id = ?", Date.now() - 31 * DAY, younger);
  await box.list();
  await until(async () => (await box.sql("SELECT id FROM items")).length === 1);
  assert.deepEqual((await box.list()).map((item) => item.id), [today]);
  await box.delete();
});

test("after 5 wrong passwords an address has to wait, others do not", async () => {
  const name = randomToken();
  const body = JSON.stringify({ sender: sha256("a"), frame: sha256("b") });
  const ask = (password, address) =>
    call("PUT", `/v1/box/${name}/tokens`, password, body, { "CF-Connecting-IP": address });

  for (let i = 0; i < 5; i++) assert.equal((await ask(`wrong ${i}`, "203.0.113.5")).status, 401);
  const slowed = await ask("wrong again", "203.0.113.5");
  assert.equal(slowed.status, 429);
  assert.equal(slowed.json.error.code, "slow_down");
  assert.equal(slowed.headers.get("Retry-After"), "60");
  assert.equal((await ask(PASSWORD, "203.0.113.5")).status, 429, "also with the right one");
  assert.equal((await ask(PASSWORD, "203.0.113.6")).status, 204, "the owner is somewhere else");

  // Four wrong ones and then the right one: the count starts again.
  for (let round = 0; round < 3; round++) {
    for (let i = 0; i < 4; i++) assert.equal((await ask("wrong", "203.0.113.7")).status, 401);
    assert.equal((await ask(PASSWORD, "203.0.113.7")).status, 204);
  }
  await call("DELETE", `/v1/box/${name}`, PASSWORD);
});
