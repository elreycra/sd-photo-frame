// A sender with an old invite must be told so, also when the photo is large.

import assert from "node:assert/strict";
import { randomBytes } from "node:crypto";
import { test } from "node:test";
import { randomToken, startMailbox } from "./helpers.js";

const { newBox, call } = await startMailbox();

test("a large photo with a blocked invite always gets an answer", async () => {
  const box = await newBox();
  for (const size of [1_500_000, 4_500_000])
    for (let i = 0; i < 12; i++) {
      const { status, json } = await box.send(randomBytes(size), randomToken());
      assert.equal(status, 401);
      assert.equal(json.error.code, "bad_token");
    }
  assert.deepEqual(await box.list(), []);
});

test("a large photo to an address that does not exist gets an answer", async () => {
  for (let i = 0; i < 6; i++)
    assert.equal((await call("POST", "/v1/nothing", randomToken(), randomBytes(4_500_000))).status, 404);
});
