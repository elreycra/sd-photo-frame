// The smallest possible storage: it forgets everything when it stops. It is here
// to prove that the rules work without Cloudflare, and as a start for somebody
// who wants to run a mailbox at home. store.js explains the methods.

import { BOX_BYTES, BOX_ITEMS, BOXES } from "../src/limits.js";

const sizeOf = (pieces) => pieces.reduce((sum, piece) => sum + piece.length, 0);

export class MemoryBox {
  #tokens;
  #photos = new Map();

  tokens() { return this.#tokens; }
  setTokens(tokens) { this.#tokens = tokens; }
  add(pieces, now) {
    const bytes = sizeOf(pieces);
    const total = [...this.#photos.values()].reduce((sum, photo) => sum + photo.bytes, bytes);
    if (this.#photos.size >= BOX_ITEMS || total > BOX_BYTES) return;
    const id = crypto.randomUUID();
    this.#photos.set(id, { pieces, bytes, added: now });
    return id;
  }
  list(most) { return [...this.#photos].slice(0, most).map(([id, { bytes, added }]) => ({ id, bytes, added })); }
  get(id) { return this.#photos.get(id)?.pieces; }
  remove(id) { this.#photos.delete(id); }
  removeOld(before) { for (const [id, { added }] of this.#photos) if (added <= before) this.remove(id); }
  clear() { this.#tokens = undefined; this.#photos.clear(); }
}

export class MemoryDesk {
  #boxes = new Map();

  addBox(name) {
    if (!this.hasBox(name) && this.#boxes.size >= BOXES) return false;
    if (!this.hasBox(name)) this.#boxes.set(name, new MemoryBox());
    return true;
  }
  hasBox(name) { return this.#boxes.has(name); }
  forgetBox(name) { this.#boxes.delete(name); }
  open(name) { return this.#boxes.get(name) ?? new MemoryBox(); }
}
