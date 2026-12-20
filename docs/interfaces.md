# Interfaces

Version 0.7, 2026-12-20. This is what lets the parts be built separately. If your work needs a change here, change this file first, in its own commit, and say so in the commit message. Do not quietly work around it.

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

With "keep full size" switched on, which is only offered on home Wi-Fi, the longest side has no limit and the file can be up to 30 MB. Everything else in the table still applies. Edits are already part of the picture.

For files copied from a computer the frame also has to cope with large baseline JPEGs by shrinking while decoding. Progressive JPEG is shown if it fits in memory. HEIC, PNG and everything else is skipped, and the app says how many files were skipped and why.

## 3. Frame's own address on home Wi-Fi

Plain HTTP at `http://photoframe.local`, also announced over mDNS as `_photoframe._tcp` so the app can find it. A small page at `/` says which app to get. Every field of these calls is in [home-api.md](home-api.md).

| Call | Does |
|---|---|
| `POST /api/v1/pair` | Swaps the 6 digit code shown on the frame for a token |
| `GET /api/v1/status` | Version, card size and free space, Wi-Fi, mailbox state, skipped files, and `display` (see below) |
| `GET /api/v1/photos?after=<id>&limit=100` | List of photos |
| `POST /api/v1/photos` | Adds a photo. Body is the JPEG. Caption and date go in `X-Photo-Meta`, as base64url JSON |
| `GET /api/v1/photos/<id>` | The original file. Add `?size=thumb` for a small one |
| `DELETE /api/v1/photos/<id>` | Deletes a photo |
| `GET` and `PUT /api/v1/settings` | Slideshow, schedule, brightness, mailbox |
| `GET`, `PUT` and `DELETE /api/v1/mailbox` | Shows, sets up or removes the mailbox, and gives the invite link |
| `POST /api/v1/invite/reset` | Makes a new key and new tokens, which blocks every old invite |
| `POST /api/v1/card/format` | Erases the card. Needs `{"confirm":"ERASE"}` and a confirmation on the frame itself, by touch or by a button |

`display` tells the app what to draw in the preview: `{"width":1280,"height":800,"hangs":"landscape"}`. `hangs` is `landscape` or `portrait`. The owner chooses it in the app, and the preview in the app follows it.

How a photo is placed: if its shape matches the screen it fills it. Otherwise the whole photo is shown, centred, with black around it. A photo smaller than the screen is enlarged until it fits. The app uses the same rule in its preview. To fill the screen, the app crops the photo to the right shape before sending.

Every call except `pair` needs `Authorization: Bearer <token>`. The pairing code changes after 5 wrong tries. Errors look like `{"error":{"code":"card_full","message":"..."}}`.

## 4. Mailbox

HTTPS. It only ever sees encrypted bytes. A small page at `/` has a button that opens an invite in the app.

| Call | Who | Does |
|---|---|---|
| `POST /v1/box/<box>/items` | Sender | Adds an encrypted photo. Returns its id |
| `GET /v1/box/<box>/items` | Frame | Lists waiting items, oldest first |
| `GET /v1/box/<box>/items/<id>` | Frame | Downloads one |
| `DELETE /v1/box/<box>/items/<id>` | Frame | Removes it, only after it is safe on the card |
| `PUT /v1/box/<box>/tokens` | Owner | Sets the hashes of the valid sender and frame tokens. Makes the box if it is new |
| `DELETE /v1/box/<box>` | Owner | Removes the box and everything in it |

- Every call needs `Authorization: Bearer <token>`. For the owner's calls the token is the mailbox password, which the owner chooses when setting up the mailbox. 16 to 200 characters, only letters without accents, digits, signs and spaces from a US keyboard (ASCII 32 to 126), and no space at either end, because it travels in a header. Kept as a secret at the host. Without one the mailbox refuses to work.
- `PUT .../tokens` takes `{"sender":"<hash>","frame":"<hash>"}`. A hash is the SHA-256 of the token as 64 hex digits. It replaces the old ones, which blocks every old invite.
- `<box>`, like a token, is random: 16 bytes or more as base64url. The frame makes the box name, both tokens and the key, and makes the owner's calls itself. The app only hands over the address and the password.
- `POST` answers `201 {"id":"…"}`. The list is `{"items":[{"id":"…","bytes":812345,"addedAt":"2026-12-20T15:30:12Z"}]}`, at most 100 at a time. `DELETE` answers `204`, also when the item is already gone. Errors look like the frame's: `bad_request` 400, `bad_token` 401, `not_found` 404, `too_large` 413, `slow_down` 429 after 5 wrong passwords, `not_ready` 503 without a good password, `try_later` 503, `box_full` 507, `too_many_boxes` 507. A box that does not exist answers `bad_token`, so a stranger learns nothing. Removing a box and setting tokens answer `204`.
- One mailbox holds four boxes at most, so the frame uses its old box name again where it can.
- Send your own `User-Agent`, such as `SDPhotoFrame/0.1`. Cloudflare blocks some default ones before the mailbox sees the call.
- Sender tokens can only add. Frame tokens can only list, download and delete. The mailbox stores hashes of tokens, not the tokens.
- One item: 5 MB at most, that is 5,000,000 bytes. One box: 1 GB or 1,000 items. Over that it answers `507`.
- Items nobody collects are deleted after 30 days. The app tells the sender this.
- Store items in pieces of 1 MB or less.
- The frame checks once a minute, and slows down to every 15 minutes after repeated errors.

## 5. Encryption

Uses AES-256-GCM, which phones and the ESP32-P4 both support.

```
byte 0        version, 0x01
bytes 1-12    random IV, new for every photo
bytes 13-end  ciphertext, then the 16 byte tag
```

Before encryption the content is: length of the JSON (4 bytes, big endian), the JSON, then the JPEG. The version byte is the additional authenticated data.

JSON: `{"takenAt":"2026-12-20T15:30:12Z","caption":"","sender":"Ana"}`. Every field is optional.

The frame makes the 32 byte key. It is shared only inside the invite link, after the `#`, a part that is never sent to the server:

```
https://<mailbox address>/#b=<box>&t=<sender token>&k=<key, base64url>&d=1280x800
```

`d` is the screen as it hangs, so `800x1280` for a portrait frame. An invite made before the frame was turned keeps the old shape. That only affects the preview, because the frame always shows the whole photo. The app accepts this link when it is scanned or pasted. A phone opens an `https` link in its browser, so the button on the mailbox page turns it into a link for the app. That one has to name the mailbox as well, in `u`, because the address is no longer in front:

```
photoframe://join#u=<mailbox host>&b=<box>&t=<sender token>&k=<key, base64url>&d=1280x800
```

The page makes it with `"photoframe://join#u=" + encodeURIComponent(location.host) + "&" + location.hash.slice(1)`. The order of the fields does not matter, and unknown ones are ignored.

What this protects: the mailbox host cannot read stored photos. What it does not: anyone with the invite can send photos, so it should be shared like a house key. Resetting it blocks everyone who had the old one. The page that opens an invite comes from the mailbox, so whoever controls that Cloudflare account could change it to read the key. Scanning or pasting the invite into the app avoids the page.

Shared test vectors belong in `docs/test-vectors/`. The app and the firmware must both pass them before they are joined.

## 6. Mechanical

| Item | Value |
|---|---|
| Frame, outside | Within about 285 x 235 mm, printed as a whole |
| Screen | 239.0 x 147.0 x 10.8 mm |
| Board | 71.06 x 21.00 mm |
| Picture area | 216.58 x 135.36 mm |
| Where the board goes | Below the screen, in the rail, so that the metal of the screen does not cover the antenna |
| Which way up | The holder has the screen turned by 180 degrees compared with Waveshare's drawing. Portrait has the USB-C side down. The firmware can turn the picture and the touch by 180 degrees |
| Card slot and USB-C | Reachable from outside by hand, with the frame assembled, in landscape and in portrait |

Screen and board are the parts from [decision 8](decisions/0008-waveshare-parts-and-version-1.md). Their exact sizes, holes and plugs are in [enclosure/params.py](../enclosure/params.py), with the sources.

## 7. Pin map

Firmware reads pins from one board file per board in `firmware/boards/`, so moving to another board changes only that file. The default is the Waveshare one. Pins of our own board are in [hardware/pinmap.md](../hardware/pinmap.md).
