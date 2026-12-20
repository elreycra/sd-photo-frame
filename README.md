# SD Photo Frame (working name)

An open source digital photo frame you build yourself. Your photos live on an SD card inside the frame. When you run out of space, you put in a bigger card. There is no subscription and no company holding your pictures.

**Status:** planning. Nothing has been built or tested yet.

## What makes it different

Frames without a subscription already exist, and some play photos from a card. This one puts it all together in the open: photos sent to you are saved as normal files on your own card, sending from away does not depend on any company, and the whole design is yours to build, repair and change. See [docs/research.md](docs/research.md).

## Three ways to add photos

1. **Card:** copy photos onto the SD card with a computer.
2. **Home Wi-Fi:** open the frame's own web page on your phone and pick photos.
3. **Away from home:** open the same app on the internet and send photos. They wait, encrypted, in a small mailbox that you own, until your frame picks them up.

The first two work without any account. The third is optional.

## Where things are

| Folder | What it holds |
|---|---|
| [docs/spec.md](docs/spec.md) | What the frame must do |
| [docs/plan.md](docs/plan.md) | Milestones, order of work, risks |
| [docs/interfaces.md](docs/interfaces.md) | The rules every part has to agree on |
| [docs/decisions](docs/decisions) | Why we chose what we chose |
| [hardware](hardware) | KiCad circuit board |
| [firmware](firmware) | Code that runs on the frame |
| [enclosure](enclosure) | 3D printed parts and the mat |
| [app](app) | Web app for phones and computers |
| [mailbox](mailbox) | Small relay each owner runs for free |

## Licence

Not chosen yet. It has to be settled before this repo goes public. The proposal is in [docs/plan.md](docs/plan.md#before-going-public).
