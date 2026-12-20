# Plan

Version 0.3, 2026-12-20. No dates yet, because we do not know how many hours a week go into this. The order matters more.

## Milestones

| # | Milestone | Done when | Needs |
|---|---|---|---|
| M0 | Spec agreed | Owner has answered the open questions in the spec | Nothing |
| M1 | Photos on a screen | Prototype board plays a slideshow from its SD card | Board in hand |
| M2 | Photos over home Wi-Fi | The app sends 20 photos, edited ones look like their preview, and all survive a power cut | M1, app |
| M3 | Photos from anywhere | A phone on mobile data sends a photo and it lands on the card, with the mailbox holding only encrypted bytes | M2, mailbox |
| M4 | Looks like a picture frame | Prototype sits in a store-bought 8x10 frame with a printed back and mat | M1, enclosure |
| M5 | Custom board works | Our own KiCad board runs the same firmware | M1, hardware |
| M6 | Someone else can build it | A person outside the project builds one using only the guide | M3, M4, M5 |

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
  M1 --> M5[M5 Custom board]
  HW --> M5
  M3 --> M6[M6 Others can build it]
  M4 --> M6
  M5 --> M6
```

All four parts can start once the spec is agreed. The app, its editor and the mailbox can be built and tested without any hardware. Firmware can start on a computer, but **M1 needs a real board**, and almost everything waits for M1. Getting a prototype board early is the best way to save time.

## Stop and check points

- **Before ordering custom boards (real money):** M1 is done, the power, screen and card parts of the schematic have been checked by a second person, and real quotes show the custom board beats the ready-made one on price. If it does not, ship the kit around the ready-made board and keep the custom one for later.
- **Before going public:** see below.

## Risks

Chance and impact from 1 to 5, biggest first.

| Risk | C | I | Score | What we do | Warning sign |
|---|---|---|---|---|---|
| Custom board costs more than the ready-made one | 4 | 4 | 16 | Get quotes early. Keep the ready-made board as a supported option | Screen quote alone passes half the budget |
| Large photos from cameras do not fit in memory | 4 | 4 | 16 | Test 12, 24 and 48 megapixel files in M1. Shrink while decoding | Crashes or skipped files |
| New exFAT cards are refused and people lose patience | 4 | 4 | 16 | Excellent on-screen message, card goes in the frame first, get licence advice | Testers fill the card first |
| High speed screen or card lines fail on the first board | 3 | 5 | 15 | Follow the reference design, 4 layers or more, plan for two board versions | Screen flickers, card only works slowly |
| An existing frame already does enough of this | 3 | 4 | 12 | Check how Pexar stores received photos before spending money. Lean on open design and independence | Pexar saves straight to the card |
| Remote setup is too hard for non-technical owners | 4 | 3 | 12 | Card and home Wi-Fi never need it. One-click deploy once the repo is public | Testers give up during setup |
| The yearly Apple fee is not paid and iPhone senders lose the app | 3 | 4 | 12 | Decide before publishing who pays. Keep the mailbox rules open so others can publish an app | Renewal notice |
| Power cut damages the card | 2 | 5 | 10 | Save to temp, then move. Pull the plug 100 times during saving as a test | Files with zero bytes |
| Screen model is discontinued | 3 | 3 | 9 | Choose one with at least two sellers, keep the screen settings in one file | Long delivery times |
| Free host changes its limits | 2 | 4 | 8 | Small documented mailbox, easy to move | Announcement from the host |

## Costs

**For the project owner**

| Item | Cost |
|---|---|
| GitHub, web installer, mailbox hosting | $0, each owner runs their own mailbox |
| Prototype screen and plain board | $83.98 before shipping, read on 2026-12-20 |
| Google Play, when publishing | $25 once |
| Apple App Store, when publishing | $99 a year. The one running cost, still to be accepted |
| 8x10 frame, SD card, USB-C supply, printing material | Not priced yet |
| First custom boards | Not priced yet, decided at the check point above |

**For a builder:** the goal is $70 without card and frame. It is a goal, not a quote.

What the circuit board session worked out from price lists, for board and Waveshare screen together:

| | 10 units | 100 units | 1,000 units |
|---|---|---|---|
| Our own board | $84.47 | $66.68 | $63.94 |
| Ready-made board | $81.70 | $80.58 | $80.58 |

So our own board only pays off from about 100 frames. A cheaper bare screen would change that more than anything else, and needs prices from sellers.

## Before going public

1. Choose licences. Proposal: Apache-2.0 for firmware, apps and mailbox, CERN-OHL-P-2.0 for the board and enclosure, CC BY 4.0 for the guides. All three let others sell kits. If that is not wanted, choose the share-alike CERN-OHL-S and GPL instead.
2. Check the whole git history for passwords, keys and personal details. Every commit also carries its author's email address, so consider publishing with a fresh history.
3. Pick a real name and check that nobody else is using it.
4. Add a safety note about power supplies, and a note that people who sell kits are responsible for the rules where they sell.
