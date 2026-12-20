# SD Photo Frame (working name)

An open source digital photo frame you build yourself. You print the frame on a 3D printer, buy a screen with the electronics built in and a few screws, and put it together with a screwdriver. Your photos live on an SD card inside the frame. When you run out of space, you put in a bigger card. There is no subscription and no company holding your pictures.

**Status:** early design. The firmware core and the Android app are here and pass their tests on a computer and in an emulator, against a stand-in frame. The iPhone app is being finished. The frame's look is chosen but only sketched, and the choice of screen is open again, see [decision 7](docs/decisions/0007-all-in-one-screen.md). Nothing has run on real hardware yet.

## What makes it different

Frames without a subscription already exist, and some play photos from a card. This one puts it all together in the open: photos sent to you are saved as normal files on your own card, sending from away does not depend on any company, and the whole design is yours to build, repair and change. See [docs/research.md](docs/research.md).

## Three ways to add photos

1. **Card:** copy photos onto the SD card with a computer.
2. **Home Wi-Fi:** send them from the iPhone or Android app.
3. **Away from home:** use the same app. Photos wait, encrypted, in a small mailbox that you own, until your frame picks them up.

The first two work without any account. The third is optional.

The app has a simple editor that shows how each photo will look on the frame before you send it.

## Where things are

| Folder | What it holds |
|---|---|
| [docs/spec.md](docs/spec.md) | What the frame must do |
| [docs/plan.md](docs/plan.md) | Milestones, order of work, risks |
| [docs/interfaces.md](docs/interfaces.md) | The rules every part has to agree on |
| [docs/decisions](docs/decisions) | Why we chose what we chose |
| [hardware](hardware) | Our own circuit board, an optional extra |
| [firmware](firmware) | Code that runs on the frame |
| [enclosure](enclosure) | The 3D printed frame |
| [app](app) | iPhone app and Android app, each with the photo editor |
| [mailbox](mailbox) | Small relay each owner runs for free |

## Licence

Not chosen yet. It has to be settled before this repo goes public. The proposal is in [docs/plan.md](docs/plan.md#before-going-public).
