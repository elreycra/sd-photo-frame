# Mailbox

**Goal:** a tiny relay that each owner runs on their own free Cloudflare account. It keeps encrypted photos until the frame collects them. It also shows a small page that opens an invite in the app.

It is optional. The frame works without it.

## Things to get right

- It never sees a photo or a key. It only stores bytes and hands them back
- Stay inside the free plan: 10 ms of processing per request, 5 GB stored, 100,000 requests a day
- Use a Durable Object with SQLite storage, in pieces of 1 MB or less
- Limit the size and number of items, so a leaked invite cannot fill the account
- Delete uncollected items after 30 days
- Write it so the storage part can be swapped, for people who want to run it at home

## Done when

- It runs on a computer with the local tools, with tests for every call in the interfaces
- A test proves that stored data does not contain the photo
- A non-technical person can set it up from the guide
