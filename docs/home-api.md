# Talking to the frame at home: exact fields

Version 1, 2026-12-20. Section 3 of the [interfaces](interfaces.md) lists the calls, and this page names every field. Firmware, both apps and the fake frame follow it exactly. It was proposed by the app session and adopted by the planning session.

## For every call

- JSON in UTF-8. Times are UTC like `2026-12-20T15:30:12Z`. Both sides ignore fields they do not know.
- Every call except `pair` needs `Authorization: Bearer <token>`.
- Errors: `{"error":{"code":"card_full","message":"..."}}`. The app decides by `code` and shows its own words. `message` is for logs.

| Code | Status | The app should |
|---|---|---|
| `bad_token` | 401 | Ask to join again, keep the photos waiting |
| `wrong_code` | 403 | Ask for the digits again |
| `code_changed` | 403 | Say that the frame now shows new digits |
| `not_found` | 404 | Treat a photo as already deleted |
| `card_full` | 507 | Stop, say that the card is full |
| `card_missing` | 503 | Stop, say that there is no usable card in the frame |
| `too_large` | 413 | Stop this photo |
| `not_showable` | 422 | Stop this photo |
| `bad_request` | 400 | Our mistake. Stop this photo |
| anything else, or no answer | | Wait and try again |

## Finding the frame

mDNS service `_photoframe._tcp`, host `photoframe.local`. TXT records: `id` (the frame's own id, never changes), `name`, `api=1`. The port comes from the service, so the fake frame can use another one than 80. The app remembers the `id` and sends its token only to the frame with that `id`, as far as mDNS can tell.

## `POST /api/v1/pair`

```json
{"code":"123456","device":"Ana's phone"}
```
```json
{"token":"…","frame":{"id":"f3a9c1","name":"Living room"}}
```

## `GET /api/v1/status`

```json
{"id":"f3a9c1","name":"Living room","version":"0.1.0",
 "card":{"state":"ok","totalBytes":31914983424,"freeBytes":30914983424,"photos":214},
 "wifi":{"ssid":"Home","rssi":-52},
 "mailbox":{"state":"off"},
 "skipped":[{"why":"heic","count":3}],
 "display":{"width":1280,"height":800,"hangs":"landscape"}}
```

- `card.state`: `ok`, `missing`, `wrong_format` (not FAT32), `unreadable`, `waiting_for_button`, `erasing`. Sizes are 0 when there is no usable card.
- `skipped[].why`: `heic`, `png`, `other_type`, `damaged`, `unsupported_jpeg`, `too_large`, `name_too_long`, `unreadable`. Show an unknown one as "other".
- `display.width` and `height` never swap. `hangs` says how the frame hangs or stands, `landscape` or `portrait`.

## `GET /api/v1/photos?after=<id>&limit=100`

```json
{"photos":[{"id":"9f2c…","name":"20261220-153012-a1b2c3d4.jpg","album":"photos/2026-12",
  "width":2560,"height":1600,"bytes":812345,
  "receivedAt":"2026-12-20T15:30:12Z","takenAt":"2026-12-20T15:30:12Z","caption":"","sender":"Ana"}],
 "next":"9f2c…"}
```

- Photos the frame received come first, newest first. Then the photos the owner copied, by folder and name.
- `next` is what to send as `after` for more, or `null` at the end. `limit` is 1 to 100.
- `id` is safe in a URL and at most 64 characters. The app does not look inside it.
- `width` and `height` are the right way up. `receivedAt` and `takenAt` can be missing.

## `POST /api/v1/photos`

Body: the JPEG, with `Content-Type: image/jpeg` and `Content-Length`. `X-Photo-Meta` is base64url, without `=`, of `{"takenAt":"…","caption":"","sender":"Ana"}`, the same fields as section 5. Every field can be left out. At most 2,048 characters.

`201 {"id":"…","duplicate":false}`, or `200` with `"duplicate":true` if the card already had exactly these bytes. Both mean that the photo is safe on the card.

## `GET /api/v1/photos/<id>` and `DELETE /api/v1/photos/<id>`

`GET` gives `image/jpeg`. With `?size=thumb` a small one, about 320 pixels on the longest side. `DELETE` answers `204`.

## `GET` and `PUT /api/v1/settings`

```json
{"name":"Living room","hangs":"landscape",
 "slideshow":{"seconds":30,"order":"shuffled"},
 "schedule":{"enabled":false,"on":"07:00","off":"22:00"},
 "timeZone":"Europe/Madrid","brightness":80}
```

`PUT` takes any part of this and leaves the rest alone. The answer is always all settings. `seconds` is 5 to 86400, `order` is `shuffled` or `in_order`, `brightness` is 1 to 100. A wrong value gives `bad_request` and changes nothing. The app fills in `timeZone` from the phone.

Changing `hangs` turns the picture on the frame right away, without a restart, and `status` shows the new value in its next answer. In portrait the USB-C side always points down, so two choices are enough.

## Blocking old invites, and erasing the card

- `POST /api/v1/invite/reset` answers `{"token":"…"}` with a new token for the caller. All other phones have to join again.
- `POST /api/v1/card/format` with `{"confirm":"ERASE"}` answers `202`. `card.state` becomes `waiting_for_button` for 30 seconds, then `erasing` once someone confirms on the frame. A touch counts as well as a button, the name stays as it is.

## The code on the frame's screen

The frame shows the 6 digits and a code to scan that holds `http://<the frame's host>/#c=123456`, normally `http://photoframe.local/#c=123456`. A normal camera opens the frame's own page, which says which app to get. Our app reads the digits after the `#` and pairs with them.

## Time zone

The app sends a name such as `Europe/Madrid`. The firmware carries the table that turns names into clock rules, because phones do not offer those rules. A name it does not know gives `bad_request`.

## The mailbox: `GET`, `PUT` and `DELETE /api/v1/mailbox`

Only needed for sending from away. What the mailbox itself does is in section 4 of the [interfaces](interfaces.md#4-mailbox).

`PUT` sets it up. The owner types the address and the password of their own mailbox into the app once:

```json
{"url":"https://photo-mailbox.example.workers.dev","password":"…"}
```

The frame makes the box name, the tokens and the key, registers them with the mailbox, and then answers like `GET`. If that fails nothing changes, and the old mailbox stays. The frame answers within 25 seconds, and the app waits 30.

- **Same address as now:** the frame registers the same box, tokens and key again. So an owner who has to type the password again does not break the invites that the family already has.
- **Another address:** everything is new. Once the new mailbox works, the frame collects what waits in the old one and removes the old box, as far as it still answers.

```json
{"state":"ok","url":"https://photo-mailbox.example.workers.dev",
 "lastCheck":"2026-12-20T15:30:12Z",
 "invite":"https://photo-mailbox.example.workers.dev/#b=…&t=…&k=…&d=1280x800"}
```

- `state`: `off`, `ok`, `unreachable`, `wrong_password` (the mailbox refused the frame). With `off` the other fields are missing. The same word is in `mailbox.state` of `status`.
- `invite` is the link to share, as in section 5 of the interfaces. The app shows it with a Share button and as a code to scan.
- `lastCheck` is missing until the first check worked.
- The password goes to the frame and never comes back out. The frame keeps it on the chip, because a reset of the invite needs it.
- `url` has to start with `https://` and has no path. Otherwise `bad_request`.

| New error | Status | The app should |
|---|---|---|
| `mailbox_unreachable` | 502 | Say that nothing answered at this address, or that the frame has no internet |
| `mailbox_password` | 403 | Ask for the mailbox password again |

`DELETE` removes the box with everything in it, forgets the password and answers `204`. If the mailbox cannot be reached the frame still forgets it and answers `204`.

`POST /api/v1/invite/reset` also makes a new box key and new sender and frame tokens when a mailbox is set up. The box keeps its name.

- The frame first collects what is waiting, because the new key does not open it.
- If the mailbox does not answer or refuses the password, nothing changes at all, also not for the phones at home. The answer is `mailbox_unreachable` or `mailbox_password`. Otherwise the app would say that old invites are blocked while they still work.
- An item that the key does not open, or that holds no photo the frame can show, is removed from the mailbox. Nobody can use it any more, and it would be downloaded again every minute for 30 days. Never remove one because of passing trouble, such as a missing or full card, too little memory or a broken download.
