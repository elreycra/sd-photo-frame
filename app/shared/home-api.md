# Talking to the frame at home: exact fields

Section 3 of the [interfaces](../../docs/interfaces.md) lists the calls. It does not name the JSON fields, so this page does. **It is a proposal** until the planning session copies it into the interfaces and the firmware session agrees. Both apps and the [fake frame](../fake-frame/) follow it exactly. Where the firmware already had a name, such as the reasons for skipped files, the same name is used here.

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
- `display.width` and `height` never swap. `hangs` says how the frame hangs.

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

## Not needed in the apps yet

- `POST /api/v1/invite/reset` answers `{"token":"…"}` with a new token for the caller. All other phones have to join again.
- `POST /api/v1/card/format` with `{"confirm":"ERASE"}` answers `202`. `card.state` becomes `waiting_for_button` for 30 seconds, then `erasing` once the button is pressed.

## Open questions for the planning session

1. **May this page go into section 3?** Until then the firmware and the apps could drift apart.
2. **What is in the code the frame shows for scanning?** The interfaces define only the 6 digits and the mailbox invite. Proposal: `http://photoframe.local/#c=123456`. A normal camera app then opens the frame's own page, and our app reads the digits after the `#`. Scanning is left out of both apps until this is settled.
3. **Time zone.** The screen's on and off hours need local time. The app can send a name such as `Europe/Madrid`, but the ESP32 needs a rule like `CET-1CEST,M3.5.0,M10.5.0/3`. Either the firmware carries a table or the app sends the rule.
