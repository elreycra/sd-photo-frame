# Product spec

Version 0.2, 2026-12-20. Items marked *(proposed)* are our suggestion and still need a yes from the project owner.

## The idea in one paragraph

A picture frame about the size of a normal 8x10 that shows your photos. Family can send pictures to it from anywhere. The pictures are saved on an SD card in the frame, so storage is something you buy once and can upgrade by swapping the card. It is open source, cheap to build, and costs the project owner nothing to keep running.

## Who it is for

- **Builder:** puts the frame together from a kit or from parts. Comfortable following a guide, not necessarily a programmer.
- **Owner:** has the frame at home. May be the builder, or a parent or grandparent who got it as a gift.
- **Sender:** family or friend who sends photos from the phone app. Should not need an account.

## Fixed limits

| Limit | Source |
|---|---|
| Zero running cost for the project owner, however many frames exist | Owner's decision |
| Open source, buildable as a DIY kit | Owner's decision |
| Budget friendly, around the size of an 8x10 frame | Owner's decision |
| ESP32-P4 as the main chip | Owner's decision |
| Photos stored on a card the user can replace | Owner's decision |
| Real iPhone and Android apps, with a simple photo editor inside | Owner's decision |

The app stores charge a fee to publish, which is the one open exception to zero cost. See [decision 5](decisions/0005-phone-apps.md).

## What it does

Priority: **M** must, **S** should, **C** could, **W** not in version 1.

### Storage

| ID | Requirement | Priority |
|---|---|---|
| ST1 | Save every received photo to the SD card, not to built-in memory | M |
| ST2 | Let the owner swap the card without opening the frame or using tools | M |
| ST3 | Keep photos as normal JPEG files in normal folders, readable on any computer | M |
| ST4 | Show the photos already on a card that was filled on a computer | M |
| ST5 | Offer to prepare a new card, and warn clearly that this erases it | M |
| ST6 | Never change or delete the owner's photos unless they ask for it | M |
| ST7 | Show how full the card is, and stop accepting photos (not delete old ones) when full | M |
| ST8 | Survive a power cut while saving without damaging photos already on the card | M |
| ST9 | Help copy everything from an old card to a new one over Wi-Fi | C |

### Getting photos in

| ID | Requirement | Priority |
|---|---|---|
| IN1 | Accept photos from the phone app on the same Wi-Fi | M |
| IN2 | Accept photos sent from anywhere through the owner's mailbox | M |
| IN3 | Work fully with IN1 and the card alone if no mailbox is set up | M |
| IN4 | Encrypt photos on the sender's device so the mailbox cannot read them | M |
| IN5 | Delete a photo from the mailbox only after it is safely on the card | M |
| IN6 | Let a sender join by opening a link or scanning a code in the app, with no account | M |
| IN7 | Convert phone photos, HEIC included, to a JPEG the frame can show | M |
| IN8 | Let the owner block new photos by resetting the invite | M |
| IN9 | Let the owner download photos from the frame back to a phone over Wi-Fi | S |
| IN10 | Add a short caption to a photo | C |

### The app

| ID | Requirement | Priority |
|---|---|---|
| AP1 | Run on iPhone and Android with the same features | M |
| AP2 | One send button that works at home and away. The app picks the way | M |
| AP3 | Shrink photos for the screen by default | M |
| AP4 | Offer a "keep full size" switch when sending over home Wi-Fi | M |
| AP5 | See and delete photos on the frame, and change its settings, at home | M |
| AP6 | Send one or many photos, show progress, and carry on after a lost connection | M |
| AP7 | Send from the phone's Share button | S |
| AP8 | Keep sending when the app is in the background | S |

### The editor

| ID | Requirement | Priority |
|---|---|---|
| ED1 | Show the photo exactly as it will look on the frame, mat included | M |
| ED2 | Switch the preview between a landscape and a portrait frame. It starts with the way the sender's frame hangs | M |
| ED3 | Crop to the shape of the frame, or freely | M |
| ED4 | Rotate in quarter turns, and straighten a tilted photo | M |
| ED5 | Choose between filling the screen and showing the whole photo with a border | M |
| ED6 | Undo, and go back to the start | M |
| ED7 | Never change the original on the phone | M |
| ED8 | Allow sending without opening the editor. A sensible crop is suggested | M |
| ED9 | Sliders for brightness, contrast and colour | S |
| ED10 | Mirror a photo | C |
| ED11 | Edit a photo that is already on the frame | C |
| ED12 | Text, stickers, drawing and filters | W |

### Showing photos

| ID | Requirement | Priority |
|---|---|---|
| SH1 | Play a slideshow with a chosen time per photo, in order or shuffled | M |
| SH2 | Show photos the right way up, with no stretching | M |
| SH3 | Show a newly received photo soon after it arrives | S |
| SH4 | Turn the screen off and on at set hours | S |
| SH5 | Treat each folder on the card as an album | S |
| SH6 | Pair two portrait photos side by side on the landscape screen | C |
| SH7 | Work hanging in landscape or portrait, as set by the owner | M |

### Setup and care

| ID | Requirement | Priority |
|---|---|---|
| SU1 | Join Wi-Fi from a phone, with instructions shown on the frame | M |
| SU2 | Update the frame's software from the card or over Wi-Fi, and recover from a failed update | M |
| SU3 | Install the first firmware from a browser over USB | S |
| SU4 | Keep showing photos when Wi-Fi or the internet is down | M |

### Not in version 1

Video, sound, battery power, camera, Google Photos or iCloud sync, calendar, sending from a computer over Wi-Fi, several frames in one account.

## How well it does it

All numbers are *(proposed)* and have to be measured on real hardware.

| ID | Quality | Target |
|---|---|---|
| Q1 | Time from power on to first photo | 5 seconds or less |
| Q2 | Time to show the next photo | No visible wait. It is prepared before it is needed |
| Q3 | Library size | 20,000 photos on one card |
| Q4 | Card size | 8 GB to 512 GB tested, with no built-in upper limit below 2 TB |
| Q5 | Sending over home Wi-Fi | 20 photos in 60 seconds |
| Q6 | Arrival from the mailbox | Within 2 minutes when the frame is online |
| Q7 | Mailbox use per frame | Fits the host's free plan with 200 photos a day |
| Q8 | Cost of a full build, without card and frame | $70 for the custom board version, to be checked against real quotes |
| Q9 | Cost to the project owner per extra frame in use | $0 |
| Q10 | Wi-Fi password, mailbox key and tokens | Stored on the chip, never on the removable card |
| Q11 | Editor preview compared with the real screen | Same crop and borders, to within 2 pixels |

## The hardware in short

- 10.1 inch, 1280x800 screen with a mat, sized to sit in a store-bought 8x10 frame. See [decision 4](decisions/0004-screen-and-frame.md).
- ESP32-P4 with an ESP32-C6 for Wi-Fi, because the P4 has no radio of its own. See [decision 1](decisions/0001-main-chip.md).
- Full-size SD slot on the custom board, reachable from the edge or back. Full-size takes microSD too, with the usual adapter. The board used for the first prototype has an open microSD slot.
- USB-C power, 5 V.
- One or two buttons. No touch screen on the custom board *(proposed)*, to save money, since the phone does the rest. The buttons must be reachable with the frame assembled.

## How the parts connect

```mermaid
flowchart LR
  PC[Computer] -- copies files --> SD[(SD card)]
  PH[App at home] -- home Wi-Fi --> FR[Frame]
  PA[App away] -- encrypted photo --> MB[(Owner's mailbox)]
  FR -- checks for new photos --> MB
  FR <-- saves and reads --> SD
  FR --> SC[Screen]
```

What to notice: the frame always calls the mailbox, never the other way round. That is why it works behind a normal home router with no setup.

## Assumptions

1. "Download from away or through Wi-Fi" means sending photos to the frame. Getting them back out is IN9.
2. Computers add photos by copying them to the card. The app is for phones.
3. Owners who want remote sending can create one free account with the mailbox host. Senders never need one.
4. "Keep full size" keeps the edits and drops only the shrinking. The untouched original stays on the phone.

## Open questions, most important first

1. Is the mailbox the agreed way to send from away? See [decision 2](decisions/0002-photo-delivery.md).
2. Who pays the store fees, and when? Nothing is due until the apps are published. See [decision 5](decisions/0005-phone-apps.md).
3. Will kits be sold, and by whom? Selling brings radio and safety rules that sharing files does not.
4. What is the real name?
