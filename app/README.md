# App

**Goal:** one small web app for phones and computers, used in two places: served by the frame at home, and by the mailbox when away.

## What it does

- Pick photos, resize and convert them on the device, send them, show progress
- Open an invite link and send straight away, with no account
- At home only: browse and delete photos, change settings, set up the mailbox, show the invite code
- Download photos from the frame (should)

## Things to get right

- The finished app is stored on the frame, so keep it small: 300 KB or less in total, compressed. No big framework
- The frame's address is plain HTTP, and browsers switch off their built-in encryption there. That is fine, because encryption is only used for the mailbox, which is HTTPS
- Remove location data from photos before sending
- If the connection drops, carry on with the photos that are left
- Large text and clear words. Grandparents will use this

## Done when

- It works on current iPhone Safari, Android Chrome and one desktop browser
- It passes the shared encryption test vectors
- It can be tried against a fake frame that runs on a computer, so nobody needs hardware to work on it
