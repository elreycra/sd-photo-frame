// The parts of the installer that need no browser, so that they can be tested.

/** Finds the program for this chip. One program cannot run on both kinds of chip. */
export function pickBuild(manifest, revision) {
  return manifest.builds.find((build) => revision >= build.minRevision && revision <= build.maxRevision);
}

/** A block that is as good as erased, for forgetting the Wi-Fi and the phones. */
export function emptySettings({ offset, size }) {
  return { address: offset, data: new Uint8Array(size).fill(0xff) };
}

/** Checks that a downloaded file is whole. */
export async function isWhole(bytes, sha256) {
  const hash = new Uint8Array(await crypto.subtle.digest("SHA-256", bytes));
  return [...hash].map((byte) => byte.toString(16).padStart(2, "0")).join("") === sha256;
}

/** How much of all files is written, from 0 to 1. */
export function progress(sizes, index, written, total) {
  const all = sizes.reduce((sum, size) => sum + size, 0);
  const before = sizes.slice(0, index).reduce((sum, size) => sum + size, 0);
  return all ? Math.min(1, (before + (total ? written / total : 1) * sizes[index]) / all) : 0;
}

/** Turns an error into words that help. */
export function explain(error) {
  const text = String(error?.message ?? error);
  if (error?.name === "NotFoundError") return "No line was chosen. Connect the frame and press Install again.";
  if (error?.name === "InvalidStateError" || /already open|Failed to open/i.test(text))
    return "Another program is using the frame. Close other tabs and programs that use it, then press Install again.";
  if (error?.name === "NetworkError" || /lost|disconnected/i.test(text))
    return "The connection was lost. Check the cable and press Install again. Nothing is broken.";
  if (/connect|sync|timeout|timed out/i.test(text)) return "The frame does not answer. Open “It does not work” below and try the BOOT button.";
  return error?.forPeople ? text : "That did not work. Press Install again. If it keeps failing, open “It does not work” below.";
}

export function problem(text) {
  return Object.assign(new Error(text), { forPeople: true });
}
