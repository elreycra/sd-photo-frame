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

The tests cut the power after every single write, during saving and during up to two clean-ups after it. They also let one write fail while the card goes on working. That makes 1,948 combinations, and none harmed a photo. They use a model of a FAT card, not the real FatFs and not a real card.

## Limits

100,000 files, 10,000 folders, 8 levels of folders, 500 bytes for a caption and 100 for a name.
