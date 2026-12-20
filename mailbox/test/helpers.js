// Starts the real mailbox on this computer, with Cloudflare's own runtime, real
// HTTP and real SQLite storage. Nothing here talks to Cloudflare.

import { createHash, randomBytes } from "node:crypto";
import { mkdtempSync, readdirSync, readFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { after } from "node:test";
import { fileURLToPath } from "node:url";

// The runtime keeps its storage in the temporary folder. With a folder of our
// own, a test can read everything that was really written to the disk.
const folder = mkdtempSync(join(tmpdir(), "mailbox-test-"));
Object.assign(process.env, { TMPDIR: folder, TMP: folder, TEMP: folder });
Object.assign(process.env, { WRANGLER_SEND_METRICS: "false", WRANGLER_WRITE_LOGS: "false", CLOUDFLARE_CF_FETCH_ENABLED: "false" });
process.on("exit", () => rmSync(folder, { recursive: true, force: true }));
const { createTestHarness } = await import("wrangler");

export const PASSWORD = "a password just for tests";

export async function startMailbox(password = PASSWORD) {
  const configPath = fileURLToPath(new URL("../wrangler.jsonc", import.meta.url));
  const server = createTestHarness({ workers: [{ configPath, secrets: { MAILBOX_PASSWORD: password } }] });
  const { url } = await server.listen();
  after(() => server.close());

  /** One request. Gives the status, the headers, and the body as JSON or bytes. */
  async function call(method, path, token, body, headers = {}) {
    if (token !== undefined) headers.Authorization = `Bearer ${token}`;
    const answer = await fetch(new URL(path, url), {
      method, body, headers, duplex: "half", signal: AbortSignal.timeout(20_000),
    });
    const bytes = Buffer.from(await answer.arrayBuffer());
    const isJson = answer.headers.get("Content-Type")?.startsWith("application/json");
    return { status: answer.status, headers: answer.headers, bytes, json: isJson ? JSON.parse(bytes) : undefined };
  }

  /** Makes a new box, the way a frame does it. */
  async function newBox() {
    const box = { name: randomToken(), sender: randomToken(), frame: randomToken() };
    box.items = `/v1/box/${box.name}/items`;
    box.setTokens = (sender = box.sender, frame = box.frame) =>
      call("PUT", `/v1/box/${box.name}/tokens`, password, JSON.stringify({ sender: sha256(sender), frame: sha256(frame) }));
    box.send = (photo, token = box.sender) => call("POST", box.items, token, photo);
    box.list = async () => (await call("GET", box.items, box.frame)).json.items;
    box.get = (id) => call("GET", `${box.items}/${id}`, box.frame);
    box.remove = (id) => call("DELETE", `${box.items}/${id}`, box.frame);
    box.delete = () => call("DELETE", `/v1/box/${box.name}`, password);
    /** Runs SQL inside the box, to look at the storage or to fill it quickly. */
    box.sql = async (...query) =>
      (await server.getWorker().getDurableObjectStorage("BOX", { name: box.name })).exec(...query);
    box.made = await box.setTokens();
    return box;
  }

  return { url, call, newBox };
}

export const randomToken = () => randomBytes(32).toString("base64url");
export const sha256 = (text) => createHash("sha256").update(text).digest("hex");

/** Everything the mailbox has on the disk right now, as one long row of bytes. */
export function storedBytes() {
  const files = readdirSync(folder, { recursive: true, withFileTypes: true }).filter((entry) => entry.isFile());
  return Buffer.concat(files.map((file) => readFileSync(join(file.parentPath, file.name))));
}

/** Waits until `check` gives something true. */
export async function until(check) {
  for (let i = 0; i < 100; i++) {
    if (await check()) return;
    await new Promise((resolve) => setTimeout(resolve, 50));
  }
  throw new Error("It did not happen within 5 seconds");
}
