# Decision 1: main chip

**Status:** accepted, 2026-12-20

## Context

The frame has to drive a 1280x800 screen, read large SD cards and stay cheap enough for a DIY kit. We also want our own KiCad board that a small team can really finish.

## Decision

ESP32-P4, with an ESP32-C6 as the Wi-Fi chip. The first prototype uses a ready-made board with both. We use ESP-IDF, Espressif's own framework.

## Options

| | ESP32-P4 + C6 | Raspberry Pi module |
|---|---|---|
| Screen | Drives MIPI DSI directly | Drives MIPI DSI directly |
| JPEG | Hardware decoder | Plenty of power in software |
| Start-up | Fast, no operating system to load | Slower Linux boot |
| Upkeep | One firmware image | A whole Linux system to keep patched |
| Video | Very limited | Good |
| exFAT cards | Off by default, see decision 3 | Works |

## What this costs us

- The P4 has no Wi-Fi, so the board needs a second chip.
- The decoder is built for baseline JPEG. Other files need a slower path or cannot be shown.
- Memory is the tight spot. A 24 megapixel photo takes about 48 MB once decoded at 16 bits per pixel, and the module has 32 MB. Large photos copied from a computer must be shrunk while decoding, in software.
- Chip revisions 1.3 and 3.x need different firmware builds. Pick 3.x for the custom board and check the revision of any dev board before buying.
