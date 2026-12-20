# Decision 5: phone apps

**Status:** accepted, 2026-12-20. For version 1 the apps are not in any store, so nobody pays a fee. The source code is here, and Android also gets a file to install.

## Context

The project owner chose real apps over a web app. The apps also need a simple editor that shows how a photo will look on the frame.

## Decision

- Two separate apps: iPhone in Swift, Android in Kotlin. The planning session had proposed one shared app in Flutter, and the project owner chose two.
- One set of shared rules, with worked examples that both apps are tested against. This is what keeps the two editors the same.
- Each app does everything at home and away, and picks the way by itself. At home it talks to the frame. Away it uses the mailbox.
- The editor applies the changes on the phone and sends a finished picture. The frame does not need to know what was edited.

## Options

| | Two separate apps | Flutter | React Native |
|---|---|---|---|
| Work | Every feature is built twice | Once | Once |
| Feel on each phone | Best | Good | Good |
| Editor and preview | Must be kept equal by tests | The same by itself | Depends on add-ons |
| Extra tools to install | None beyond Xcode and Android Studio | Flutter | Several |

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

- Twice the app work, and a risk that the two apps drift apart. A change to a shared rule goes through the app logic session.
- iPhone senders depend on the yearly Apple fee being paid. If it lapses, the app leaves the store.
- Phones ask for permission before an app may talk to devices on home Wi-Fi. The app has to explain why.
- Store review can refuse or delay an update.

## Sources

[Apple Developer Program](https://developer.apple.com/programs/), [Apple on free device testing](https://developer.apple.com/support/compare-memberships/), [Google on Android developer verification](https://support.google.com/android-developer-console/answer/16561738). The Google Play price matches what Google states for its full distribution account. Check it again before paying.
