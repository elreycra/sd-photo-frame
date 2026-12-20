# Build your frame

![The finished frame on a table](../enclosure/classic/pictures/finished-landscape.jpg)

You are going to make a picture frame that gets new photos from your phone, keeps them on a card that belongs to you, and never asks for a subscription. You print the frame, plug two cables together and turn seven screws. No soldering, no glue, no typing of commands.

It also makes a very good present.

| | |
|---|---|
| **Cost** | About $136 if you buy everything, plus some shipping and tax. About $85 if you already have a card, a charger, a cable and plastic. See the [shopping list](../hardware/shopping-list.md) |
| **Printing** | 7 to 18 hours, depending on your printer. You can sleep through most of it |
| **Building** | About an hour |
| **Tools** | One small Phillips screwdriver (PH1), household tape, a 3D printer or a friend with one |
| **Skill** | If you can build a flat-pack shelf, you can build this |

> **Be the first!** Nobody has built this frame with real parts yet. Everything was tested on a computer only. If you like to be sure, wait until somebody has. If you like an adventure, start with the small [fit test](#2-print), test the parts [on the table](#3-wake-it-up-on-the-table), and [tell us how it goes](https://github.com/elreycra/sd-photo-frame/issues).

**Good to know before you buy:** nothing in this frame has a camera. The board has one tiny microphone, because it comes that way. The frame's software never starts it.

## Stay safe

- Use a 5 V, 3 A USB-C supply from a brand you trust, with the right plug for your country.
- Unplug the frame before you touch the inside or a cable.
- Print in PETG, not PLA. The electronics get warm, and nobody has measured yet how warm.
- For the first days, do not leave the frame on when you are out or asleep. Feel the back now and then. If it gets too hot to keep your hand on it, or it smells, unplug it.
- Keep the slots in the back open, and the frame out of the sun.
- The seven screws are small. Keep them away from little children and pets.

## 1. Shop

Use the [shopping list](../hardware/shopping-list.md). It has seven lines, with links.

**The one mistake to avoid:** get the board **without** soldered pins, "Board only (Standard Ver.)". The versions called KIT-A and KIT-B come with a camera, and their pins do not fit.

**The other one:** the seven screws have to be exactly M2.5 x 12 mm. Longer ones can damage the screen.

While you wait for the parcel, print.

## 2. Print

![The small test pieces](../enclosure/classic/pictures/fit-test.jpg)

1. **Print the fit test first.** It takes 20 to 45 minutes and shows if your printer is exact enough. [What to check](../enclosure/README.md#1-print-the-fit-test)
2. **Print the nine parts.** All files are in one [download](https://github.com/elreycra/sd-photo-frame/releases/latest). No supports. The [print table](../enclosure/README.md#2-print-the-parts) has the settings and a hint for every common printer size.

**Make it yours:**

- Any colour works. Dark brown with a cream inner edge looks like wood. Black and white looks like a gallery. Bright yellow makes people smile.
- One colour is cheaper and just as good.
- Press a [message into the back](../enclosure/README.md#a-message-for-a-gift), like "For Grandma, with love".

## 3. Wake it up on the table

Do this before you build. It is much easier to fix a cable now than later.

Lay the screen face down on a soft cloth, and keep the board on something that does not conduct, like the cardboard box.

**Install the software**

1. Connect only the board to your computer, with a USB-C cable that can carry data. The board has one USB-C socket.
2. Open the [installer](https://elreycra.github.io/sd-photo-frame/installer/) in Chrome or Edge on a computer.
3. Press **Install** and choose the line that appears when you plug in the board. A photo slowly develops on the page. When it is sharp, you are done.
4. Unplug the board.

**Connect the screen**

Nothing may be plugged into the wall or the computer now.

| Cable | From the screen | To the board |
|---|---|---|
| The wide white ribbon | The wide socket | The socket marked **DISPLAY**. Not the one marked CAMERA |
| The thin red and black one | The small socket | The white plug marked **USB**, with V, D-, D+ and G next to it |

- The wide sockets have a small latch. Pull it open, slide the cable straight in, and push the latch back. On the screen, the metal contacts face you ([Waveshare's note](https://www.waveshare.com/wiki/10.1-DSI-TOUCH-A)).
- Do not fold or pull the ribbon. Loose bends are fine.
- We do not know yet which way the contacts face at the board. Look into the socket: its little metal springs are on one side, and the contacts have to touch them. If the screen stays dark, unplug everything and turn this end around. **Remember which way round it worked**, or take a photo. You need it again in part 4.
- **Look twice: red has to go to V, and black to G.** The wrong way round can damage the screen.

**Switch it on**

1. Put the card into the board.
2. Plug in the USB-C supply.
3. The screen says **Hello!** Do a little dance.

If it does not, look at [If something does not work](#if-something-does-not-work).

Then unplug everything again, and leave the software where it is.

## 4. Build

![All the parts](../enclosure/classic/pictures/exploded.jpg)

Put on some music and follow the [nine steps with pictures](../enclosure/README.md#3-build-it). Come back here when the frame stands on your table.

## 5. Say hello

![The first screens: hello, choose your Wi-Fi, add a phone](pictures/first-start.png)

The frame leads you through it:

1. Tap **Start** and choose your Wi-Fi.
2. Type the password on the screen. It stays inside the frame and is never written to the card.
3. The frame may ask to prepare the card. **That erases the card**, so use an empty one.
4. It shows a number and a code to scan. They are for the app.

Later, tap the screen at any time to add another phone, change the Wi-Fi or turn the picture. Swipe for the next photo.

## 6. Send your first photo

| Your phone | How to get the app |
|---|---|
| Android | [Download the file that ends in `.apk`](https://github.com/elreycra/sd-photo-frame/releases/latest) on your phone, open it and allow the installation. Android warns you, because the app is not from its shop. Or [build it yourself](../app/android/README.md) |
| iPhone | [Build it yourself](../app/ios/README.md) with a Mac. Apple allows no simple download outside its shop, and a place in the shop costs $99 a year |

Open the app on the same Wi-Fi as the frame, and type the number or scan the code. Then pick a photo, move and zoom it until it looks right, and send it. The app shows your photo in the frame before you send it.

**No app?** It works without one, too. Take the card out, put it into a computer and copy your JPG photos onto it. Every folder you make becomes an album. Put the card back, and they show up.

**From far away:** the frame can also get photos from family in other places. For that you need a [small mailbox of your own](../mailbox/README.md). It is free, it is optional, and it only ever sees locked photos. You can add it any time.

## 7. Give it away

A frame like this is a lovely present for someone who does not like computers. Prepare it so that they only have to plug it in:

- Load some photos before you wrap it. An empty frame is a boring present.
- Put your own phone on it, and the phones of the family.
- Add the mailbox, so that you can send photos to it from your home.
- Their Wi-Fi is different from yours. Set it up on your first visit, or write down the steps from [part 5](#5-say-hello) on a card.
- Pack the spare screws and a note with your name.

## If something does not work

| What you see | Try this |
|---|---|
| The installer shows no line for the board | Another USB cable first, because many only charge. Then another socket on the computer |
| The installer cannot connect | Hold the small **BOOT** button on the board while you plug in the cable. Let go and try again |
| The screen stays dark | Unplug. Is red on V? Is the ribbon in the socket marked DISPLAY, straight, all the way in and locked at both ends? Then turn the end at the board around, as in [part 3](#3-wake-it-up-on-the-table) |
| The screen shows plain colours and no words | It tests itself. Unplug it, check the ribbon and try again. If it stays like that, please [tell us](https://github.com/elreycra/sd-photo-frame/issues) |
| The screen flickers or the frame starts again and again | The supply is too weak. Use one with 5 V and 3 A |
| "This card needs to be prepared" | Cards over 32 GB usually need this once. Save what is on the card first, because it will be erased |
| The app does not find the frame | Phone and frame have to be on the same Wi-Fi, and not on a guest network |
| Touch works in the wrong place, or the picture is upside down | That one is for us. Please [tell us](https://github.com/elreycra/sd-photo-frame/issues) |
| Something else | [Ask here](https://github.com/elreycra/sd-photo-frame/issues). Say what you did, what you saw, and add a photo |

**If something breaks later:** nothing is glued. [Take it apart](../enclosure/README.md#5-take-it-apart), print the part again or swap the piece. Your photos are on the card, and any computer can read it.

## Show it

When your frame works, please [show us a photo](https://github.com/elreycra/sd-photo-frame/issues). We would love to see where it ended up.
