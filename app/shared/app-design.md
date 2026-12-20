# What both apps share: look, words and behaviour

The iPhone and Android apps are separate code. This page keeps them the same for the person using them (AP1). Each app uses its own system's normal buttons, sheets and fonts. Everything else follows this page. **The look is a first proposal. The project owner decides.** A change the owner asks for in one app is written here first, then made in both.

## Look

| Use | Light | Dark |
|---|---|---|
| Wall behind the frame | `#E9E4DB` | `#2B2927` |
| Frame moulding | `#2E2824` | `#15120F`, with a thin lighter edge |
| Mat | `#F8F5EE` | same |
| Screen where no photo is | `#000000` | same |
| Accent for buttons | `#1F5F5B` | `#7FC4BD` |

Text is at least 17 points, buttons at least 48 points high, and every tool has a word next to its icon. Everything must still work with the phone set to large text. Short, plain words, because grandparents use this.

## Screens

**Join.** Says in one sentence why the app needs the home network, with a button, *before* the phone shows its own question. Then it lists frames found on the Wi-Fi. If none is found, an address can be typed. Then the 6 digits shown on the frame. *Scan the code on the frame* does both steps at once. See [Scanning](#scanning).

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

If the preview hangs another way than the real frame, say so: "Your frame hangs in landscape. This picture will have black at the sides there."

**Sending.** One row per photo with a small picture, a progress bar and a clear end: *On the frame*, *Waiting for the frame*, or what went wrong and what to do. *Try again* where that helps.

**Frame.** Photos on it as a grid, how full the card is, how many files were skipped and why, and settings. Deleting asks first and says that it cannot be undone. The whole screen only works at home and says so when the frame is out of reach.

## Behaviour

- **Edits** follow [editor-rules.md](editor-rules.md). The preview is drawn by the same code that makes the finished picture.
- **The waiting list is saved on the phone**, with a copy of each photo and its edit. It carries on after a lost connection and after the app was closed. One photo at a time is read and drawn, so memory stays low.
- The finished JPEG of a photo is kept until the frame has confirmed it. Sending the same bytes again is safe, because the frame keeps one copy (section 1 of the interfaces).
- **When the connection drops**, wait 2, 5, 10, then every 30 seconds, and try at once when the network comes back or the app is opened.
- **Errors that waiting will not fix** stop that photo with a message: `card_full`, a picture the frame refuses, a photo that cannot be read. A refused token asks the person to join again and keeps the photos waiting.
- **At home** means: the paired frame has answered `GET /api/v1/status` with our token, straight over the local network, a moment ago. The type of connection alone says nothing.
- **Ways to send** sit behind one small interface, for example `SendRoute` with "can you reach the frame now" and "send this picture". Version 1 has one, `HomeRoute`. The mailbox is **not agreed and not built**. It will become a second one, without changing the waiting list or the screens.
- Tokens are kept in the system's safe place, the Keychain or a key from the Android Keystore. Never in logs.
- Plain HTTP is allowed for local addresses only, on both phones.
- The app sends the phone's time zone by name, such as `Europe/Madrid`, when the on and off hours are saved. If the frame answers `bad_request` because it does not know the name, say so and leave the old one.

## Scanning

The frame shows a code that holds `http://<the frame's host>/#c=123456`. See [home-api.md](../../docs/home-api.md).

- Before the phone asks for the camera, one sentence says why: "The camera is used only to scan the code on your frame." No picture is kept or sent.
- **Typing the digits always works too.** If the camera is refused or missing, go straight back to typing, without nagging.
- The host must be local: a name ending in `.local`, or an IPv4 address in 10.x, 172.16 to 172.31, 192.168.x, 169.254.x or 127.x. Anything else is refused, so a strange code cannot make the app talk to the internet. [links.json](links.json) has examples to test against.
- If the host is the one a found frame announced, use the address mDNS gave. Not every phone can look up `.local` names by itself.
- A good code joins at once and says the frame's name. A code that is not ours: "That is not the code on the frame." Keep scanning.
- If the digits are refused, the frame has new ones: "The frame shows a new code now. Scan it again."

## Limits for this version

Not built: sending from away, the Share button (AP7), sending in the background (AP8), captions, mirroring, editing photos already on the frame.
