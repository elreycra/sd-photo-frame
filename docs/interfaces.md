# Interfaces

Version 0.1, 2026-12-20. This is what lets the parts be built separately. If your work needs a change here, change this file first, in its own commit, and say so in the commit message. Do not quietly work around it.

## 1. Card layout

```
/photos/2026-12/20261220-153012-a1b2c3d4.jpg   photos received by the frame
/<any folder>/*.jpg                             photos the owner copied, each folder is an album
/.frame/cache/                                  smaller copies made for the screen, safe to delete
/.frame/tmp/                                    downloads not finished yet
/.frame/library.json                            captions, sender names, order
```

- File system: FAT32. See [decision 3](decisions/0003-card-file-system.md).
- Received file name: date and time received in UTC, then the first 8 hex digits of the file's SHA-256. The same photo sent twice is kept once.
- Save to `/.frame/tmp/` first, close the file, then move it into place.
- `library.json` can always be rebuilt. Losing it must never lose a photo.
- No Wi-Fi password, key or token is ever written to the card.

## 2. Photo format

What the app sends, and what the frame must always be able to show:

| Property | Value |
|---|---|
| Type | Baseline JPEG, 4:2:0, sRGB |
| Longest side | 2560 pixels or less |
| Rotation | Already applied, no EXIF rotation needed |
| Location data | Removed |
| File size | 4 MB or less |

For files copied from a computer the frame also has to cope with large baseline JPEGs by shrinking while decoding. Progressive JPEG is shown if it fits in memory. HEIC, PNG and everything else is skipped, and the app says how many files were skipped and why.

## 3. Frame's own address on home Wi-Fi

Plain HTTP at `http://photoframe.local`. The web app is served from `/`.

| Call | Does |
|---|---|
| `POST /api/v1/pair` | Swaps the 6 digit code shown on the frame for a token |
| `GET /api/v1/status` | Version, card size and free space, Wi-Fi, mailbox state, skipped files |
| `GET /api/v1/photos?after=<id>&limit=100` | List of photos |
| `POST /api/v1/photos` | Adds a photo. Body is the JPEG. Caption and date go in `X-Photo-Meta`, as base64url JSON |
| `GET /api/v1/photos/<id>` | The original file. Add `?size=thumb` for a small one |
| `DELETE /api/v1/photos/<id>` | Deletes a photo |
| `GET` and `PUT /api/v1/settings` | Slideshow, schedule, brightness, mailbox |
| `POST /api/v1/invite/reset` | Makes a new key and new tokens, which blocks every old invite |
| `POST /api/v1/card/format` | Erases the card. Needs `{"confirm":"ERASE"}` and a button press on the frame |

Every call except `pair` needs `Authorization: Bearer <token>`. The pairing code changes after 5 wrong tries. Errors look like `{"error":{"code":"card_full","message":"..."}}`.

## 4. Mailbox

HTTPS. It only ever sees encrypted bytes.

| Call | Who | Does |
|---|---|---|
| `POST /v1/box/<box>/items` | Sender | Adds an encrypted photo. Returns its id |
| `GET /v1/box/<box>/items` | Frame | Lists waiting items, oldest first |
| `GET /v1/box/<box>/items/<id>` | Frame | Downloads one |
| `DELETE /v1/box/<box>/items/<id>` | Frame | Removes it, only after it is safe on the card |
| `PUT /v1/box/<box>/tokens` | Owner | Sets the hashes of the valid sender and frame tokens |

- Sender tokens can only add. Frame tokens can only list, download and delete. The mailbox stores hashes of tokens, not the tokens.
- One item: 5 MB at most. One box: 1 GB or 1,000 items. Over that it answers `507`.
- Items nobody collects are deleted after 30 days. The app tells the sender this.
- Store items in pieces of 1 MB or less.
- The frame checks once a minute, and slows down to every 15 minutes after repeated errors.

## 5. Encryption

Uses AES-256-GCM, which browsers and the ESP32-P4 both support.

```
byte 0        version, 0x01
bytes 1-12    random IV, new for every photo
bytes 13-end  ciphertext, then the 16 byte tag
```

Before encryption the content is: length of the JSON (4 bytes, big endian), the JSON, then the JPEG. The version byte is the additional authenticated data.

JSON: `{"takenAt":"2026-12-20T15:30:12Z","caption":"","sender":"Ana"}`. Every field is optional.

The frame makes the 32 byte key. It is shared only inside the invite link, after the `#`, a part browsers do not send to the server:

```
https://<mailbox address>/#b=<box>&t=<sender token>&k=<key, base64url>
```

What this protects: the mailbox host cannot read stored photos. What it does not: whoever controls the mailbox also serves the web page, so they could change the page to leak the key. With each owner running their own, that person is the owner.

Shared test vectors belong in `docs/test-vectors/`. The app and the firmware must both pass them before they are joined.

## 6. Mechanical

| Item | Value |
|---|---|
| Frame opening | 254 x 203 mm, landscape |
| Screen picture area | 217.18 x 135.96 mm |
| Space for screen and electronics | 246 x 156 mm, 12 mm thick for the prototype |
| Card slot and USB-C | Reachable from outside with the frame assembled. Not from the left or right side, where only 4 mm is free |

Once the custom board has an outline, export it as STEP to `hardware/exports/` and treat that file as the truth for the enclosure.

## 7. Pin map

Owned by `hardware/pinmap.md`, which does not exist yet. Firmware reads pins from one board file per board, so moving from the prototype board to the custom board changes only that file.
