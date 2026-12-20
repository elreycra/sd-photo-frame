// Where a box keeps its photos: SQLite inside a Cloudflare Durable Object.
//
// To run a mailbox somewhere else, write two things with the same methods as
// below. They may all be async. test/memory-store.js is a small example.
//
// A box:
//   tokens()             { sender, frame }, two hashes, or undefined for a box that does not exist
//   setTokens(tokens)    replaces the hashes and keeps the photos
//   add(pieces, now)     keeps a photo, all of it or nothing. It comes as a list of Uint8Arrays of
//                        1 MB or less. Gives its new id, or undefined when the box is full
//   list(most)           [{ id, bytes, added }], oldest first
//   get(id)              the pieces of a photo, or undefined
//   remove(id)           fine if it is already gone
//   removeOld(before)    removes what was added before this time. Somebody has to call it every day or so
//   clear()              removes everything, also the tokens
//
// A desk, which knows the names of all boxes:
//   addBox(name)         false when there are too many. True if it is already there
//   hasBox(name)
//   forgetBox(name)
//   open(name)           the box

import { BOX_BYTES, BOX_ITEMS } from "./limits.js";

export class SqliteBox {
  constructor(storage) {
    this.storage = storage;
    this.sql = storage.sql;
  }

  tokens() {
    return this.storage.kv.get("tokens");
  }

  setTokens(tokens) {
    this.sql.exec(`
      CREATE TABLE IF NOT EXISTS items (
        number INTEGER PRIMARY KEY, id TEXT UNIQUE, bytes INTEGER, added INTEGER);
      CREATE TABLE IF NOT EXISTS pieces (
        id TEXT, number INTEGER, data BLOB, PRIMARY KEY (id, number)) WITHOUT ROWID;`);
    this.storage.kv.put("tokens", tokens);
  }

  add(pieces, now) {
    const { count, total } = this.sql.exec("SELECT COUNT(*) AS count, TOTAL(bytes) AS total FROM items").one();
    const bytes = pieces.reduce((sum, piece) => sum + piece.length, 0);
    if (count >= BOX_ITEMS || total + bytes > BOX_BYTES) return;

    const id = crypto.randomUUID();
    try {
      this.storage.transactionSync(() => {
        this.sql.exec("INSERT INTO items (id, bytes, added) VALUES (?, ?, ?)", id, bytes, now);
        for (const [number, piece] of pieces.entries())
          this.sql.exec("INSERT INTO pieces (id, number, data) VALUES (?, ?, ?)", id, number, piece);
      });
    } catch (problem) {
      // On the free plan one object holds 1 GB, with a little of that for SQLite itself.
      if (String(problem).includes("SQLITE_FULL")) return;
      throw problem;
    }
    return id;
  }

  list(most) {
    return this.sql.exec("SELECT id, bytes, added FROM items ORDER BY number LIMIT ?", most).toArray();
  }

  get(id) {
    const pieces = this.sql.exec("SELECT data FROM pieces WHERE id = ? ORDER BY number", id).toArray();
    if (pieces.length) return pieces.map((piece) => piece.data);
  }

  remove(id) {
    this.sql.exec("DELETE FROM items WHERE id = ?", id);
    this.sql.exec("DELETE FROM pieces WHERE id = ?", id);
  }

  removeOld(before) {
    this.sql.exec("DELETE FROM items WHERE added <= ?", before);
    this.sql.exec("DELETE FROM pieces WHERE id NOT IN (SELECT id FROM items)");
  }

  clear() {
    return this.storage.deleteAll();
  }
}
