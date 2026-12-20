# Decision 2: how photos reach the frame

**Status:** accepted, 2026-12-20, mailbox included, see [decision 8](0008-waveshare-parts-and-version-1.md). The app part was replaced by [decision 5](0005-phone-apps.md).

## Context

Photos must arrive from a computer, over home Wi-Fi, and from anywhere. The project owner must pay nothing, no matter how many people build a frame. Home routers block incoming connections, so something on the internet has to sit between a phone that is away and the frame.

## Decision

1. **Card:** the frame shows JPEGs found on the card.
2. **Home Wi-Fi:** the phone app talks straight to the frame.
3. **Away:** each owner runs their own small mailbox on their own free Cloudflare account. The app drops encrypted photos there, and it holds them until the frame collects them. The project hosts nothing.

The mailbox is optional and its rules are written down in [interfaces.md](../interfaces.md), so anyone can write another version for a home server.

## Options for sending from away

| Option | Cost to project | Works if frame is off | Privacy | Main problem |
|---|---|---|---|---|
| **Mailbox owned by each owner** | $0 | Yes | Encrypted end to end | Owner does a one-time setup |
| One shared relay we run | Grows with users | Yes | Encrypted end to end | Breaks the zero cost rule |
| Direct phone to frame | $0 at first | No | Good | Some networks block it, so it still needs a relay |
| Telegram bot | $0 | Yes | Telegram can see the photos | Depends on one company, and senders need an account |
| Email inbox | $0 | Yes | Mail provider can see the photos | Attachment limits, and a mail password on the frame |

## Limits to design around

Read from Cloudflare's pages on 2026-12-20. They can change.

- 100,000 requests a day. One check a minute is 1,440.
- 5 GB stored in total with Durable Objects, and 100,000 rows written a day.
- 10 ms of processing per request, so the mailbox only stores and hands back bytes. It never opens or resizes a photo.
- The one-click deploy button only works with a public repo. Cloudflare's page says that a folder inside a repo works if it needs nothing from outside, and ours does not. The [mailbox guide](../../mailbox/README.md) offers the button and the command line. Nobody has tried either yet.

## What this costs us

- Traffic on the home Wi-Fi is plain HTTP, so someone already on that Wi-Fi could read photos and the invite as they pass. We accept this for version 1 and say so in the guide.
- One shared key per frame in version 1. Blocking one sender means sending everyone else a new invite.
- If Cloudflare changes its free plan, owners need another host. Keeping the mailbox tiny and documented is the protection.
