# Rules for every session in this repo

Read `docs/spec.md` and `docs/interfaces.md` before doing anything. Then read the README of the folder you work in.

## Who does what

One planning session owns `docs/`. Each part has its own session and stays in its own folder:

| Part | Folder | Branch |
|---|---|---|
| Circuit board | `hardware/` | `hardware/...` |
| Firmware | `firmware/` | `firmware/...` |
| 3D parts | `enclosure/` | `enclosure/...` |
| App logic, shared rules, fake frame | `app/`, except the two below | `app/phone-apps` |
| iPhone app | `app/ios/` | its own branch |
| Android app | `app/android/` | its own branch |
| Mailbox | `mailbox/` | `mailbox/...` |
| Web installer | `installer/` | Planning session |

- Do not edit another part's folder. Ask the planning session.
- To change an interface, edit `docs/interfaces.md` in its own commit and explain why.
- Record a big choice as a short file in `docs/decisions/`, next number in line.

## Limits that always apply

- This is a kit that people build for fun. Users buy every part themselves, the whole frame is 3D printed, and it must be easy to build and good to use. See decision 6.
- The project owner pays nothing to run this. Do not add a service that bills them. The only open exception is the app store fees in decision 5, and nobody pays those without the owner saying so.
- Never delete or change an owner's photos unless they asked.
- **No camera in any part of the frame.** A microphone only where it comes as standard on a well-known board, and then say so where the part is listed. See decision 8.
- Cables only. No soldering.
- No passwords, keys or tokens in the repo or on the SD card.
- Do not copy code from EspFrame. Its licence does not allow commercial use.
- Nothing gets bought or ordered by a session.

## Honesty about testing

Say which of these is true: tested on hardware, tested on a computer only, or not tested. A board that passes KiCad's checks has not been proven to work. Put the source next to any price, size or pin number taken from a datasheet.
