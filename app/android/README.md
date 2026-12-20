# Android app

Kotlin and Jetpack Compose, Android 9 or later. Look, words and behaviour come from [`../shared/`](../shared/). "Photo frame" and `com.example.photoframe` are placeholders until the project has a name.

## Run it

Open this folder in Android Studio and run it on an emulator. Then start the [fake frame](../fake-frame/):

```bash
python3 ../fake-frame/fake_frame.py
```

In the app choose *Look for my frame*, wait until it says that it cannot see the frame, choose *Type an address* and type `10.0.2.2:8080`. An emulator cannot find the frame by itself.

## Test it

```bash
./test.sh
```

It takes about a minute, finds Java and the Android SDK by itself, and starts the fake frame and an emulator of its own called `photoframe_test`. It installs nothing. If there is no emulator image on the computer, it says so and stops. `./test.sh --computer` runs only the part without an emulator.

**Scanning in an emulator.** The emulator has an artificial room with a picture on a wall. Start it with `-camera-back virtualscene -virtualscene-poster wall=code.png`, where `code.png` is a code with the text `http://10.0.2.2:8080/#c=<the 6 digits>`. Open *Scan the code on the frame*, then play the macro `Walk_to_image_room` in the emulator's settings. The first start of the camera takes a few seconds there.

## Parts

| Folder | What |
|---|---|
| `framekit/` | Everything without a screen, in plain Kotlin: the crop maths, undo, the waiting list, the calls to the frame and reading its code. Its tests run on the computer, against [`vectors.json`](../shared/vectors.json) and the fake frame |
| `app/` `photo/` | Reads photos and makes the finished picture |
| `app/` `home/` | Finds the frame, keeps the token, speaks over the Wi-Fi only |
| `app/` `editor/`, `screens/`, `ui/` | The screens |
| `app/src/androidTest/` | Goes through the app like a person, and compares the finished pictures with the preview |

## Good to know

- `PictureMaker.paint` draws both the preview and the finished picture. Do not add a second way to draw.
- The drawing of the frame is in `FrameLook.kt` and nowhere else. A test compares it with [`frame-look.json`](../shared/frame-look.json).
- Landscape or portrait is the field `hangs`, but no text says "hangs". It is sent alone, and the app says that it worked only after the frame's answer.
- The waiting list is in the app's own storage under `waiting`: a list, a copy of each photo, and the finished JPEG until the frame has confirmed it. Backups are switched off, so neither photos nor the token go to Google.
- A photo that closes the app twice while it is being drawn is given up, so the app cannot get stuck on it.
- Plain HTTP is allowed for one name, `photoframe.local`. `HomeDns` turns that name into the address that was found or typed, and refuses addresses outside the home.
- Android's decoder does not turn PNG files that have a rotation tag. JPEG and HEIC are fine.
- The code on the frame is read on the phone, with CameraX and ZXing and without Google Play services. Only local addresses are accepted, checked against [`links.json`](../shared/links.json).
- Not every phone can look up a name like `photoframe.local`. `whereIs` first asks what the search found. Only Android 16 and later tell the own name of a found frame, so on older phones the one frame that was found is taken.
- `SendRoute` is the place for another way to send. The mailbox is not agreed, so it is not built.
- The libraries named in `gradle/libs.versions.toml` have the Apache 2.0 licence, except JUnit, which is only used for tests.

## Before targeting Android 17

The app targets Android 16 (API 36) and needs no question to the user for the home network. Checked on Google's pages on 2026-12-20:

- On an Android 17 phone an app that targets 36 or lower keeps its access, and should **not** ask for the new permission yet.
- Once it targets 37, the home network is blocked until the user allows `ACCESS_LOCAL_NETWORK`, a question at run time from the *Nearby devices* group. Connections then usually end in a timeout, and `NsdManager` is affected too.
- For finding a device with mDNS there is another way without the permission: `DiscoveryRequest.FLAG_SHOW_PICKER`, where Android shows the list and the user picks the frame. The pages do not say whether the frame can be found again later without asking, for example when its address changes.
- The pages do not say when the Play Store will require 37.

Sources: [local network permission](https://developer.android.com/privacy-and-security/local-network-permission), [changes in Android 17](https://developer.android.com/about/versions/17/behavior-changes-17).

## Not tested

Tested on a computer and in one emulator with Android 17 (API 37) only. **Nothing has run on a real Android phone or against a real frame.** The camera was tried only in the emulator's artificial room. Still to try there: finding the frame by itself on real Wi-Fi, scanning the code from a real screen, an older phone with Android 9, a 48 megapixel photo on a phone with little memory, photos that are only in Google Photos online, and the screen reader TalkBack.
