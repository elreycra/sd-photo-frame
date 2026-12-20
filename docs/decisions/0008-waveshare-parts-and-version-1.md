# Decision 8: the parts, and what version 1 is

**Status:** accepted, 2026-12-20. It replaces [decision 7](0007-all-in-one-screen.md). The rule about cameras is the project owner's own. The rest was decided by the planning session, after the owner asked it to go by its recommendations and not to ask more questions.

## The rule

**No part of the frame may have a camera.** Not a covered one, and not one that is switched off in software.

A microphone is acceptable when it comes as standard on a well-known board. We say so wherever the part is listed, so that nobody finds out later.

Check every new part for both, in the maker's circuit diagram and not only on the shop page. "Not mentioned" is not the same as "not there".

## The parts

- **Screen:** Waveshare [10.1-DSI-TOUCH-A](https://www.waveshare.com/10.1-dsi-touch-a.htm), 10.1 inch, 1280x800, touch.
- **Board:** Waveshare [ESP32-P4-WIFI6](https://www.waveshare.com/esp32-p4-wifi6.htm), the plain version without soldered pins.

Two cables join them, and both come with the screen. No soldering. **Do not buy KIT-A or KIT-B:** both contain a camera.

| | Camera | Microphone |
|---|---|---|
| Screen | None mentioned on its [page](https://www.waveshare.com/10.1-dsi-touch-a.htm) or its [wiki](https://www.waveshare.com/wiki/10.1-DSI-TOUCH-A) | None mentioned there either |
| Board | None. It has an empty socket for one ([circuit diagram](https://files.waveshare.com/wiki/ESP32-P4-WIFI6/ESP32-P4-WIFI6.pdf)) | **Yes, one, soldered on.** Our software never starts it |

## What we compared

Prices read on 2026-12-20, in US dollars, before tax and duty. Nothing was bought or tested.

| Way | Screen and computer | Why not |
|---|---|---|
| **Waveshare screen and ESP32-P4-WIFI6** | **$83.98** before shipping | Chosen |
| Guition all-in-one | $60.99, listed with free shipping | Has a camera |
| Waveshare screen and a cheaper board, such as the ESP32-P4-NANO (from $19.99) or the DFRobot FireBeetle 2 ($18.50) | $73 to $75 before shipping | Saves about $10. Our software and 3D parts are not made for them. A good job for someone who wants to help |
| Waveshare screen and Adafruit Metro ESP32-P4 Hydra | $89.94 before shipping | Out of stock. No microphone mentioned |
| 10.5 inch HDMI screen, 1920x1280, and an Orange Pi Zero 2W | $89.71 with shipping | Sharper picture, but not cheaper, and the frame's software would have to be written again |
| The same screen and a Raspberry Pi Zero 2 W | about $66 | The Pi was sold out at all four US shops we checked |

## Version 1

| Question | Decision |
|---|---|
| Look | Classic, chosen by the owner |
| Stand | A leg that stays on and turns with a click. Nothing to lose, and easy for someone who did not build the frame |
| Wi-Fi setup | On the frame's touch screen. The screen has touch anyway, and it works without any phone or account |
| Sending from away | The mailbox in [decision 2](0002-photo-delivery.md). Each owner runs their own, for free, and the frame works without it |
| Phone apps | Source code for both, and a file to install on Android. No store, so no fees. See [decision 5](0005-phone-apps.md) |
| Name | SD Photo Frame |
| Licences | [Decision 9](0009-licences.md) |

## What this costs us

- About $23 more than the Guition unit, plus shipping.
- Waveshare works out its shipping when you order. Its [shipping page](https://www.waveshare.com/shipping) says that import duties are for the buyer.
- Two pieces and two cables to put together instead of one piece.
- Still one maker for the screen and the board.

## Not proven yet

Nobody in this project has held these parts. Before anyone calls this frame finished, somebody has to build one and go through the [first board guide](../../firmware/docs/first-board.md).
