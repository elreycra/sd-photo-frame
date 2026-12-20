// Which passwords the mailbox accepts, and what it says without a good one.

import assert from "node:assert/strict";
import { test } from "node:test";
import { passwordProblem } from "../src/mailbox.js";
import { startMailbox } from "./helpers.js";

// The first one has the value from .dev.vars.example, which must never work.
const { call, newBox } = await startMailbox("change-me");
const good = await startMailbox(`odd but fine: "'\\<>&~ !`);

test("16 to 200 characters from a US keyboard, no space at either end", () => {
  const allSigns = Array.from({ length: 95 }, (_, i) => String.fromCharCode(32 + i)).join("").trim();
  for (const good of ["a".repeat(16), "a".repeat(200), "five words from a book", "a  b".repeat(4), allSigns]) {
    assert.equal(passwordProblem(good), undefined, good);
  }
  for (const [bad, why] of [
    [undefined, /no password yet/],
    ["", /no password yet/],
    ["a".repeat(15), /shorter than 16/],
    ["a".repeat(201), /longer than 200/],
    ["contraseña muy segura", /without accents/],
    ["a smiley 🙂 is no good", /without accents/],
    ["a tab\tis not allowed", /without accents/],
    ["a new line at the end\n", /without accents/],
    [" a space at the start", /starts or ends with a space/],
    ["a space at the end ", /starts or ends with a space/],
  ]) {
    assert.match(passwordProblem(bad), why);
    assert.match(passwordProblem(bad), /npx wrangler secret put MAILBOX_PASSWORD/, "it says what to do");
  }
});

test("without a good password every call refuses to work and says why", async () => {
  const box = await newBox();
  for (const answer of [
    box.made, await box.send("x"), await call("GET", box.items, box.frame), await box.get("1"), await box.remove("1"),
    await box.delete(), await call("GET", "/v1/anything"),
  ]) {
    assert.equal(answer.status, 503);
    assert.equal(answer.json.error.code, "not_ready");
    assert.match(answer.json.error.message, /shorter than 16 characters.*npx wrangler secret put/);
  }
  const page = await call("GET", "/");
  assert.match(page.bytes.toString(), /shorter than 16 characters/, "the page says it too");
});

test("a password with all kinds of signs works", async () => {
  const box = await good.newBox();
  assert.equal(box.made.status, 204);
  assert.equal((await box.delete()).status, 204);
  assert.match((await good.call("GET", "/")).bytes.toString(), /This mailbox is ready/);
});
