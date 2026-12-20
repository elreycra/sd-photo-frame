// The page that opens an invite. This checks what the server sends, and runs the
// page's own script with a pretend browser.

import assert from "node:assert/strict";
import { test } from "node:test";
import { runInNewContext } from "node:vm";
import { startMailbox } from "./helpers.js";

const { call } = await startMailbox();
const answer = await call("GET", "/");
const html = answer.bytes.toString();
const script = /<script nonce="[^"]+">(.*)<\/script>/s.exec(html)[1];

/** Opens the page at an address, and gives what a person would see. */
function open(host, hash) {
  const parts = Object.fromEntries(["open", "invite", "broken", "nothing"].map((id) => [id, { id }]));
  const reload = [];
  const location = { host, hash };
  runInNewContext(script, {
    location, URLSearchParams, encodeURIComponent,
    document: { getElementById: (id) => parts[id] },
    addEventListener: (event, run) => event === "hashchange" && reload.push(run),
  });
  const look = () => ({ link: parts.open.href, shown: ["invite", "broken", "nothing"].filter((id) => !parts[id].hidden) });
  return { ...look(), goTo: (next) => ((location.hash = next), reload.forEach((run) => run()), look()) };
}

test("it is a page, with strict rules for the browser", () => {
  assert.equal(answer.status, 200);
  assert.equal(answer.headers.get("Content-Type"), "text/html; charset=utf-8");
  assert.equal(answer.headers.get("Referrer-Policy"), "no-referrer");
  const rules = answer.headers.get("Content-Security-Policy");
  const nonce = /script-src 'nonce-([0-9a-f-]{36})'/.exec(rules)[1];
  assert.ok(rules.startsWith("default-src 'none';"));
  assert.doesNotMatch(rules, /unsafe|https?:|\*/);
  assert.equal(html.match(/<script/g).length, 1);
  assert.ok(html.includes(`<script nonce="${nonce}">`) && html.includes(`<style nonce="${nonce}">`));
});

test("it loads nothing from elsewhere and sends nothing anywhere", async () => {
  assert.deepEqual([...new Set(html.match(/https?:\/\/[^"<\s]+/g))], ["https://github.com/elreycra/sd-photo-frame"]);
  assert.doesNotMatch(html, /<(img|iframe|form|object|embed)|@import|url\(/i);
  assert.doesNotMatch(script, /fetch|XMLHttp|sendBeacon|WebSocket|import|src|cookie|storage/i);
  const another = await call("GET", "/");
  assert.notEqual(another.headers.get("Content-Security-Policy"), answer.headers.get("Content-Security-Policy"), "a new word each time");
});

test("the button names the mailbox and carries the whole invite", () => {
  const invite = "b=AbCdEf_-0123456789abcd&t=sEnDeR_token-1&k=kEy_-x&d=1280x800";
  const seen = open("photo-mailbox.example.workers.dev", `#${invite}`);
  assert.deepEqual(seen.shown, ["invite"]);
  assert.equal(seen.link, `photoframe://join#u=photo-mailbox.example.workers.dev&${invite}`);
  assert.equal(open("localhost:8787", `#${invite}`).link, `photoframe://join#u=localhost%3A8787&${invite}`);
  // The same formula as in the interfaces.
  const location = { host: "localhost:8787", hash: `#${invite}` };
  assert.equal(open(location.host, location.hash).link,
    "photoframe://join#u=" + encodeURIComponent(location.host) + "&" + location.hash.slice(1));
});

test("without an invite, or with half of one, it says so", () => {
  assert.deepEqual(open("example.com", "").shown, ["nothing"]);
  assert.deepEqual(open("example.com", "#b=abc&t=def").shown, ["broken"]);
  assert.deepEqual(open("example.com", "#hello").shown, ["broken"]);
  const page = open("example.com", "");
  assert.deepEqual(page.goTo("#b=1&t=2&k=3").shown, ["invite"], "also when the address changes later");
  assert.equal(page.goTo("#b=1&t=2&k=4").link, "photoframe://join#u=example.com&b=1&t=2&k=4");
});
