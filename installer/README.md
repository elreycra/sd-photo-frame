# Web installer

A page that puts the software on the frame over USB, without typing commands. Open it at **https://elreycra.github.io/sd-photo-frame/installer/** with Chrome or Edge on a computer.

**Tested on a computer only.** Nobody has installed a real frame with it yet.

| File | What |
|---|---|
| `index.html`, `style.css`, `install.js` | The page |
| `builds.js` | Choosing the right program, checking downloads, explaining errors |
| `test.mjs` | Tests: `node --test installer/test.mjs` |
| `firmware/` | The software for both kinds of chip, and `manifest.json` that lists it |
| `vendor/` | [esptool-js](https://github.com/espressif/esptool-js) 0.7.1 by Espressif, Apache-2.0, unchanged |

The page reads the version of the chip and picks the program that fits. An update keeps the Wi-Fi and the phones, unless "Start fresh" is ticked. It never touches the photos on the card.

## Put a new version here

With ESP-IDF loaded, as the [firmware's README](../firmware/README.md) says, and in a folder without a space in its path:

```bash
python3 firmware/tools/make_installer.py installer/firmware
```

Then run the tests.

Try the page on your own computer with `python3 -m http.server` in the main folder, and open `http://localhost:8000/installer/`.
