# Firmware

**Goal:** the code that runs on the frame, written with ESP-IDF in C.

## Order of work

1. **Can be done without a board:** project structure, photo library and card logic, encryption, tests that run on a computer.
2. **M1, needs a board:** screen on, card read, slideshow.
3. **M2:** Wi-Fi setup, the frame's own web page and API, saving safely.
4. **M3:** collecting photos from the mailbox.
5. Updates with automatic return to the old version if the new one fails.

## Things to get right

- Memory is the limit, 32 MB in total. A 12 megapixel photo takes 24 MB once decoded at 16 bits per pixel. Shrink large files while decoding and keep a screen-sized copy in the cache.
- Keep the next photo ready before it is needed.
- The Wi-Fi password and mailbox key live on the chip, never on the card.
- Treat every file on the card and everything from the network as possibly broken or hostile.
- Pins and screen settings live in one file per board.

## Done when

- Tests that run on a computer pass, including the shared encryption test vectors
- M1 to M3 in the plan are shown working on a real board
- 100 power cuts while saving cause no damaged photos
