# App

**Goal:** an iPhone app and an Android app that send photos to the frame, with a simple editor that shows how they will look. The owner chose two separate apps on 2026-12-20, so one is written in Swift and one in Kotlin.

## Folders

| Folder | What | Session |
|---|---|---|
| [`shared/`](shared/) | Rules both apps follow: [editor](shared/editor-rules.md), [look, words and behaviour](shared/app-design.md), test data. The exact fields for talking to the frame are in [docs/home-api.md](../docs/home-api.md) | App logic |
| `fake-frame/` | A stand-in for the frame that runs on a computer | App logic |
| `ios/` | The iPhone app, Swift and SwiftUI | iPhone app |
| `android/` | The Android app, Kotlin and Compose | Android app |

Each session stays in its own folders. If an app needs a shared rule changed, it asks the app logic session, so the other app hears about it too.

## Things to get right

- Edits are made on a copy. The original on the phone is never touched
- Remove location data before sending
- A 48 megapixel photo must not crash an older phone
- Explain why the app asks for local network access, before the phone asks
- "Keep full size" only appears on home Wi-Fi
- The frame's address is plain HTTP, so both phones need that allowed for local addresses only
- Large text and clear words. Grandparents will use this

## Order of work

1. The editor and its preview, with tests that compare the result to the preview
2. A fake frame that runs on a computer and follows the interfaces
3. Join, pick, send and frame screens against the fake frame
4. Sending through the mailbox, once the mailbox is agreed and built

## Done when

- Every "must" in the app and editor parts of the spec works in an iPhone simulator and an Android emulator
- The sent picture matches the preview to within 2 pixels
- It passes the shared encryption test vectors
- It has been tried on at least one real iPhone and one real Android phone
