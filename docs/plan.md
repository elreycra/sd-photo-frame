# Plan

Version 0.5, 2026-12-20. No dates yet, because we do not know how many hours a week go into this. The order matters more.

## Milestones

| # | Milestone | Done when | Needs |
|---|---|---|---|
| M0 | Spec agreed | Owner has answered the open questions in the spec | Nothing |
| M1 | Photos on a screen | The all-in-one unit plays a slideshow from its SD card, and passes the tests in [decision 7](decisions/0007-all-in-one-screen.md) that do not need Wi-Fi or a frame | Unit in hand |
| M2 | Photos over home Wi-Fi | The app sends 20 photos, edited ones look like their preview, and all survive a power cut | M1, app |
| M3 | Photos from anywhere | A phone on mobile data sends a photo and it lands on the card, with the mailbox holding only encrypted bytes | M2, mailbox |
| M4 | Looks like a picture frame | The prototype sits in a fully printed frame that someone would put on their shelf | M1, enclosure |
| M5 | Optional: our own board works | Our own KiCad board runs the same firmware. On hold, nothing waits for it | M1, hardware |
| M6 | Someone else can build it | A person outside the project buys the parts, prints the frame and builds it in about an hour, using only the guide | M2, M4, guide |

## What can happen at the same time

```mermaid
flowchart LR
  M0[M0 Spec] --> FW[Firmware]
  M0 --> AM[App and mailbox]
  M0 --> HW[KiCad board]
  M0 --> EN[Enclosure]
  FW --> M1[M1 Slideshow]
  M1 --> M2[M2 Home Wi-Fi]
  AM --> M2
  M2 --> M3[M3 Anywhere]
  AM --> M3
  EN --> M4[M4 In a frame]
  M1 --> M4
  M1 -.-> M5[M5 Own board, optional]
  HW -.-> M5
  M2 --> M6[M6 Others can build it]
  M4 --> M6
  GU[Shopping list and guide] --> M6
```

All four parts can start once the spec is agreed. The app, its editor and the mailbox can be built and tested without any hardware. Firmware can start on a computer, but **M1 needs a real board**, and almost everything waits for M1. Getting a prototype board early is the best way to save time.

## Stop and check points

- **Before ordering custom boards (real money):** M1 is done, the power, screen and card parts of the schematic have been checked by a second person, and real quotes show the custom board beats the ready-made unit on price. Since [decision 6](decisions/0006-printed-kit.md) the kit uses a ready-made unit, so this only comes up if there is a reason for our own.
- **Before going public:** see below.

## Risks

Chance and impact from 1 to 5, biggest first.

| Risk | C | I | Score | What we do | Warning sign |
|---|---|---|---|---|---|
| New exFAT cards are refused and people lose patience | 4 | 4 | 16 | Excellent on-screen message, card goes in the frame first, get licence advice | Testers fill the card first |
| The unit comes in three versions, and the wrong software shows a bad picture or none | 4 | 4 | 16 | Let the installer pick the version, and show the builder how to tell them apart | Washed-out picture, black screen |
| Builders give up because it is too hard or the parts are too hard to get | 3 | 5 | 15 | The limits in [decision 6](decisions/0006-printed-kit.md). Let someone outside the project build one early | Questions that the guide should have answered |
| The all-in-one unit goes out of sale | 3 | 5 | 15 | One settings file per board. Keep the Waveshare parts as a backup, and our own circuit diagram as a last way out | Long delivery times, price jumps |
| High speed screen or card lines fail on the first board | 3 | 5 | 15 | Follow the reference design, 4 layers or more, plan for two board versions | Screen flickers, card only works slowly |
| An existing frame already does enough of this | 3 | 4 | 12 | Check how Pexar stores received photos before spending money. Lean on open design and independence | Pexar saves straight to the card |
| Remote setup is too hard for non-technical owners | 4 | 3 | 12 | Card and home Wi-Fi never need it. One-click deploy once the repo is public | Testers give up during setup |
| The yearly Apple fee is not paid and iPhone senders lose the app | 3 | 4 | 12 | Decide before publishing who pays. Keep the mailbox rules open so others can publish an app | Renewal notice |
| Card and Wi-Fi disturb each other, or pulling the card freezes both | 3 | 4 | 12 | Firmware tests for it on a computer now and on the first unit. Newer ESP-IDF releases should bring a fix. The backup parts share the same controller, so they only help if they pass the same test | Wi-Fi drops while photos load |
| Power cut damages the card | 2 | 5 | 10 | Save to temp, then move. Pull the plug 100 times during saving as a test | Files with zero bytes |
| Large photos from cameras do not fit in memory | 2 | 4 | 8 | Computer tests with up to 48 megapixels need about 0.1 MB. Confirm on the board in M1 | Crashes or skipped files |
| Free host changes its limits | 2 | 4 | 8 | Small documented mailbox, easy to move | Announcement from the host |

## Costs

**For the project owner**

| Item | Cost |
|---|---|
| GitHub, web installer, mailbox hosting | $0, each owner runs their own mailbox |
| One all-in-one unit | $60.99 on offer, normally $69.31, listed with free shipping, read on 2026-12-20. Import tax not checked |
| Google Play, when publishing | $25 once |
| Apple App Store, when publishing | $99 a year. The one running cost, still to be accepted |
| microSD card, USB-C supply, cable, plastic, screws | About $46 plus one shop's shipping and $7 for the other. The screws are a placeholder, see the [shopping list](../hardware/shopping-list.md) |
| Our own boards | On hold |

**For a builder:** the same parts as the prototype. The first [shopping list](../hardware/shopping-list.md) comes to $113.71, plus one shop's shipping and tax, so the earlier goal of $70 is out of reach for someone who buys everything.

What the circuit board session worked out from price lists, for board and Waveshare screen together:

| | 10 units | 100 units | 1,000 units |
|---|---|---|---|
| Our own board | $84.47 | $66.68 | $63.94 |
| Ready-made board | $81.70 | $80.58 | $80.58 |

The all-in-one unit costs $60.99 for a single piece, so with this screen our own board is dearer at every number we priced. At the unit's normal price of $69.31 our board would be slightly cheaper at 100 and at 1,000 pieces, before shipping for its parts. A bare panel could pay off from roughly 25 to 50 frames, if one is found that fits. See [hardware/parts-and-cost.md](../hardware/parts-and-cost.md).

## Before going public

1. Choose licences. Proposal: Apache-2.0 for firmware, apps and mailbox, CERN-OHL-P-2.0 for the board and enclosure, CC BY 4.0 for the guides. All three let others sell kits. If that is not wanted, choose the share-alike CERN-OHL-S and GPL instead.
2. Check the whole git history for passwords, keys and personal details. Every commit also carries its author's email address, so consider publishing with a fresh history.
3. Pick a real name and check that nobody else is using it.
4. Add a safety note about power supplies and warm electronics in printed plastic, and a note that people who sell kits are responsible for the rules where they sell.
