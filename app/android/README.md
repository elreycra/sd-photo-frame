# Android app

**SD Photo Frame** for Android 9 or later. Choose photos on your phone, edit them, and send them to the frame, at home or from away. Look, words and behaviour come from [`../shared/`](../shared/), so the iPhone app does the same.

It is not in a store. You build one file on your computer and install it on as many phones as you like. It costs nothing and needs no account.

## Get it onto your phone

You need a Mac, Windows or Linux computer, about 10 GB of free space, and a cable for the phone.

1. **Install [Android Studio](https://developer.android.com/studio).** It is free and brings everything the next steps need. Open it once and let its first-start assistant finish. Accept the licences it shows.
2. **Get this project.** On its GitHub page press *Code*, then *Download ZIP*, and unpack it. With git: `git clone https://github.com/elreycra/sd-photo-frame.git`
3. **Open the folder `app/android`** in Android Studio: *File*, *Open*. Wait until the line at the bottom has stopped moving. If it offers to install *Android SDK Platform 36*, say yes.
4. **Build the file.** Open *View*, *Tool Windows*, *Terminal* and type this. The first time takes a few minutes.

   ```bash
   ./gradlew assembleRelease
   ```

   On Windows it is `gradlew.bat assembleRelease`. If it says that Java was not found, tell it where Android Studio keeps its own, then try again. On a Mac:

   ```bash
   export JAVA_HOME="/Applications/Android Studio.app/Contents/jbr/Contents/Home"
   ```

   On Linux it is the folder `jbr` inside Android Studio. On Windows type `set JAVA_HOME=C:\Program Files\Android\Android Studio\jbr`.

5. **The file is `app/build/outputs/apk/release/app-release.apk`**, about 5 MB. Copy it to the phone with the cable, or send it to yourself. Open it on the phone. Android asks whether this app may install others: allow it, go back, and press *Install*. Google may warn that it does not know the app. That is true, because you built it yourself.

**For the family:** give them the same file. They do not need a computer.

**A new version later:** build again on the **same computer** and install over the old one. Android only accepts an update with the same signature. **The key for it is your own, and you do not have to do anything for it:** Android's tools make one by themselves the first time you build, in `.android/debug.keystore` in your home folder. It is not part of this project. Keep a copy of it, and never put it into a public place. With another computer you have to remove the app first. Then it forgets the frame and the photos that were still waiting. The photos on your phone and on the frame stay.

## Use it

1. At home, with the frame switched on: *Look for my frame*. Type the 6 digits on the frame, or scan its code.
2. *Choose photos*, tap one to change it, then *Send*. Or use the *Share* button in your gallery and choose *Photo Frame*.
3. To send from anywhere, you need a [mailbox of your own](../../mailbox/README.md), once. Then open *Photos on the frame*, *Sending from away*, *Connect my mailbox*. *Share the invite* lets family join without being at your home.

## Try it without a frame

Choose an emulator in Android Studio and press *Run*. That is the debug version, the only one that accepts the [fake mailbox](../fake-frame/). Then start the fake frame with it in this folder:

```bash
python3 ../fake-frame/fake_frame.py --mailbox
```

In the app choose *Look for my frame*, wait until it says that it cannot see the frame, choose *Type an address* and type `10.0.2.2:8080`. An emulator cannot find the frame by itself. The address of the mailbox there is `http://10.0.2.2:8090`, and the password is printed in the terminal. *Frame off* on <http://127.0.0.1:8080/fake> puts the app away from home.

## Test it

```bash
./test.sh
```

It finds Java and the Android SDK by itself, and starts the fakes and an emulator of its own called `photoframe_test`. It installs nothing. If there is no emulator image on the computer, it says so and stops. `./test.sh --computer` runs only the part without an emulator, `./test.sh --release` tries only the file that people install, and `./test.sh AwayTest` runs only those tests in the emulator. It needs a Mac or Linux.

While the emulator runs, the script holds the lock `photoframe-screens.lock`, the same one as the tests of the iPhone app. A simulator and an emulator together are too much for one Mac.

**Scanning in an emulator.** The emulator has an artificial room with a picture on a wall. Start it with `-camera-back virtualscene -virtualscene-poster wall=code.png`, where `code.png` is a code with the text `http://10.0.2.2:8080/#c=<the 6 digits>`. Open *Scan the code on the frame*, then play the macro `Walk_to_image_room` in the emulator's settings. The first start of the camera takes a few seconds there.

## Parts

| Folder | What |
|---|---|
| `framekit/` | Everything without a screen, in plain Kotlin: the crop maths, undo, the waiting list, both ways to send, sealing a photo, reading codes and invites. Its tests run on the computer, against the shared examples and the fakes |
| `app/` `photo/` | Reads photos and makes the finished picture |
| `app/` `home/` | Finds the frame, keeps the token and the invite, speaks over the Wi-Fi |
| `app/` `background/` | Sending goes on when the app is left |
| `app/` `editor/`, `screens/`, `ui/` | The screens |
| `app/src/androidTest/` | Goes through the app like a person, and compares the finished pictures with the preview |
| `release_test.py` | Works the finished file from outside, like a finger on the screen. Part of `test.sh` |
| `make_icon.py` | Turns [`icon.svg`](../shared/icon.svg) into Android's icon. `test.sh` checks that they still match |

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
- `SendRoute` is one way to the frame. There are two, home and the mailbox, and the waiting list asks them in this order for every photo.
- A photo for the mailbox is sealed in `Seal.kt` with Java's own AES-256-GCM, checked byte for byte against [`envelope.json`](../../docs/test-vectors/envelope.json). Every try gets a new IV.
- The invite is a key. It is encrypted with a key from the Android Keystore, like the token. It is in no log, no backup and no saved state. Android hands an opened link over once, and the app then drops it.
- Plain HTTP to the fake mailbox is allowed in `src/debug/` only.

## Choices made here

The rules are in [sending-from-away.md](../shared/sending-from-away.md). Where they left something open, this is what the app does and why:

- **The file to install is a release build with the debug key.** A debug build is slower with Compose and would accept plain HTTP to the fake mailbox. A key of our own would have to be kept secret somewhere, and this project keeps no keys.
- **The app id is `io.github.elreycra.sdphotoframe`**, from the address of the project. Changing it would make a second app on every phone. The Kotlin packages are still called `com.example.photoframe`, which nobody sees.
- **Sending from away has a screen of its own**, opened from the Frame screen. It has too much text and too many buttons to sit above the photos.
- **With a wrong mailbox password there is also *Turn off***, not only the form. Otherwise an owner whose mailbox is gone could never get rid of the message.
- **A pasted text may be the whole message** around the link. People copy messages, not links.
- **Nobody can change frames while photos are waiting**, also not by joining another one at home or by disconnecting. Failed photos count too, because *Try again* would send them to the wrong frame.
- **A phone at home asks for the invite once a minute**, and at once when it comes home or when its invite stopped working.
- **A photo that waits for home because of *Keep full size* does not hold up the others.**
- **No library for background work.** A foreground service shows the note while photos move. When there is no way to the frame for a minute it stops, and Android starts another try when there is a network, after 10 minutes at the earliest. After the phone was restarted, the list goes on when the app is opened.
- **Shared photos are only taken from other apps' own storage** (`content:` addresses). A `file:` address could point into this app.

## Before targeting Android 17

The app targets Android 16 (API 36) and needs no question to the user for the home network. Checked on Google's pages on 2026-12-20:

- On an Android 17 phone an app that targets 36 or lower keeps its access, and should **not** ask for the new permission yet.
- Once it targets 37, the home network is blocked until the user allows `ACCESS_LOCAL_NETWORK`, a question at run time from the *Nearby devices* group. Connections then usually end in a timeout, and `NsdManager` is affected too.
- For finding a device with mDNS there is another way without the permission: `DiscoveryRequest.FLAG_SHOW_PICKER`, where Android shows the list and the user picks the frame. The pages do not say whether the frame can be found again later without asking, for example when its address changes.
- The pages do not say when the Play Store will require 37.

Sources: [local network permission](https://developer.android.com/privacy-and-security/local-network-permission), [changes in Android 17](https://developer.android.com/about/versions/17/behavior-changes-17).

## Code from others

Nothing is copied into this folder except the Gradle wrapper. Gradle fetches these. The licences were read from each library's own description on 2026-12-20.

| In the app | Version | Licence |
|---|---|---|
| AndroidX: Activity, Lifecycle, Jetpack Compose, Material 3 and what they bring | 1.13.0, 2.10.0, 1.11.4, 1.4.0 | Apache-2.0 |
| AndroidX CameraX, with a part of Media3 | 1.7.0, 1.9.0 | Apache-2.0. `camera-core` also names BSD-3-Clause |
| Kotlin, kotlinx coroutines, serialization and atomicfu | 2.3.21, 1.10.2, 1.10.0, 0.28.0 | Apache-2.0 |
| OkHttp and Okio, by Square | 5.3.2, 3.16.4 | Apache-2.0 |
| ZXing core | 3.5.4 | Apache-2.0 |
| Guava, through CameraX | 33.3.1 | Apache-2.0 |
| Checker Framework annotations, through Guava | 3.43.0 | MIT |
| Dagger, `javax.inject`, `jakarta.inject` and small sets of annotations (JSpecify, JetBrains, JSR 305, Error Prone, J2ObjC, AutoValue), through the ones above | | Apache-2.0 |

| Only to build or test, not in the app | Licence |
|---|---|
| Gradle 8.14.6 with its wrapper, Android Gradle plugin 8.13.2 | Apache-2.0 |
| AndroidX Test, Espresso 3.7.0 | Apache-2.0 |
| JUnit 4.13.2 | EPL-1.0 |
| Hamcrest 1.3, through JUnit | BSD-3-Clause |

## Tested with the file that people install

Most tests run the debug version. The file to install is made smaller by Android's tools, which can break things that work there. So `release_test.py` goes through these with `app-release.apk` itself, in the emulator and against the fake frame:

- a fresh start, joining with a typed address and the 6 digits, and the words for wrong digits
- sending one photo that came from the Share button, until it is on the fake frame's card
- the Frame screen: the photos, how full the card is, reading the settings and changing one
- an invite opened as a link: asking first, keeping the old frame, and taking the new one
- closing the app fully and starting it again, joined at home and with an invite
- refusing the plain `http://` address of the fake mailbox
- no crash, no key in Android's log, and no mistake that the fake frame noticed

**Sending through a mailbox was tried with the debug version only**, because a release build refuses a mailbox without https.

## Not tested

Tested on a computer and in one emulator with Android 17 (API 37) only, with the fake frame and the fake mailbox. **Nothing has run on a real Android phone, against a real frame or against a real mailbox on the internet.** The camera was tried only in the emulator's artificial room. Still to try there:

- installing the file on a phone and updating it later, on Android 9 as well
- finding the frame by itself on real Wi-Fi, and scanning the code from a real screen
- leaving home with photos on the list, and coming back
- how long a phone lets the app send after it was left. Some makers stop apps early
- a 48 megapixel photo on a phone with little memory, and photos that are only in Google Photos online
- whether the phone offers to save the password of your mailbox. The emulator did not, after *Show* and after *Connect*, but no Google account is signed in there. Saving it does no harm: it stays in your own password app
- the screen reader TalkBack
- building on Windows and on Linux
