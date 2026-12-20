# Decision 2: how photos reach the frame

**Status:** proposed, 2026-12-20. Needs the project owner's yes.

## Context

Photos must arrive from a computer, over home Wi-Fi, and from anywhere. The project owner must pay nothing, no matter how many people build a frame. Home routers block incoming connections, so something on the internet has to sit between a phone that is away and the frame.

## Decision

1. **Card:** the frame shows JPEGs found on the card.
2. **Home Wi-Fi:** the frame serves the web app itself at a local address.
3. **Away:** each owner runs their own small mailbox on their own free Cloudflare account. It serves the same web app and holds encrypted photos until the frame collects them. The project hosts nothing.

The mailbox is optional and its rules are written down in [interfaces.md](../interfaces.md), so anyone can write another version for a home server.

## Options for sending from away

| Option | Cost to project | Works if frame is off | Privacy | Main problem |
|---|---|---|---|---|
| **Mailbox owned by each owner** | $0 | Yes | Encrypted end to end | Owner does a one-time setup |
| One shared relay we run | Grows with users | Yes | Encrypted end to end | Breaks the zero cost rule |
| Direct phone to frame | $0 at first | No | Good | Some networks block it, so it still needs a relay |
| Telegram bot | $0 | Yes | Telegram can see the photos | Depends on one company, and senders need an account |
| Email inbox | $0 | Yes | Mail provider can see the photos | Attachment limits, and a mail password on the frame |

## Why not a store app

Apple's developer program is $99 a year. A web app costs nothing, works on iPhone and Android, and can be added to the home screen.

## Limits to design around

Read from Cloudflare's pages on 2026-12-20. They can change.

- 100,000 requests a day. One check a minute is 1,440.
- 5 GB stored in total with Durable Objects, and 100,000 rows written a day.
- 10 ms of processing per request, so the mailbox only stores and hands back bytes. It never opens or resizes a photo.
- The one-click deploy button only works with a public repo, and repos with several projects are not fully supported. Until then, setup is by command line.

## What this costs us

- The web page on the internet is secure (HTTPS) and browsers generally block it from talking to the plain HTTP page on the frame. So there are two addresses: one at home, one for away. Same app, same look.
- Traffic on the home Wi-Fi is plain HTTP, so someone already on that Wi-Fi could read photos and the invite as they pass. We accept this for version 1 and say so in the guide.
- One shared key per frame in version 1. Blocking one sender means sending everyone else a new invite.
- If Cloudflare changes its free plan, owners need another host. Keeping the mailbox tiny and documented is the protection.
