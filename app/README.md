# App

**Goal:** one app for iPhone and Android that sends photos to the frame, with a simple editor that shows how they will look. Built with Flutter. See [decision 5](../docs/decisions/0005-phone-apps.md).

## Screens

1. **Join:** scan the code on the frame, or open an invite link
2. **Pick:** choose one or many photos
3. **Edit:** the preview and tools, optional for each photo
4. **Send:** progress, with a clear result for each photo
5. **Frame:** photos on it, free space and settings, at home only

## The editor

The preview is a drawing of the frame with its mat and the photo in it. The tools sit below:

- Landscape or portrait frame
- Crop to the frame's shape, or freely
- Quarter turns and straighten
- Fill the screen, or show the whole photo
- Brightness, contrast and colour
- Undo and start again

The preview must follow the placing rule in section 3 of the [interfaces](../docs/interfaces.md). What people see there is a promise.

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
