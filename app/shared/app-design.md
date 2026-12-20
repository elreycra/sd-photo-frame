# What both apps share: look, words and behaviour

The iPhone and Android apps are separate code. This page keeps them the same for the person using them (AP1). Each app uses its own system's normal buttons, sheets and fonts. Everything else follows this page. **The look is a first proposal. The project owner decides.** A change the owner asks for in one app is written here first, then made in both.

## Look

| Use | Light | Dark |
|---|---|---|
| Wall behind the frame | `#E9E4DB` | `#2B2927` |
| The frame itself | In [frame-look.json](frame-look.json). Classic, chosen by the owner: a brown wooden rail with a light inner edge | same |
| Screen where no photo is | `#000000` | same |
| Accent for buttons | `#1F5F5B` | `#7FC4BD` |

Text is at least 17 points, buttons at least 48 points high, and every tool has a word next to its icon. Everything must still work with the phone set to large text. Short, plain words, because grandparents use this.

**Name and icon.** The app is called **SD Photo Frame**. Under the icon it says *Photo Frame*, because phones cut longer names off. The icon is [icon.svg](icon.svg), drawn by us with [make_icon.py](make_icon.py) from the same sizes and colours as the preview. The iPhone takes it as it is, without transparency. Android cuts icons into circles and other shapes, so there the wall is the background layer and the frame is the front layer, at most 66 of 108 units wide.

## Screens

**Join.** The people who use this built the frame as a hobby, got it as a gift, or only want to send photos to family. Nobody should need to know what an address, a port or a network name is. Someone who is not at the frame's home chooses *I have an invite*. See [sending from away](sending-from-away.md#joining-with-an-invite).

1. One sentence says why the app needs the home network, with a button, *before* the phone shows its own question.
2. The app looks for the frame by itself. If it finds one, it goes straight on to "Type the 6 digits on your frame". If it finds several, it asks which, by name. *Scan the code on the frame* is always there as well, as a large button. See [Scanning](#scanning).
3. If nothing is found after 8 seconds, show **"We can't see your frame yet"** while it keeps looking, with three checks in this order: "Is the frame on, and does it show 6 digits?", "Is this phone on the same Wi-Fi as the frame? A guest Wi-Fi does not work." and, if the phone says that access to the home network is switched off, a button that opens the right settings page.
4. *Type an address* is the last resort: a small link under those checks, never on the first screen. It accepts `192.168.1.23` as well as `http://192.168.1.23:8080/`.
5. Then ask once: **"Which way is your frame turned?"** See [Landscape or portrait](#landscape-or-portrait).
6. At the end, show success clearly: "You're connected to Living room" and one large button, *Choose photos*.

No error text may show a code, an address or an English message from the frame. Every problem says what to do next.

**Pick.** Opens the phone's own photo picker, for one or many. No permission to see all photos is needed. The app works on a copy.

**Photos to send.** A row or grid with each photo drawn as it will look on the frame, the suggested crop already applied. Tapping one opens the editor. One large *Send* button. *Keep full size* is a switch here, shown only while the frame answers on the home network. If it is switched on and the frame then goes out of reach, the switch disappears and the photos wait. They are never quietly shrunk.

**Editor.** From top to bottom:

1. Cancel, title, Done
2. The frame on the wall, as large as it fits, with the photo in it. Drag to move, pinch to zoom
3. *Landscape* and *Portrait*, then *Undo* and *Start again*
4. The controls of the chosen tool
5. The tools: *Crop*, *Turn*, *Light*

| Tool | Controls |
|---|---|
| Crop | Three large choices: *Fill the screen*, *Whole photo*, *My own crop*. With *Fill the screen* there is also a *Zoom* slider, for people who cannot pinch |
| Turn | *Turn* button for a quarter turn, and a *Straighten* slider from -20 to 20 degrees. Lines appear over the photo while it moves |
| Light | Sliders *Brightness*, *Contrast*, *Colour*. Double tap or a small button puts one back to the middle |

With *My own crop* the large picture changes to the photo with a box and handles, and a small frame in the corner shows the result.

If the preview is turned another way than the real frame, say so: "Your frame is turned to landscape. This picture will have black at the sides there." For a landscape picture on a portrait frame: "black above and below".

**Sending.** One row per photo with a small picture, a progress bar and a clear end: *On the frame*, *On its way*, *Waiting*, or what went wrong and what to do. The exact words are in [sending from away](sending-from-away.md#what-the-sender-sees). *Try again* where that helps.

**Frame.** At the top the choice between [landscape and portrait](#landscape-or-portrait). Then the photos on it as a grid, how full the card is, how many files were skipped and why, [sending from away](sending-from-away.md#setting-it-up-on-the-frame-screen), and the other settings. Deleting asks first and says that it cannot be undone. If the card needs attention, say so at the top and point to the frame, which prepares a card on its own touch screen: "The card in your frame has to be prepared. Look at the frame's screen, it shows what to do." The app has no button for that, and no word like FAT32. The whole screen only works at home and says so when the frame is out of reach.

## Behaviour

- **Edits** follow [editor-rules.md](editor-rules.md). The preview is drawn by the same code that makes the finished picture.
- **The waiting list is saved on the phone**, with a copy of each photo and its edit. It carries on after a lost connection and after the app was closed. One photo at a time is read and drawn, so memory stays low.
- The finished JPEG of a photo is kept until the frame has confirmed it. Sending the same bytes again is safe, because the frame keeps one copy (section 1 of the interfaces).
- **When the connection drops**, wait 2, 5, 10, then every 30 seconds, and try at once when the network comes back or the app is opened.
- **Errors that waiting will not fix** stop that photo with a message: `card_full`, a picture the frame refuses, a photo that cannot be read. A refused token asks the person to join again and keeps the photos waiting.
- **At home** means: the paired frame has answered `GET /api/v1/status` with our token, straight over the local network, a moment ago. The type of connection alone says nothing.
- **Ways to send** sit behind one small interface, `SendRoute`, with "can you reach the frame now" and "send this picture". There are two: home first, then the [mailbox](sending-from-away.md#choosing-the-way). The app picks, the person never does.
- Tokens are kept in the system's safe place, the Keychain or a key from the Android Keystore. Never in logs.
- Plain HTTP is allowed for local addresses only, on both phones. The mailbox is always HTTPS.
- The app sends the phone's time zone by name, such as `Europe/Madrid`, when the on and off hours are saved. If the frame answers `bad_request` because it does not know the name, say so and leave the old one.

## Landscape or portrait

The owner's wish: "let the user choose orientation in app". The frame can hang on a wall or stand on a shelf, so no text says "hangs" or "stands". Say **turned**. The field is called `hangs` all the same.

- **Two pictures to tap**, side by side: a small frame lying on its long side, *Landscape*, and one upright, *Portrait*. Draw them with the same code as the preview. The chosen one has a thick accent border and a tick, not only another colour. A screen reader says "Landscape, chosen".
- **Where:** at the top of the Frame screen, not inside a list of settings, and once on this phone right after joining a frame. The way the frame already uses is chosen beforehand, with a button *Continue*, so a guest who joins does not turn someone's frame by accident.
- **A tap sends only** `{"hangs":"portrait"}`. Tapping the chosen one sends nothing. While waiting, show a small spinner on the picture that was tapped.
- **It worked** when the answer has the new value, not before. Then say: "The picture has turned. Now turn your frame upright, with the cable at the bottom." or "The picture has turned. Now turn your frame onto its long side." The cable side is fixed in [home-api.md](../../docs/home-api.md).
- **No answer:** the choice jumps back. "Your frame did not answer. Try again in a moment." Do not say that nothing has changed: the answer may have been lost after the frame turned. The next `status` shows how it is, and the app follows that.
- **From then on** the editor starts with the new way. Read it from `display.hangs` in every `status`, because another phone may have changed it.
- **Photos on the list that were not edited** get a new suggested crop. **Edited photos stay as they are**, with the note about black around them. Photos already being sent do not change either.
- **Photos already on the frame never change.** If there are any, add once: "Photos already on your frame stay whole. Some may now have black around them."

## Scanning

The frame shows a code that holds `http://<the frame's host>/#c=123456`. See [home-api.md](../../docs/home-api.md).

- Before the phone asks for the camera, one sentence says why: "The camera is used only to scan the code on your frame." No picture is kept or sent.
- **Typing the digits always works too.** If the camera is refused or missing, go straight back to typing, without nagging.
- The host must be local: a name ending in `.local`, or an IPv4 address, without extra zeros in front of a number, in 10.x, 172.16 to 172.31, 192.168.x, 169.254.x or 127.x. Anything else is refused, so a strange code cannot make the app talk to the internet. [links.json](links.json) has examples to test against.
- If the host is the one a found frame announced, use the address mDNS gave. Not every phone can look up `.local` names by itself.
- A good code joins at once and says the frame's name. A code that is not ours: "That is not the code on the frame." Keep scanning.
- If the digits are refused, the frame has new ones: "The frame shows a new code now. Scan it again."

## Sending from away

Everything about the mailbox, invites and the words for them is in [sending-from-away.md](sending-from-away.md).

## The phone's Share button

Photos shared from another app land in **Photos to send**, with the suggested crop, like photos that were picked. Nothing goes out before someone presses *Send*.

- Android: the app takes one or many pictures (`ACTION_SEND`, `ACTION_SEND_MULTIPLE`, `image/*`) and opens that list.
- iPhone: a share extension copies the photos for the app and says "3 photos are ready. Open Photo Frame to send them." Apple does not let an extension open its app. An extension gets little memory, so it only copies files and never decodes a photo.
- If this phone has no frame yet, the photos are kept, the person joins first, and the list is there afterwards.
- Anything that is not a photo is left out, and the app says how many.

## Sending in the background

Leaving the app does not stop the photos that are already on their way (AP8). Each phone's own way is used, and no promise is made that it cannot keep.

- Finished pictures are sent one after the other. The next one may have to be drawn first, one at a time, so memory stays low.
- If the phone stops the app, nothing is lost. The list goes on when the app is opened, and before that if the phone gives it time.
- Android has to show a note while it works: "Sending 3 of 12 photos". Ask for permission for such notes only when someone presses *Send* for the first time, and send all the same if they say no.

## Limits for this version

Not built: captions, mirroring, editing photos already on the frame, several frames in one app.
