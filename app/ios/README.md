# iPhone app

SwiftUI, iOS 17 or later. Look, words and behaviour come from [`../shared/`](../shared/). "Photo Frame" and `com.example.photoframe` are placeholders until the project has a name.

## Run it

Open `PhotoFrame.xcodeproj` in Xcode and run it on a simulator. Nothing else has to be installed. Then start the [fake frame](../fake-frame/):

```bash
python3 ../fake-frame/fake_frame.py
```

The app finds it by itself and asks for the 6 digits. If it does not, wait 8 seconds, choose *Type an address* and type `127.0.0.1:8080`.

## Test it

```bash
./test.sh
```

`./test.sh kit` runs only the part without screens, in about 10 seconds. The screen tests take about 14 minutes. They make two simulators for themselves and delete them afterwards. `KEEP_PHONES=1` uses two that stay, which makes the next run quicker, and `KEEP_RESULTS=<folder>` keeps the screenshots. A second run on the same Mac waits for the first one.

## Parts

| Folder | What |
|---|---|
| `FrameKit/` | Everything without a screen: the crop maths, the picture maker, the waiting list and the calls to the frame. Also runs on a Mac, so its tests are quick |
| `PhotoFrame/` | The screens |
| `PhotoFrameUITests/` | Goes through the app like a person, against the fake frame |
| `Support/Info.plist` | Local network question, the mDNS service, plain HTTP for local addresses only |

New files in `PhotoFrame/` belong to the app by themselves, because the project uses folder-synchronised groups.

## Change the look of the frame

Change [`FrameLook.swift`](FrameKit/Sources/FrameKit/FrameLook.swift) and nothing else. It is a copy of [`frame-look.json`](../shared/frame-look.json), and a test compares the two. Any number of layers works, also none.

## Good to know

- `PictureMaker.draw` makes both the preview and the finished picture. Do not add a second way to draw.
- ImageIO does not turn some PNG files, even when asked. So photos are read as they are stored, and `draw` applies the rotation tag.
- Asking `NWBrowser` for the text records of a service finds nothing that is only announced on this computer. `FrameFinder` reads them in a second step.
- A simulator has no camera. The launch argument `-scanned <text> <text>…` plays what a camera would read, and only works in debug builds. The others are in `PhotoFrame/Trial.swift`.
- The photo picker belongs to a view of its own in `HomeView.swift`. Do not move it to a screen that shows how the frame is: on iOS 17.5 it then forgets the chosen photos.
- The waiting list is in *Application Support/Waiting*: a list, a copy of each photo, and the finished JPEG until the frame has confirmed it.
- A photo that closes the app twice while it is being drawn is given up, so the app cannot get stuck on it.
- `SendRoute` is the place for another way to send. The mailbox is not agreed, so it is not built.

## Not tested

Nothing has run on a real iPhone or against a real frame. Still to try there: **scanning with the camera** and the phone's question about it, the phone's question about the local network, plain HTTP to a numeric address, a 48 megapixel photo on a phone with little memory, a photo that has to come from iCloud, and real Wi-Fi.
