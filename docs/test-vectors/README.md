# Shared test vectors

`envelope.json` holds 32 encrypted items for section 5 of [interfaces.md](../interfaces.md): 9 that must open and 23 that must be refused. Both phone apps and the firmware have to pass all of them.

| Checked with | Result on 2026-12-20 |
|---|---|
| WebCrypto in Node, which made them | made them |
| The firmware's C code with OpenSSL, on a computer | all 32 |
| Python's `cryptography` package | all 32, by hand, not part of the tests |
| The code for the frame's own chip | not run yet |

**The keys in this file are public. Never use them for a real photo.**

## How to use them

Every binary value is base64url without padding.

- **Opening (frame):** open `item` with `key`. `expect` is `ok` or the reason it must be refused. For `ok`, the photo must equal `photo`, and the fields must equal `meta`, where a missing field is an empty text.
- **Sealing (app):** for the `ok` cases, seal `json` and `photo` with `key` and `iv`. The result must equal `item`, byte for byte. In the real apps the IV is new and random every time.

| `expect` | Meaning |
|---|---|
| `too_short` | Under 29 bytes |
| `bad_version` | The first byte is not 1 |
| `auth_failed` | Wrong key, or something was changed. These cannot be told apart |
| `bad_format` | Opens fine, but the content is not a length, a JSON object and a photo |

To add a case, edit `generate.mjs` and run `node docs/test-vectors/generate.mjs`.

## Details that interfaces.md leaves open

The vectors had to pick an answer for these. The planning session should confirm them.

1. The key in the link has 43 characters, with no `=` at the end.
2. A fraction of a second in `takenAt` is allowed and dropped, because many date functions write one.
3. An unknown field, a field of the wrong kind and an impossible date are ignored. The photo is kept.
4. JSON that is broken, not UTF-8 or not an object means the whole item is refused. No fields means `{}`, not nothing.
