// Every call of section 4 in docs/interfaces.md, and every error word.

import assert from "node:assert/strict";
import { randomBytes } from "node:crypto";
import { describe, test } from "node:test";
import { PASSWORD, randomToken, sha256, startMailbox, storedBytes } from "./helpers.js";

const { call, newBox } = await startMailbox();

const is = (answer, status, code) => {
  assert.equal(answer.status, status);
  assert.equal(answer.json?.error?.code, code);
  if (code) assert.equal(typeof answer.json.error.message, "string");
};

describe("a photo's way through the mailbox", () => {
  test("send, list, download, delete", async () => {
    const box = await newBox();
    assert.equal(box.made.status, 204);
    const photo = randomBytes(2_500_000); // three pieces

    const sent = await box.send(photo);
    assert.equal(sent.status, 201);
    assert.deepEqual(Object.keys(sent.json), ["id"]);
    const { id } = sent.json;

    const list = await call("GET", box.items, box.frame);
    assert.equal(list.status, 200);
    assert.equal(list.headers.get("Cache-Control"), "no-store");
    assert.deepEqual(Object.keys(list.json), ["items"]);
    const [item] = list.json.items;
    assert.deepEqual(Object.keys(item), ["id", "bytes", "addedAt"]);
    assert.equal(item.id, id);
    assert.equal(item.bytes, 2_500_000);
    assert.match(item.addedAt, /^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ$/);
    assert.ok(Math.abs(Date.parse(item.addedAt) - Date.now()) < 60_000);

    const pieces = await box.sql("SELECT length(data) AS length FROM pieces ORDER BY number");
    assert.deepEqual(pieces.map((piece) => piece.length), [1_000_000, 1_000_000, 500_000]);

    const download = await box.get(id);
    assert.equal(download.status, 200);
    assert.equal(download.headers.get("Content-Length"), "2500000");
    assert.ok(download.bytes.equals(photo));

    assert.equal((await box.remove(id)).status, 204);
    assert.equal((await box.remove(id)).status, 204, "deleting twice is fine");
    is(await box.get(id), 404, "not_found");
    assert.deepEqual(await box.list(), []);
    assert.deepEqual(await box.sql("SELECT id FROM pieces"), []);
    await box.delete();
  });

  test("the list is oldest first, and 100 at most", async () => {
    const box = await newBox();
    const ids = [];
    for (let i = 0; i < 103; i++) ids.push((await box.send(`photo ${i}`)).json.id);
    assert.deepEqual((await box.list()).map((item) => item.id), ids.slice(0, 100));
    for (const id of ids.slice(0, 100)) await box.remove(id);
    assert.deepEqual((await box.list()).map((item) => item.id), ids.slice(100));
    await box.delete();
  });

  test("an empty photo is refused", async () => {
    const box = await newBox();
    is(await box.send(""), 400, "bad_request");
    is(await box.send(undefined), 400, "bad_request");
    await box.delete();
  });
});

describe("who may do what", () => {
  test("every key opens only its own calls", async () => {
    const box = await newBox();
    const other = await newBox();
    const { id } = (await box.send("a photo")).json;
    const hashes = JSON.stringify({ sender: sha256("a"), frame: sha256("b") });
    const calls = [
      ["POST", box.items, "sender", "another photo"],
      ["GET", box.items, "frame"],
      ["GET", `${box.items}/${id}`, "frame"],
      ["DELETE", `${box.items}/${id}`, "frame"],
      ["PUT", `/v1/box/${box.name}/tokens`, "owner", hashes],
      ["DELETE", `/v1/box/${box.name}`, "owner"],
    ];
    const wrongKeys = {
      sender: box.sender, frame: box.frame, owner: PASSWORD,
      "the other box's sender": other.sender, "the other box's frame": other.frame,
      "a hash instead of a token": sha256(box.frame), nonsense: "nonsense", nothing: undefined, empty: "",
    };
    let address = 0;
    for (const [method, path, who, body] of calls) {
      for (const [name, key] of Object.entries(wrongKeys)) {
        if (name === who) continue;
        const answer = await call(method, path, key, body, { "CF-Connecting-IP": `192.0.2.${address++}` });
        assert.equal(answer.status, 401, `${method} with ${name}`);
        assert.equal(answer.json.error.code, "bad_token");
      }
    }
    assert.equal((await box.list()).length, 1, "nothing was added or deleted");
    await box.delete();
    await other.delete();
  });

  test("a stranger cannot tell an unknown box from a wrong token", async () => {
    const box = await newBox();
    const { id } = (await box.send("a photo")).json;
    let address = 0; // a new one each time, because wrong passwords are counted
    const seen = async (name, [method, rest, body]) => {
      const from = { "CF-Connecting-IP": `198.51.100.${address++}` };
      const answer = await call(method, `/v1/box/${name}${rest}`, "wrong", body, from);
      const headers = Object.fromEntries(answer.headers);
      delete headers.date;
      return { status: answer.status, headers, body: answer.bytes.toString() };
    };
    const calls = [
      ["POST", "/items", "x"], ["GET", "/items"], ["GET", `/items/${id}`], ["DELETE", `/items/${id}`],
      ["PUT", "/tokens", "{}"], ["DELETE", ""],
    ];
    for (const one of calls) {
      const real = await seen(box.name, one);
      assert.equal(real.status, 401);
      assert.deepEqual(await seen(randomToken(), one), real);
      assert.deepEqual(await seen("x", one), real, "also when the name is too short");
    }
    await box.delete();
  });

  test("only hashes of the tokens are stored", async () => {
    const box = await newBox();
    await box.send("a photo");
    const stored = storedBytes();
    assert.ok(stored.includes(sha256(box.sender)), "the test looks in the right place");
    assert.ok(!stored.includes(box.sender));
    assert.ok(!stored.includes(box.frame));
    assert.ok(!stored.includes(PASSWORD));
    await box.delete();
  });
});

describe("the owner's calls", () => {
  test("new tokens block the old ones and keep the waiting photos", async () => {
    const box = await newBox();
    const { id } = (await box.send("a waiting photo")).json;
    const old = { sender: box.sender, frame: box.frame };
    box.sender = randomToken();
    box.frame = randomToken();
    assert.equal((await box.setTokens()).status, 204);

    is(await box.send("x", old.sender), 401, "bad_token");
    is(await call("GET", box.items, old.frame), 401, "bad_token");
    is(await call("GET", `${box.items}/${id}`, old.frame), 401, "bad_token");
    is(await call("DELETE", `${box.items}/${id}`, old.frame), 401, "bad_token");

    assert.deepEqual((await box.list()).map((item) => item.id), [id]);
    assert.equal((await box.get(id)).bytes.toString(), "a waiting photo");
    assert.equal((await box.send("a new photo")).status, 201);
    await box.delete();
  });

  test("hashes may be in capitals, and unknown fields are ignored", async () => {
    const box = await newBox();
    const body = JSON.stringify({ sender: sha256("s").toUpperCase(), frame: sha256("f"), later: 1 });
    assert.equal((await call("PUT", `/v1/box/${box.name}/tokens`, PASSWORD, body)).status, 204);
    assert.equal((await box.send("a photo", "s")).status, 201);
    await box.delete();
  });

  test("wrong tokens are refused and change nothing", async () => {
    const box = await newBox();
    const good = sha256("good");
    for (const body of [
      undefined, "", "no json", "null", "[]", "{}", JSON.stringify({ sender: good }), JSON.stringify({ sender: good, frame: 5 }),
      JSON.stringify({ sender: good, frame: "short" }), JSON.stringify({ sender: good, frame: `${good}00` }),
      JSON.stringify({ sender: good, frame: good }), "x".repeat(20_000),
    ]) {
      is(await call("PUT", `/v1/box/${box.name}/tokens`, PASSWORD, body), 400, "bad_request");
    }
    assert.equal((await box.send("a photo")).status, 201);
    await box.delete();
  });

  test("a box name has to be 16 bytes or more", async () => {
    const body = JSON.stringify({ sender: sha256("a"), frame: sha256("b") });
    for (const name of ["living-room", "a".repeat(21), `${"a".repeat(30)}.`, "a".repeat(101)]) {
      is(await call("PUT", `/v1/box/${name}/tokens`, PASSWORD, body), 400, "bad_request");
    }
  });

  test("removing a box removes everything in it", async () => {
    const box = await newBox();
    const photo = randomBytes(1000);
    await box.send(photo);
    assert.ok(storedBytes().includes(photo.subarray(0, 100)), "it was there");
    assert.equal((await box.delete()).status, 204);
    assert.equal((await box.delete()).status, 204, "removing twice is fine");
    is(await call("GET", box.items, box.frame), 401, "bad_token");
    is(await box.send("x"), 401, "bad_token");
    assert.equal((await box.setTokens()).status, 204);
    assert.deepEqual(await box.list(), [], "a new box with the same name starts empty");
    await box.delete();
  });
});

test("everything else is not found", async () => {
  const name = randomToken();
  for (const [method, path] of [
    ["GET", "/v1"], ["GET", "/v1/"], ["GET", "/v1/box"], ["GET", `/v1/box/${name}`], ["POST", `/v1/box/${name}/tokens`],
    ["GET", `/v1/box/${name}/tokens`], ["PUT", `/v1/box/${name}/items`], ["GET", `/v1/box/${name}/items/a/b`],
    ["GET", `/v1/box/${name}/items/`], ["POST", "/"], ["GET", "/favicon.ico"], ["GET", "/v2/box"], ["OPTIONS", `/v1/box/${name}/items`],
  ]) {
    is(await call(method, path, PASSWORD), 404, "not_found");
  }
});
