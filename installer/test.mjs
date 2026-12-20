import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { existsSync, readFileSync } from "node:fs";
import { test } from "node:test";
import { emptySettings, explain, isWhole, pickBuild, problem, progress } from "./builds.js";

const here = (path) => new URL(path, import.meta.url);

test("picks the program by the version of the chip", () => {
  const manifest = { builds: [{ name: "old", minRevision: 100, maxRevision: 299 }, { name: "new", minRevision: 300, maxRevision: 399 }] };
  for (const [revision, name] of [[100, "old"], [103, "old"], [299, "old"], [300, "new"], [301, "new"]])
    assert.equal(pickBuild(manifest, revision).name, name);
  for (const revision of [0, 99, 400]) assert.equal(pickBuild(manifest, revision), undefined);
});

test("a damaged download is noticed", async () => {
  const bytes = new TextEncoder().encode("photo frame");
  const hash = createHash("sha256").update(bytes).digest("hex");
  assert.equal(await isWhole(bytes, hash), true);
  assert.equal(await isWhole(bytes.slice(1), hash), false);
});

test("progress goes from 0 to 1 over all files", () => {
  const sizes = [100, 300];
  assert.equal(progress(sizes, 0, 0, 50), 0);
  assert.equal(progress(sizes, 0, 50, 50), 0.25);
  assert.equal(progress(sizes, 1, 60, 120), 0.625);
  assert.equal(progress(sizes, 1, 120, 120), 1);
});

test("forgetting the settings writes empty flash", () => {
  const { address, data } = emptySettings({ offset: 4096, size: 8 });
  assert.equal(address, 4096);
  assert.deepEqual([...data], Array(8).fill(255));
});

test("errors are explained in plain words", () => {
  assert.match(explain(Object.assign(new Error("x"), { name: "NotFoundError" })), /No line was chosen/);
  assert.match(explain(new Error("Failed to connect with the device")), /BOOT/);
  assert.match(explain(new Error("The device has been lost.")), /cable/);
  assert.equal(explain(problem("Say this.")), "Say this.");
  assert.match(explain(new Error("0x1234")), /Press Install again/);
});

test("the software in firmware/ is complete and does not touch the settings", { skip: !existsSync(here("firmware/manifest.json")) }, () => {
  const manifest = JSON.parse(readFileSync(here("firmware/manifest.json")));
  const settings = [manifest.settings.offset, manifest.settings.offset + manifest.settings.size];
  assert.equal(manifest.builds.length, 2);
  for (const build of manifest.builds) {
    const used = [];
    for (const { file, offset, sha256 } of build.parts) {
      const bytes = readFileSync(here(`firmware/${file}`));
      assert.equal(createHash("sha256").update(bytes).digest("hex"), sha256, file);
      used.push([offset, offset + bytes.length, file]);
    }
    used.push([...settings, "settings"]);
    used.sort((a, b) => a[0] - b[0]);
    for (let i = 1; i < used.length; i++) assert.ok(used[i - 1][1] <= used[i][0], `${used[i - 1][2]} runs into ${used[i][2]}`);
  }
});
