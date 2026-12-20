# iPhone app

**SD Photo Frame** sends photos from an iPhone to the frame, at home and from anywhere. On the phone it is called *Photo Frame*. It needs iOS 17 or later. Look, words and behaviour come from [`../shared/`](../shared/).

It is not in the App Store, because that costs a yearly fee ([decision 5](../../docs/decisions/0005-phone-apps.md)). You build it yourself with a free Apple Account. If you would rather look around first, [try it on a Mac](#try-it-on-a-mac-without-a-phone-or-a-frame).

## Put it on your iPhone

**Nobody has done these steps on a real iPhone yet.** Please tell us how it went.

You need:

- A Mac with [Xcode](https://apps.apple.com/app/xcode/id497799835), which is free. We used version 27.3
- An iPhone with iOS 17 or later, and its cable
- An Apple Account. The free one is enough. You do not have to pay Apple

### 1. Get the code

On the [project's page](https://github.com/elreycra/sd-photo-frame), choose *Code*, then *Download ZIP*, and open the file. Or type this in Terminal:

```bash
git clone https://github.com/elreycra/sd-photo-frame.git
```

Then open `app/ios/PhotoFrame.xcodeproj`. Xcode starts.

### 2. Choose an id of your own

Every app in the world needs a different id, and ours is taken by us. In the list on the left, open *Support*, then *App*. Change this line, and only this one:

```
APP_ID = io.github.elreycra.sdphotoframe
```

Use something nobody else has, such as `io.github.yourname.photoframe`. Only letters, digits, dots and dashes. Keep the same id later, because a different one makes a second app on your phone.

### 3. Tell Xcode who you are

1. In the menu, choose *Xcode*, *Settings*, *Apple Accounts*, and add your Apple Account.
2. Click the blue *PhotoFrame* at the top of the list on the left, then *PhotoFrame* under *Targets*, then *Signing & Capabilities*.
3. At *Team*, choose your name. It says *Personal Team*.
4. Click *PhotoFrameShare* under *Targets* and choose the same team. This is the part for the Share button.

### 4. Get the iPhone ready

1. Connect it with the cable. On the iPhone, choose *Trust*.
2. In Xcode, choose your iPhone at the top of the window.
3. On the iPhone, open *Settings*, *Privacy & Security*, *Developer Mode*, and switch it on. It restarts. The switch only shows up after the iPhone was connected to Xcode.

### 5. Install it

Press the triangle at the top left of Xcode. The first time takes a few minutes. If the iPhone then says that it does not trust the developer, open *Settings*, *General*, *VPN & Device Management*, tap your account and choose *Trust*. Then open the app.

### Every 7 days

**With a free account the app stops opening after 7 days.** That is a rule of Apple. Connect the iPhone and press the triangle again. The app then works for another 7 days, and it should still know your frame and the photos that were waiting.

| With a free account | |
|---|---|
| The app works for | 7 days, then install it again |
| iPhones | 3 at most |
| Apps of your own on one iPhone | 3 at most |
| Ids in 7 days | 10 at most. This app uses 2 |

Source: Apple's [account overview](https://developer.apple.com/support/compare-memberships/), read on 2026-12-20.

The app and its Share button pass photos on in a folder that both can reach, which Apple calls an *App Group*. **A free account may use one.** See the row *App groups* and the column *Apple Developer* in Apple's [list of capabilities](https://developer.apple.com/help/account/reference/supported-capabilities-ios/), read on 2026-12-20.

## Try it on a Mac, without a phone or a frame

You need Xcode, and Python 3.9 or later. No account, and nothing to change.

1. Start the [fake frame and the fake mailbox](../fake-frame/), from this folder:

   ```bash
   python3 ../fake-frame/fake_frame.py --mailbox
   ```

2. Open `PhotoFrame.xcodeproj`, choose an iPhone simulator at the top and press the triangle.
3. Press *Look for my frame*. The app finds the fake one by itself. Type the 6 digits from step 1. If it finds nothing, wait 8 seconds, choose *Type an address* and type `127.0.0.1:8080`.
4. Pick photos and send them. <http://127.0.0.1:8080/fake> shows them as the frame would.
5. To send from away, open *Photos on the frame*, *Sending from away*, *Connect my mailbox*, and type the address and password from step 1. Then press *Frame off* on the fake frame's page. The next photo goes through the mailbox.

## What it does in the background

When you leave the app while it is sending, it goes on for as long as iOS allows, which is about half a minute. Later iOS may give it a little more time, or it may not. Whatever is left waits safely on the phone and goes out when you open the app.

## Test it

```bash
./test.sh
```

`./test.sh kit` runs only the part without screens, in about 10 seconds. The screen tests take about TIME minutes. They make two simulators for themselves and delete them afterwards. `KEEP_PHONES=1` uses two that stay, which makes the next run quicker, and `KEEP_RESULTS=<folder>` keeps the screenshots. Only one run at a time uses simulators on a Mac, also together with the tests of the Android app. The second one waits.

Every screen test fails when one of the fakes writes `PROBLEM`, which means that the app made a mistake a real frame would not notice.

## Parts

| Folder | What |
|---|---|
| `FrameKit/` | Everything without a screen: the crop maths, the picture maker, the waiting list, the calls to the frame and the mailbox, invites and the encryption. Also runs on a Mac, so its tests are quick |
| `PhotoFrame/` | The screens |
| `PhotoFrameShare/` | The Share button. It only copies photos |
| `PhotoFrameUITests/` | Goes through the app like a person, against the fake frame and the fake mailbox |
| `Support/` | `App.xcconfig` with the app's id, and what iOS wants to know: why the app needs the home network and the camera, which links it opens, plain HTTP for local addresses only |

New files in these folders belong to the app by themselves, because the project uses folder-synchronised groups.

## Code from others

None. The app uses only what comes with iOS and Swift, also for the encryption (CryptoKit) and for drawing and reading codes. Our own code has the [MIT licence](../../LICENSE).

## Change the look of the frame

Change [`FrameLook.swift`](FrameKit/Sources/FrameKit/FrameLook.swift) and nothing else. It is a copy of [`frame-look.json`](../shared/frame-look.json), and a test compares the two. Any number of layers works, also none.

The icon is [`icon.svg`](../shared/icon.svg) as a picture without transparency. To make it again, run `qlmanage -t -s 1024 -o <folder> ../shared/icon.svg` and save the result without transparency as `PhotoFrame/Assets.xcassets/AppIcon.appiconset/icon.png`.

## Good to know

- `PictureMaker.draw` makes both the preview and the finished picture. Do not add a second way to draw.
- ImageIO does not turn some PNG files, even when asked. So photos are read as they are stored, and `draw` applies the rotation tag.
- Asking `NWBrowser` for the text records of a service finds nothing that is only announced on this computer. `FrameFinder` reads them in a second step.
- A simulator has no camera. The launch argument `-scanned <text> <text>…` plays what a camera would read, and only works in debug builds. The others are in `PhotoFrame/Trial.swift`.
- The photo picker belongs to a view of its own in `HomeView.swift`. Do not move it to a screen that shows how the frame is: on iOS 17.5 it then forgets the chosen photos.
- The waiting list is in *Application Support/Waiting*: a list, a copy of each photo, and the finished JPEG until the frame or the mailbox has confirmed it.
- A photo that closes the app twice while it is being drawn is given up, so the app cannot get stuck on it.
- `SendQueue.look` picks the way for each photo, home first. `HomeRoute` and `MailboxRoute` are the two ways.
- The invite is a key. `InviteKeeper` keeps it in the Keychain, and `Invite` does not print its secrets. Keep it out of logs and files.
- Plain HTTP to a mailbox works in debug builds only, and only for `127.0.0.1` and `10.0.2.2`.

## Small things we decided, and why

- **Sending from away has a page of its own**, with one line on the Frame screen. Its four large buttons would push the photos off the screen.
- **Pasting uses the system's *Paste* button.** The phone then does not ask for permission first. The whole message can be pasted, because many people copy more than the link.
- **Joining another frame waits** until every photo for the old one is sent or off the list, at home as well as with an invite. So no photo can reach the wrong frame.
- **If home breaks off in the middle of a photo, the mailbox takes over for a minute.** Otherwise a weak Wi-Fi that answers but never finishes would stop everything.
- **A full mailbox is also tried again when the app is opened**, not only every 10 minutes.
- **Videos can be shared together with photos.** They are left out and counted. Otherwise *Photo Frame* would not show up when a video is among the photos.

## Not done

- **Saving a photo from the frame to the phone** (IN9 in the [spec](../../docs/spec.md)).
- **A name or a caption with a photo.** The frame could store both, but the app has no place to type them. So the frame does not know who sent a photo.

## Not tested

Nothing has run on a real iPhone, against a real frame or against a mailbox on the internet. The Share button was only tried on a new iOS, because on iOS 17.5 a test cannot use Apple's Photos app. Still to try there: installing with a free account, **scanning with the camera**, the phone's questions about the camera and the local network, plain HTTP to a numeric address, a 48 megapixel photo on a phone with little memory, a photo that has to come from iCloud, real Wi-Fi and mobile data, and the time iOS gives later in the background.
