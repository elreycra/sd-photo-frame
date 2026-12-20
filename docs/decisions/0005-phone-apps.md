# Decision 5: phone apps

**Status:** accepted for real iPhone and Android apps with an editor, 2026-12-20. Flutter and the way of publishing are proposed.

## Context

The project owner chose real apps over a web app. The apps also need a simple editor that shows how a photo will look on the frame.

## Decision

- One app for iPhone and Android, from one set of code, written in Flutter.
- The app does everything at home and away, and picks the way by itself. At home it talks to the frame. Away it uses the mailbox.
- The editor applies the changes on the phone and sends a finished picture. The frame does not need to know what was edited.

## Options

| | Flutter | React Native | Two separate apps |
|---|---|---|---|
| Work | One app | One app | Twice the work |
| Editor and preview | Draws everything itself, so both phones show the same | Depends on add-ons | Best possible |
| Needs a paid build service | No | No, though its common tools push one | No |

## Publishing and its cost

| Way | Cost | Good for |
|---|---|---|
| Your own iPhone, through Xcode | $0, but the app has to be installed again every 7 days | Building and testing |
| Your own Android phone | $0 | Building and testing |
| Android file on GitHub | $0 at most 20 devices, or a one-time $25 account. Google is rolling out checks on apps installed outside its store | Early testers |
| Google Play | One-time $25 | Everyone on Android |
| Apple App Store and TestFlight | $99 a year | Everyone on iPhone. There is no free way to reach other people's iPhones |

So the apps can be built and tested for nothing. The fee only matters when other people should be able to install the iPhone app.

## What this costs us

- iPhone senders depend on the yearly Apple fee being paid. If it lapses, the app leaves the store.
- Phones ask for permission before an app may talk to devices on home Wi-Fi. The app has to explain why.
- Store review can refuse or delay an update.

## Sources

[Apple Developer Program](https://developer.apple.com/programs/), [Apple on free device testing](https://developer.apple.com/support/compare-memberships/), [Google on Android developer verification](https://support.google.com/android-developer-console/answer/16561738). The Google Play price matches what Google states for its full distribution account. Check it again before paying.
