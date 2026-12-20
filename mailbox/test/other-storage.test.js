// The same rules with other storage and without Cloudflare, in plain Node.

import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { test } from "node:test";
import { answerItems, answerOwner, findCall, Guard } from "../src/mailbox.js";
import { MemoryDesk } from "./memory-store.js";

test("the rules run on any computer", async () => {
  const password = "a password just for tests";
  const desk = new MemoryDesk();
  const guard = new Guard();
  const ask = (method, path, token, body) => {
    const request = new Request(`http://mailbox.home${path}`, { method, body, headers: { Authorization: `Bearer ${token}` } });
    const call = findCall(request);
    return call.who === "owner" ? answerOwner(request, desk, password, guard) : answerItems(request, desk.open(call.box));
  };
  const sha256 = (text) => createHash("sha256").update(text).digest("hex");
  const box = `/v1/box/${"b".repeat(22)}`;

  assert.equal((await ask("GET", `${box}/items`, "frame")).status, 401);
  const tokens = JSON.stringify({ sender: sha256("sender"), frame: sha256("frame") });
  assert.equal((await ask("PUT", `${box}/tokens`, password, tokens)).status, 204);
  const { id } = await (await ask("POST", `${box}/items`, "sender", "a photo")).json();
  assert.equal((await (await ask("GET", `${box}/items`, "frame")).json()).items[0].id, id);
  assert.equal(await (await ask("GET", `${box}/items/${id}`, "frame")).text(), "a photo");
  assert.equal((await ask("DELETE", `${box}/items/${id}`, "frame")).status, 204);
  assert.equal((await ask("DELETE", box, password)).status, 204);
  assert.equal((await ask("GET", `${box}/items`, "frame")).status, 401);
});
