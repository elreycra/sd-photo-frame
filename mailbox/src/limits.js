// Every limit of the mailbox in one place. The first five come from section 4
// of docs/interfaces.md, so change them there first.

export const ITEM_BYTES = 5_000_000; // one photo
export const BOX_BYTES = 1_000_000_000; // all photos in one box
export const BOX_ITEMS = 1_000; // photos in one box
export const KEEP_MS = 30 * 24 * 60 * 60 * 1000; // 30 days
export const LIST_ITEMS = 100; // photos in one answer

// Photos are cut into pieces of this size before they are stored.
export const PIECE_BYTES = 1_000_000;

// Cloudflare's free plan stores 5 GB for the whole account. Four full boxes fit,
// with some room left for other things the owner may have there.
export const BOXES = 4;

// After this many wrong passwords, an address has to wait.
export const WRONG_TRIES = 5;
export const WAIT_MS = 60 * 1000;
