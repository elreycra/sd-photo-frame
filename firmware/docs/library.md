# The photo library on the card

The code is `components/photo_core/src/pf_library.c`. The layout of the card is in [interfaces.md](../../docs/interfaces.md).

## library.json

Only the frame reads and writes this file. The app gets the same facts through the web API.

```json
{"version":1,"seq":12,"decodeMemory":16777216,"photos":[
{"path":"/photos/2026-12/20261220-153012-a1b2c3d4.jpg","size":812345,"mtime":1536457,"width":2560,"height":1707,"orientation":1,"taken":"2026-12-20T15:30:12Z","caption":"Hi","sender":"Ana"}],"skipped":[
{"path":"/Holiday/scan.jpg","size":99,"mtime":1536457,"why":"damaged"}],"end":true}
```

- `size` and `mtime` tell whether a file changed. Unchanged files are not opened again.
- `taken` without a `Z` is local time from the camera.
- `end` is last, so a file that was cut off is noticed.
- It is written twice, also as `library.json.bak`. `seq` tells which is newer.
- Both can be deleted. The next scan finds every photo again, and only captions and sender names are gone. They are stored nowhere else, because we never change a photo.

## Why a file is skipped

| Name | Meaning |
|---|---|
| `heic`, `png`, `other_type` | Not a JPEG, judged by the content if the name ends in .jpg |
| `damaged` | Empty, cut off in the header, or not a photo at all |
| `unsupported_jpeg` | CMYK, 12 bit, lossless or arithmetic coding |
| `too_large` | Progressive and too big for memory, or over 210 megapixels |
| `name_too_long` | Path over 511 bytes |
| `unreadable` | The card gave an error for this file |

Hidden files and the folders that computers add by themselves are not counted.

A photo that is cut off in the middle passes the header check. The decoder notices it (`cut_off`), and the slideshow should then leave it out.

## Power cuts

A rename on FAT can leave the old and the new name on the same data. Deleting the old one would then destroy the saved photo later. How the clean-up avoids that is explained at the top of `pf_library.c`.

**Never delete a file in `/photos` during a clean-up.** FAT deletes a long name in parts. If the power goes in between, the file stays under a short name such as `202612~1.JPG`, and the clean-up does not recognise it. Empty the file instead, which is a single write.

The tests cut the power after every single write, during saving and again during the clean-up. They also let one write fail while the card goes on working. None of these harmed a photo:

| Card | Ways to fail | Command |
|---|---|---|
| A simple model, works without ESP-IDF | 16,868 | `make -C firmware/test quick` |
| The FAT code of ESP-IDF v6.0.3 and the frame's own layer on it | 32,276 | `make -C firmware/test fat` |
| The same, with every position of the names in their sectors | 484,247 | `make -C firmware/test fat-all`, a minute on a fast Mac |

The second and third also cover an almost full card, larger clusters, and a sector that is only half written. Tested on a computer only. A real card can do worse when its power goes, for example damage data it is not writing. Only pulling the plug on a real frame can show that.

A power cut can leave some space on the card marked as used, about as much as one or two photos. Repairing the card on a computer frees it again.

## Limits

100,000 files, 10,000 folders, 8 levels of folders, 500 bytes for a caption and 100 for a name.
