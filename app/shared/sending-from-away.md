# Sending from away

How both apps use the owner's mailbox. What the mailbox and the frame do is in [interfaces.md](../../docs/interfaces.md), sections 4 and 5, and at the end of [home-api.md](../../docs/home-api.md). Examples to test against: [invites.json](invites.json) for addresses, passwords and invites, and [envelope.json](../../docs/test-vectors/envelope.json) for the encryption.

The mailbox is optional. Without one, everything else works as before, and the app does not push people to set one up.

## Two ways to join

| | With the 6 digits, at home | With an invite, from anywhere |
|---|---|---|
| Send at home | Yes | Through the mailbox |
| Send from away | Yes, once the frame has a mailbox | Yes |
| See and delete photos, change settings | Yes, at home | No |

- A phone that joined at home gets the invite **by itself**. Whenever it reaches the frame and `status.mailbox.state` is not `off`, it asks `GET /api/v1/mailbox` and keeps the invite. So the owner never opens their own invite, and a new invite arrives the next time the phone is at home. With `off`, or an answer without `invite`, the phone forgets the invite that came from this frame.
- An invited phone can join at home later with the 6 digits. Then it can do both.
- One app sends to one frame. Several frames are not in version 1.

## Joining with an invite

On the first screen, under the button that looks for the frame: **"I have an invite"**. It leads to *Scan the code* and *Paste the link*. Opening the link on the phone works as well: the mailbox page has a button that opens the app. Scanning and pasting are the safer ways, because they do not use that page. Whoever controls the mailbox could change it and read the key there. So the app always offers both.

1. **Always ask first**, also when the invite came from a link: "Send photos to this frame?" with the mailbox's name in small text under it, then *Yes, connect* and *No*. Any web page or message can open such a link, so it must never connect by itself.
2. Then: "You're connected. Photos you send go to the frame by themselves." and the large button *Choose photos*. The invite does not hold the frame's name, so call it "the frame".
3. The editor starts with the shape in `d`. There is no question about landscape or portrait, because only the owner chooses that.

If this phone already has a frame:

| The invite | The app |
|---|---|
| Same mailbox and same `b` | Takes the new token and key without a question: "Your invite is up to date." |
| Another one, nothing is waiting | "This phone sends to Living room. Send to the other frame instead?" *Use the other frame*, *Keep this one* |
| Another one, photos are waiting | "3 photos are still waiting for Living room. Send them or take them off the list first." It must never send a photo to another frame than the one it was chosen for |

**Reading an invite.** It is `https://<mailbox>/#b=…&t=…&k=…&d=…` or `photoframe://join#u=<mailbox>&b=…`. `b` is 22 to 100 characters of base64url, `t` is 22 to 128, `k` is exactly 43. `d` is two numbers. If it is missing or odd, use landscape. A field that appears twice makes the invite bad. The scanner on the Join screen takes this code and the one on the frame, so nobody has to know which is which.

**The invite is a key.** It goes into the Keychain or behind a key from the Android Keystore, never into logs, a crash report, a file or a backup. Once the app has read a link, it forgets the link. The part after the `#` is never sent to anyone.

## Setting it up, on the Frame screen

A part called **Sending from away**, at home only, like the other settings.

| `state` | Shown |
|---|---|
| `off` | "Family can send photos from anywhere. You need a mailbox of your own for that. It is free, and you set it up once on a computer." *How to get a mailbox* opens the [guide](../../mailbox/README.md) on GitHub. *Connect my mailbox* opens the form |
| `ok` | "On. Last checked 2 minutes ago." `lastCheck` is missing until the first look, also right after setting it up. Then only "On." *Share the invite*, *Show a code to scan*, *Make a new invite*, *Turn off* |
| `unreachable` | "The frame cannot reach the mailbox. Photos from away wait there. Check that your home has internet." The same buttons |
| `wrong_password` | "The mailbox did not accept the frame. Type its address and password again." The form, with the address filled in. Invites stay good |
| The call is unknown (`not_found`) | "Your frame needs newer software for this." |

**The form:** *Address* and *Password*, with a button to show the password, then *Connect*. Cut spaces and line ends from both ends of both. Fill in `https://` if it is missing, and drop a `/` at the end. Check the password before sending it: 16 to 200 plain characters. The frame talks to the mailbox while the app waits, so wait up to 30 seconds and say "Connecting. This can take half a minute." **The app never keeps the password.**

| Answer | Words |
|---|---|
| Worked | "Sending from away is on." with *Share the invite* |
| `bad_request`, or the address makes no sense | "That does not look like a mailbox address. It looks like https://photo-mailbox.ana.workers.dev" |
| `mailbox_unreachable` | "The mailbox did not answer. Check the address, and that your home has internet. After several wrong passwords, wait a minute." |
| `mailbox_password` | "The mailbox says that this is not its password." |
| Password too short | "The password has at least 16 characters." |
| Other characters in it | "Use only letters without accents, digits and normal signs." |

**Sharing.** The first time, say: "Anyone with this invite can send photos to your frame. Give it only to people you trust." Then the phone's own share sheet, with this text: "With this you can send photos to our picture frame. Install the SD Photo Frame app, then open this link: …" *Show a code to scan* fills the screen with the same link as a code, black on white also in dark mode. The app draws it itself. Never use a website for that.

**Make a new invite** asks first: "Old invites stop working, and every phone has to join again. Photos already on the frame stay." It is `POST /api/v1/invite/reset`. Keep the new token from the answer, then ask for the new invite. Its key can be the same as before. What blocks old invites is the new token. With `mailbox_unreachable` or `mailbox_password` say: "Nothing has changed. The frame could not reach the mailbox, so old invites still work."

**Turn off** asks first: "Nobody can send from away any more. Photos that are still in the mailbox are deleted." It is `DELETE /api/v1/mailbox`.

## Choosing the way

There is one *Send* button (AP2). For every photo the app looks for a way in this order:

1. **Home**, if this phone joined at home and the frame answers `status` with our token. Give that at most 5 seconds. Without Wi-Fi, skip it.
2. **Mailbox**, if there is an invite and the photo is not set to *Keep full size*.
3. **Wait.** Try again after 2, 5, 10 and then every 30 seconds, as before.

- "Not at home" counts for one minute or until the network changes. Otherwise every photo would wait 5 seconds.
- If home breaks off in the middle of a photo, it counts as "not at home" too, so the mailbox takes over for a minute. Otherwise weak Wi-Fi that answers but never gets a photo through would hold up everything. Use the **same finished JPEG**. The frame keeps equal bytes once, even when one copy came through the mailbox.
- A frame that no longer knows this phone (`bad_token` at home) does not stop the mailbox. Send, and ask the person to join again at home.
- `takesFullSize` is false for the mailbox. Such a photo waits for home and is **never quietly shrunk**.

## Sending one photo to the mailbox

1. Build the content of section 5: the length, the JSON, the finished JPEG. The JSON has the same fields as at home, and leaves out empty ones.
2. Seal it with AES-256-GCM and a **new random IV every time something is sealed**. Sending the very same sealed bytes once more is fine. Use the system's own functions: CryptoKit on iPhone, `javax.crypto` on Android. Never write your own.
3. `POST https://<mailbox>/v1/box/<b>/items` with `Authorization: Bearer <t>`, `Content-Type: application/octet-stream`, `Content-Length` and `User-Agent: SD-Photo-Frame/<version> (iPhone)` or `(Android)`. Cloudflare turns away some programs that send a usual one. Nothing about the phone or the person goes in there.
4. **Only `201` with an `id` means that it worked.** A hotel or train Wi-Fi often answers `200` with a web page of its own. Do not follow redirects.

| Answer | The app |
|---|---|
| `201` with `id` | Done. The finished JPEG can go |
| `401` or `404` | The invite is no good any more. The mailbox answers `401` for a box that is gone, too. Keep the photos, stop trying this way, and say so |
| `413` | Stop this photo |
| `507` `box_full` | Keep the photo, say so, and try again every 10 minutes. The box empties by itself when the frame collects, so nobody should have to press anything |
| `429` `slow_down`, `503` `try_later` or `not_ready` | Wait and try again, like no answer |
| `400` | Our mistake. Stop this photo |
| Anything else, or no answer | Wait and try again |

## What the sender sees

A sender token can only add, so the app **cannot know** when the frame has collected a photo. It must not say *On the frame* for one that went to the mailbox.

| State | Words |
|---|---|
| Sent at home | "On the frame" |
| Sent to the mailbox | "On its way" |
| Under the list, if any photo is on its way | "The frame collects these by itself, usually within a few minutes. If it stays off for 30 days, they are deleted from the mailbox. Your own photos stay on your phone." |
| No way now, with an invite | "Waiting for the internet" |
| No way now, joined at home, no mailbox | "Waiting for the frame. It goes out when you are home." |
| Keep full size, not at home | "Waiting until you are home, because it keeps its full size" and *Send a smaller one now* |
| Invite refused, phone joined with an invite | "This invite does not work any more. Ask the owner of the frame for a new one." and *I have a new invite* |
| Invite refused, phone joined at home | "Sending from away has stopped. Your photos go out the next time you are home." |
| Box full | "The mailbox is full. We try again every 10 minutes. It empties when the frame is on." |

The Frame screen on a phone with only an invite says: "This phone can send photos to the frame. To see its photos and settings, join it at home with the 6 digits." with *Join at home* and *Leave this frame*. Leaving forgets the invite and asks first. If photos are waiting, they have to be sent or taken off the list before.

## Trying it without a mailbox on the internet

The [fake frame](../fake-frame/) brings a fake mailbox, and it also works with the [real one](../../mailbox/README.md#run-the-tests) running on the same computer. It speaks plain HTTP, so **debug builds only** also accept `http://` for exactly `127.0.0.1` and `10.0.2.2`. These examples are marked `"debugOnly": true`. A normal build refuses them.

## Why it works this way

- **Home first**, because it is faster, takes full size and uses none of the owner's free mailbox.
- **The owner's phone learns the invite by itself**, because the person who set everything up should not have to invite themselves.
- **No state "collected"**, because it would need a token that can read the box. Then every sender could see who sends how much.
- **Always ask before connecting**, because a link on a web page could otherwise make a phone send family photos to a stranger.
- **The app never stores the password.** It can erase the box and change its tokens. The frame needs it for a new invite, the phone does not.
