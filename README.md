# SD Photo Frame

**Build your own digital photo frame. Your photos live on your own card. No subscription, ever.**

![The finished frame on a table, in landscape](enclosure/classic/pictures/finished-landscape.jpg)

Print the frame, plug two cables together, turn seven screws. Then send photos from your phone, from the sofa or from the other side of the world. When the card is full, put in a bigger one.

It is a fun project for a weekend, and a present people keep on the shelf.

**[Build one](docs/build-guide.md)** · [Shopping list](hardware/shopping-list.md) · [Print files and Android app](https://github.com/elreycra/sd-photo-frame/releases/latest) · [Install the software](https://elreycra.github.io/sd-photo-frame/installer/) · [Ask or show yours](https://github.com/elreycra/sd-photo-frame/issues)

> **Status: complete on paper, waiting for its first builder.** The software, the 3D parts and both phone apps pass their tests on a computer. Nobody has built a frame with real parts yet, so expect a surprise or two. The pictures of the frame are computer drawings. If you build the first one, [tell us](https://github.com/elreycra/sd-photo-frame/issues)!

## What you get

| | |
|---|---|
| **A nice frame** | 10.1 inch touch screen, 1280 x 800, in a printed frame that looks like wood with a light inner edge. About 11 x 8 inches (29 x 20 cm) outside |
| **Stands both ways** | Turn the leg until it clicks. Landscape or portrait, or on the wall |
| **Your own card** | Photos are normal JPG files on a microSD card. Any computer can read it |
| **An editor in the app** | Crop, turn and zoom, and see how it looks in the frame before you send it |
| **Photos from anywhere** | Optional, through a small free mailbox that belongs to you. Photos are locked on the phone and only opened by your frame |
| **No camera** | Nothing in the frame has one. The board has one small microphone, because it comes that way. The software never starts it |
| **No monthly bill** | No account, and no company that can raise the price or switch your frame off |

## What it takes

| | |
|---|---|
| **Cost** | About $136 if you buy everything, about $85 if you have a card, a charger, a cable and plastic at home. Shipping and tax come on top |
| **Printing** | 7 to 18 hours, no supports, on a bed of 220 x 220 mm |
| **Building** | About an hour, with one screwdriver. No soldering, no glue |

| ![All the parts, pulled apart](enclosure/classic/pictures/exploded.jpg) | ![The frame says hello](enclosure/classic/pictures/step-9.jpg) |
|---|---|
| Nine printed parts, one screen, one board, seven screws | Plug it in, and it leads you through the rest |

## How it works

```mermaid
flowchart LR
  A[Your phone] -- home Wi-Fi --> F[Frame]
  B[Family far away] -- locked photo --> M[Your mailbox, optional]
  M --> F
  C[Computer] -- copy files --> S[(microSD card)]
  F <--> S
```

The heart is an ESP32-P4, a small chip that makers use for their own projects. It opens the photos, runs the touch screen and talks to the app. There is no Android inside, no account and no shop. The frame never waits for anybody from the internet: it only looks into your mailbox, if you made one.

## What is in here

| Folder | What | Made with |
|---|---|---|
| [docs](docs) | The [build guide](docs/build-guide.md), [what the frame must do](docs/spec.md), [the rules every part follows](docs/interfaces.md), and [why we chose what we chose](docs/decisions) | |
| [enclosure](enclosure) | The printed frame: files to print, pictures, and the model to change | Fusion, Python |
| [firmware](firmware) | The software on the frame | C, ESP-IDF |
| [app/ios](app/ios) | The iPhone app | Swift, SwiftUI |
| [app/android](app/android) | The Android app | Kotlin, Compose |
| [mailbox](mailbox) | Optional: your own mailbox, for photos from away | JavaScript, Cloudflare Workers |
| [installer](installer) | The web page that puts the software on the frame | JavaScript, Web Serial |
| [hardware](hardware) | The [shopping list](hardware/shopping-list.md). Also a circuit board of our own, on paper, which nobody needs | KiCad |

Want to try the apps without a frame? There is a [stand-in frame](app/README.md#try-it-without-a-frame) that runs on your computer.

## Make it better

Build one, design another frame, find a cheaper shop, translate the guide. [Here is how to join in](CONTRIBUTING.md).

## Licence

Build it, change it, give it away, even sell it. Just keep the credit.

- Software: [MIT](LICENSE)
- Circuit board: [CERN-OHL-P-2.0](LICENSES/CERN-OHL-P-2.0.txt)
- 3D parts, guides and pictures: [CC BY 4.0](LICENSES/CC-BY-4.0.txt)

This project uses the work of many others. They are listed in [THIRD-PARTY.md](THIRD-PARTY.md). Thank you!

The frame was designed and programmed with the help of Claude, an AI by Anthropic.
