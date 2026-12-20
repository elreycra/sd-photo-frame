# Mailbox

A small mailbox on the internet for your photo frame. When you are away from home, the app puts a photo in it. The frame looks in once a minute, takes the photo out and saves it on its card.

**You do not need it.** The frame works without it, from the card and over your home Wi-Fi. Set up a mailbox only if you or your family want to send photos from somewhere else.

It runs on your own free Cloudflare account. Nobody else runs it for you, and nobody else can switch it off.

**Status on 2026-12-20:** tested on a computer only. It has never been put on Cloudflare, and no real frame or phone has used it yet. If you are the first, please tell us how it went.

## What you need

- A computer with Windows, macOS or Linux
- An email address for a free [Cloudflare account](https://dash.cloudflare.com/sign-up)
- For the first way below, also a free GitHub or GitLab account

## Choose a password first

You type this password twice: once when you set up the mailbox, and once into the app. It proves that the mailbox is yours.

- 16 to 200 characters.
- Use only letters from a to z, capitals, digits, and the signs on a US keyboard. Spaces are fine, but not at the start or the end.
- No letters like é, ñ or ü, and no emoji. The password travels in a part of the message that cannot carry them safely.
- Five random words are a good choice. They are long, and easy to type on a phone.
- Use a new password, not one you use elsewhere, and write it down. You need it again when you reset the invite or add another frame.

A mailbox with no password, or with one that breaks these rules, refuses to work and tells you why.

## Set it up

Choose one of the two ways. Both end with the same mailbox.

### Way 1: with a button

[![Deploy to Cloudflare](https://deploy.workers.cloudflare.com/button)](https://deploy.workers.cloudflare.com/?url=https://github.com/elreycra/sd-photo-frame/tree/main/mailbox)

1. Click the button and sign in to Cloudflare, or make a free account there.
2. Connect your GitHub or GitLab account when it asks. Cloudflare puts a copy of this folder there.
3. Keep the names it suggests. At `MAILBOX_PASSWORD`, replace what is there with your own password.
4. Start the setup and wait until it is done. Then look for the address. It ends in `.workers.dev`.
5. Go on with [Check it](#check-it).

Cloudflare [says](https://developers.cloudflare.com/workers/platform/deploy-buttons/#limitations) that the button works for a folder inside a larger project if the folder needs nothing from outside, and this one does not. Nobody has tried this button yet, and it needs this project to be public. If it does not work, use way 2.

### Way 2: with a few commands

1. Install [Node.js](https://nodejs.org). Take the version marked LTS.
2. Download this project: on its [GitHub page](https://github.com/elreycra/sd-photo-frame) choose **Code**, then **Download ZIP**, and unpack it.
3. Open **Terminal** on macOS or Linux, or **Command Prompt** on Windows.
4. Type `cd` and a space, drag the `mailbox` folder into the window, and press Enter.
5. Type these commands one after the other, and press Enter after each:

   ```
   npm install
   npx wrangler login
   npx wrangler deploy
   npx wrangler secret put MAILBOX_PASSWORD
   ```

   - `npm install` gets wrangler, Cloudflare's own tool.
   - `login` opens your browser. Sign in, or make a free account, and allow access.
   - `deploy` puts the mailbox online. The first time it may ask you to choose a name for your `workers.dev` address. At the end it shows the whole address.
   - `secret put` asks for your password. Nothing shows up while you type. That is normal.

### Check it

Open your address in a browser. It looks like `https://photo-mailbox.your-name.workers.dev`, and the page should say **This mailbox is ready.** If it does not, the page tells you what is missing. A new address can show an error at first. Wait a minute and try again.

## What to type into the app

Do this at home, on your own Wi-Fi. In the app, open the **Frame** screen, then under **Sending from away** choose **Connect my mailbox**, and type:

| Field | What to type |
|---|---|
| Address | Your address with `https://` in front and nothing after `.workers.dev` |
| Password | The password you chose |

The frame does the rest and gives you an invite, as a link and as a code to scan. Send it to the people who may send photos to your frame.

## What it costs

$0 on Cloudflare's free plan. When you reach a limit, Cloudflare stops answering until the next day, or until there is room again. It does not send a bill, as long as you do not choose a paid plan yourself.

| Limit of the free plan | What a frame uses |
|---|---|
| [100,000 requests a day](https://developers.cloudflare.com/workers/platform/limits/#daily-requests) | 1,440 a day for looking in once a minute, and 3 for each photo |
| [5 GB stored](https://developers.cloudflare.com/durable-objects/platform/pricing/#sqlite-storage-backend) | Only photos that are still waiting. At most 1 GB for each frame |
| [100,000 rows written a day](https://developers.cloudflare.com/durable-objects/platform/pricing/#sqlite-storage-backend) | 6 to 15 for each photo |
| [10 milliseconds of computing for each request](https://developers.cloudflare.com/workers/platform/limits/#cpu-time) | About 2 for a normal photo, measured on a Mac. See [For developers](#for-developers) |

Read on Cloudflare's pages on 2026-12-20. They can change.

The mailbox has limits of its own, so that a lost invite cannot fill your account:

- One photo: 5 MB. The app makes photos small enough by itself.
- One frame: 1,000 waiting photos, or 1 GB.
- One mailbox: 4 frames.
- A photo that nobody collects is deleted after 30 days. If your frame was off for longer, ask people to send their photos again.

## What it protects, and what not

Photos are locked on the phone and opened on the frame. The key is only in the invite link and on the frame.

**Cloudflare cannot read what is stored**: not the photos, the captions or the names. The same goes for a thief who copies the storage.

**What others can still do or see:**

- Cloudflare can see when photos are sent, how many, how large, and from which internet addresses.
- Everyone with the invite can send photos to your frame, and can fill the mailbox. Share it like a house key. If it got into the wrong hands, reset the invite in the app. That blocks all old invites, so everybody needs the new one.
- Everyone with your password can empty the mailbox or cut off your frame. They cannot read the photos.
- The page that opens an invite comes from the mailbox. Someone who takes over your Cloudflare account, or Cloudflare itself, could change that page so that it steals the key. If that worries you, let people scan the code with the app or paste the link into it. Then the page is not used.
- When you type the password into the app, it goes to the frame over your home Wi-Fi without extra protection. Somebody who is already on your Wi-Fi could read it.
- The mailbox is not a backup. A photo leaves it as soon as it is safe on the card.

After 5 wrong passwords from one address, that address has to wait a minute.

## Change the password

Type `npx wrangler secret put MAILBOX_PASSWORD` again. Or in the [Cloudflare dashboard](https://dash.cloudflare.com/?to=/:account/workers-and-pages): choose the mailbox, then **Settings**, then **Variables and Secrets**. Photos keep coming in. The app asks for the new password the next time it needs it.

## Start again

The mailbox says that it already has 4 boxes? Every frame makes a box, and a frame that was erased leaves its old box behind. Delete the mailbox as described below, set it up again, and connect your frames again in the app. Photos that are still waiting are lost, so let your frames collect them first.

## Remove it

1. In the app, remove the mailbox from your frame. That deletes the box and everything in it.
2. Delete the mailbox itself. In the `mailbox` folder, type:

   ```
   npx wrangler delete
   ```

   Or in the [dashboard](https://dash.cloudflare.com/?to=/:account/workers-and-pages): choose the mailbox, then **Settings**, scroll to the bottom, and choose **Delete**.
3. If you used the button, also delete the copy in your GitHub or GitLab account.

Photos that are already on the frame stay there. If you have nothing else at Cloudflare, you can close the account too.

---

## For developers

The contract is section 4 of [docs/interfaces.md](../docs/interfaces.md). The code is plain JavaScript without a build step.

| File | What it does |
|---|---|
| [src/mailbox.js](src/mailbox.js) | The rules: who may do what, and what every call answers. Knows nothing about Cloudflare |
| [src/store.js](src/store.js) | Keeps the photos in SQLite, and describes the interface for other storage |
| [src/worker.js](src/worker.js) | The Cloudflare part: one Durable Object for every box, and one that checks the password |
| [src/page.js](src/page.js) | The page at `/` that opens an invite |
| [src/limits.js](src/limits.js) | All limits |

### Run the tests

You need Node.js 22.19 or newer and the whole project, because the tests use the [shared test vectors](../docs/test-vectors/README.md).

```
npm install
npm test
```

They start the real mailbox on your computer, with Cloudflare's own runtime, real HTTP and real SQLite files. No account is needed.

To try it by hand, copy `.dev.vars.example` to `.dev.vars`, put in a password, and type `npm run dev`.

### Tested and not tested

Tested on a computer, on 2026-12-20, with macOS and Node 24:

- Every call, every error, every limit, and that the alarm deletes old photos
- Uploads that break off, uploads that are too long, large photos with an old invite, two at once, and five for the last free place
- A photo locked as in section 5, sent, searched for in the files on the disk, collected and opened again
- The page in a desktop browser, in phone size, light and dark

Not tested: anything on Cloudflare itself, the setup steps above, the button, a real phone, a real frame, and Windows.

### Good to know

- **Send a `User-Agent`.** On `workers.dev` addresses, Cloudflare [refuses some clients](https://developers.cloudflare.com/workers/configuration/routing/workers-dev/#browser-integrity-check-on-workersdev) with a default `User-Agent` before the mailbox sees them. The frame and the apps should send a name of their own.
- **Error words that the interfaces do not name:** `bad_request` 400, `slow_down` 429, `not_ready` 503 (the password is missing or breaks the rules), `try_later` 503, and `too_many_boxes` 507.
- **Computing time.** Measured inside the runtime on a Mac: about 2 ms for a photo of 0.8 MB, and 10 to 12 ms for the largest photo of 5 MB, with writing to the disk. Nobody knows yet how Cloudflare counts this.
- **One photo is held in memory** while it arrives, at most 5 MB, and is stored in one step at the end. So an upload that breaks off never reaches the storage. About 20 of the largest photos at the same moment would be more than the 128 MB that Cloudflare gives. Then those uploads should fail and the app tries again. We have not tried that.
- **At home.** To run it without Cloudflare, write a storage with the methods listed in [src/store.js](src/store.js), and a small server that passes requests to `answerItems` and `answerOwner`. [test/memory-store.js](test/memory-store.js) is an example that the tests use. Put HTTPS in front of it.

### What it uses from others

Nothing from others is in the mailbox that goes online. It is only our own code.

| Only on your computer | Licence | What for |
|---|---|---|
| [wrangler](https://github.com/cloudflare/workers-sdk) 4.176.0 | MIT or Apache-2.0 | Testing and putting the mailbox online |

Wrangler brings its own helpers, such as workerd (Apache-2.0) and esbuild (MIT). One of them, an image library called libvips, is under LGPL-3.0. The mailbox does not use it. `package-lock.json` lists them all with their licences.

Our code is MIT and this guide is CC BY 4.0, see [decision 9](../docs/decisions/0009-licences.md).
