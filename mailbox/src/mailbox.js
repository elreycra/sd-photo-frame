// The rules of the mailbox: who may do what, and what every call answers.
// The contract is section 4 of docs/interfaces.md.
//
// Nothing in this file knows about Cloudflare. It only needs a place to keep
// things, which is described in store.js. So it also runs on a home server.

import * as limits from "./limits.js";

// ---------------------------------------------------------------- the calls

const CALLS = [
  ["POST", /^\/v1\/box\/([^/]+)\/items$/, "sender", addItem],
  ["GET", /^\/v1\/box\/([^/]+)\/items$/, "frame", listItems],
  ["GET", /^\/v1\/box\/([^/]+)\/items\/([^/]+)$/, "frame", getItem],
  ["DELETE", /^\/v1\/box\/([^/]+)\/items\/([^/]+)$/, "frame", removeItem],
  ["PUT", /^\/v1\/box\/([^/]+)\/tokens$/, "owner", setTokens],
  ["DELETE", /^\/v1\/box\/([^/]+)$/, "owner", removeBox],
];

/** Finds out which call a request is. Undefined if there is no such call. */
export function findCall(request) {
  const path = new URL(request.url).pathname;
  for (const [method, pattern, who, run] of CALLS) {
    const match = request.method === method && pattern.exec(path);
    if (match) return { who, run, box: match[1], id: match[2] };
  }
}

/** Answers a call from a sender or a frame. `store` is the box it is about. */
export async function answerItems(request, store) {
  const call = findCall(request);
  const hash = await sha256(tokenOf(request));
  // A box that does not exist answers exactly like a wrong token.
  if (!isToken(hash, await store.tokens(), call.who)) return refuse(request, "bad_token");
  return call.run({ ...call, request, store, hash });
}

/** Answers a call from the owner. `desk` knows all boxes, `guard` counts wrong passwords. */
export async function answerOwner(request, desk, password, guard) {
  const call = findCall(request);
  const address = request.headers.get("CF-Connecting-IP") ?? "unknown";
  if (guard.mustWait(address)) return refuse(request, "slow_down");
  if (!sameHash(await sha256(tokenOf(request)), await sha256(password))) {
    guard.wrong(address);
    return refuse(request, "bad_token");
  }
  guard.right(address);
  if (!isBoxName(call.box)) return refuse(request, "bad_request", "The box name must be 16 random bytes or more as base64url.");
  return call.run({ ...call, request, desk });
}

// ----------------------------------------------------------------- senders

async function addItem({ request, store, hash }) {
  let pieces;
  try {
    pieces = await readBody(request, limits.ITEM_BYTES);
  } catch {
    return error("bad_request", "The upload broke off. Nothing was kept.");
  }
  if (!pieces) return error("too_large");
  if (pieces.length === 0) return error("bad_request", "There was no photo in the request.");
  // The owner may have changed the tokens while the photo was on its way.
  if (!isToken(hash, await store.tokens(), "sender")) return error("bad_token");

  const id = await store.add(pieces, Date.now());
  return id ? json(201, { id }) : error("box_full");
}

// ------------------------------------------------------------------ frames

async function listItems({ store }) {
  const items = await store.list(limits.LIST_ITEMS);
  return json(200, {
    items: items.map(({ id, bytes, added }) => ({
      id,
      bytes,
      addedAt: new Date(added).toISOString().replace(/\.\d+Z$/, "Z"),
    })),
  });
}

async function getItem({ store, id }) {
  const pieces = await store.get(id);
  if (!pieces) return error("not_found");
  return new Response(join(pieces), { headers: { ...HEADERS, "Content-Type": "application/octet-stream" } });
}

async function removeItem({ store, id }) {
  await store.remove(id);
  return done();
}

// --------------------------------------------------------------- the owner

async function setTokens({ request, desk, box }) {
  const tokens = await readTokens(request);
  if (!tokens) return error("bad_request", 'Send {"sender":"…","frame":"…"}, two different SHA-256 hashes in hex.');
  if (!(await desk.addBox(box))) return error("too_many_boxes");
  // Photos that are already waiting in the box stay there.
  await desk.open(box).setTokens(tokens);
  return done();
}

async function removeBox({ desk, box }) {
  if (await desk.hasBox(box)) {
    await desk.open(box).clear();
    await desk.forgetBox(box);
  }
  return done();
}

async function readTokens(request) {
  try {
    const { sender, frame } = JSON.parse(new TextDecoder().decode(join(await readBody(request, 10_000))));
    const tokens = { sender: sender.toLowerCase(), frame: frame.toLowerCase() };
    const isHash = (text) => /^[0-9a-f]{64}$/.test(text);
    // With one token for both, every sender could read and delete.
    if (isHash(tokens.sender) && isHash(tokens.frame) && tokens.sender !== tokens.frame) return tokens;
  } catch {
    // Not JSON, or a field is missing. The caller answers for both.
  }
}

/** Says what is wrong with the owner's password, or nothing when it is fine. */
export function passwordProblem(password) {
  const how = "Set a new one with: npx wrangler secret put MAILBOX_PASSWORD";
  if (!password) return `This mailbox has no password yet. ${how}`;
  if (password.length < 16) return `The mailbox password is shorter than 16 characters. ${how}`;
  if (password.length > 200) return `The mailbox password is longer than 200 characters. ${how}`;
  // It travels in a header, and those only carry these characters safely.
  if (/[^ -~]/.test(password))
    return `The mailbox password may only have letters without accents, digits, signs and spaces from a US keyboard. ${how}`;
  if (password !== password.trim()) return `The mailbox password starts or ends with a space. ${how}`;
}

/**
 * Slows down people who guess the password. It only remembers this in memory,
 * so guessing cannot use up the storage. Every address is counted by itself,
 * so a stranger cannot lock the owner out.
 */
export class Guard {
  #tries = new Map(); // address -> { count, until }

  mustWait(address) {
    const seen = this.#tries.get(address);
    if (seen && Date.now() > seen.until) this.right(address);
    return (this.#tries.get(address)?.count ?? 0) >= limits.WRONG_TRIES;
  }
  wrong(address) {
    if (this.#tries.size > 1000) this.#tries.clear();
    const count = (this.#tries.get(address)?.count ?? 0) + 1;
    this.#tries.set(address, { count, until: Date.now() + limits.WAIT_MS });
  }
  right(address) {
    this.#tries.delete(address);
  }
}

// ----------------------------------------------------------- small helpers

/**
 * Reads a body into pieces of 1 MB. It stops as soon as the body is longer than
 * `most` bytes, and then gives nothing. It counts for itself, because
 * Content-Length can be a lie.
 */
async function readBody(request, most) {
  const pieces = [];
  const reader = request.body?.getReader({ mode: "byob" });
  let length = 0;
  let ended = !reader;
  while (!ended) {
    // Fill one piece. It has room for one byte more than allowed, which is enough to know.
    let piece = new Uint8Array(Math.min(limits.PIECE_BYTES, most + 1 - length));
    let filled = 0;
    while (filled < piece.length && !ended) {
      // Reading takes the memory away and gives it back in `value`.
      const { value, done } = await reader.read(piece.subarray(filled));
      if (!value) throw new Error("The stream was cancelled");
      filled += value.length;
      piece = new Uint8Array(value.buffer);
      ended = done;
    }
    length += filled;
    if (length > most) return void (await reader.cancel());
    if (filled) pieces.push(piece.subarray(0, filled));
  }
  return pieces;
}

/**
 * Says no to a request that may carry a photo. It first reads the photo and
 * throws it away. Without that the connection can close while the sender is still
 * sending, and then the sender never learns why.
 */
async function refuse(request, code, message) {
  try {
    let left = limits.ITEM_BYTES;
    const reader = request.body?.getReader();
    while (reader) {
      const { value, done } = await reader.read();
      if (done) break;
      left -= value.length;
      if (left < 0) {
        await reader.cancel();
        break;
      }
    }
  } catch {
    // The sender has gone. Then nobody needs the answer.
  }
  return error(code, message);
}

/** Puts pieces back together. */
function join(pieces) {
  const whole = new Uint8Array(pieces.reduce((sum, piece) => sum + piece.byteLength, 0));
  let at = 0;
  for (const piece of pieces) {
    whole.set(new Uint8Array(piece), at);
    at += piece.byteLength;
  }
  return whole;
}

const tokenOf = (request) => /^Bearer (.+)$/i.exec(request.headers.get("Authorization") ?? "")?.[1] ?? "";

const isBoxName = (name) => /^[A-Za-z0-9_-]{22,100}$/.test(name);

async function sha256(text) {
  const hash = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(text));
  return [...new Uint8Array(hash)].map((byte) => byte.toString(16).padStart(2, "0")).join("");
}

/** Compares two hashes. It always looks at all 64 digits, so its timing tells nothing. */
function sameHash(a, b) {
  let different = 0;
  for (let i = 0; i < 64; i++) different |= a.charCodeAt(i) ^ b.charCodeAt(i);
  return different === 0;
}

// Without a box it still compares, so that both cases do the same work.
const isToken = (hash, tokens, who) => sameHash(hash, tokens?.[who] ?? "-".repeat(64));

// ----------------------------------------------------------------- answers

const HEADERS = {
  "Cache-Control": "no-store",
  "Referrer-Policy": "no-referrer",
  "Strict-Transport-Security": "max-age=31536000",
  "X-Content-Type-Options": "nosniff",
};

const ERRORS = {
  bad_request: [400, "This request is not complete."],
  bad_token: [401, "This token or password does not fit."],
  not_found: [404, "There is nothing here."],
  too_large: [413, "One photo can be 5 MB at most."],
  slow_down: [429, "Too many wrong passwords. Wait a minute and try again."],
  not_ready: [503, "This mailbox is not set up yet."],
  try_later: [503, "The mailbox could not do this now. Try again later."],
  box_full: [507, "This box is full. Photos leave it when the frame collects them."],
  too_many_boxes: [507, `This mailbox already has ${limits.BOXES} boxes. See "Start again" in the guide.`],
};

export function error(code, message) {
  const [status, usual] = ERRORS[code];
  const answer = json(status, { error: { code, message: message ?? usual } });
  if (code === "slow_down") answer.headers.set("Retry-After", String(limits.WAIT_MS / 1000));
  return answer;
}

const json = (status, content) => Response.json(content, { status, headers: HEADERS });

const done = () => new Response(null, { status: 204, headers: HEADERS });
