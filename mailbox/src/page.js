// The small page at "/". Somebody who gets an invite lands here and taps the
// button, which opens the invite in the app.
//
// The secret part of an invite comes after the # in the address. Browsers never
// send that part to a server, and this page does not send it anywhere either.

const APP = "https://github.com/elreycra/sd-photo-frame";

const STYLE = `
:root {
  color-scheme: light dark;
  --paper: light-dark(#fbf6ec, #1d1a17);
  --ink: light-dark(#2b2520, #f3ebdf);
  --soft: light-dark(#6a5f54, #b9ab9a);
  --line: light-dark(#e2d6c2, #3a332c);
  --button: light-dark(#a8431f, #f0a173);
  --on-button: light-dark(#ffffff, #2a1408);
}
* { box-sizing: border-box; }
body {
  margin: 0; min-height: 100vh; min-height: 100dvh; padding: 1.5rem;
  display: grid; place-items: center;
  background: var(--paper); color: var(--ink);
  font: 1.0625rem/1.5 system-ui, sans-serif;
}
main { width: 100%; max-width: 26rem; }
svg { display: block; width: 8rem; margin: 0 auto 1.5rem; }
h1 { margin: 0 0 .75rem; font-size: 1.625rem; line-height: 1.2; text-wrap: balance; }
p { margin: 0 0 1rem; }
a { color: inherit; }
.button {
  display: block; margin: 1.5rem 0; padding: .9rem 1rem; border-radius: .75rem;
  background: var(--button); color: var(--on-button);
  font-weight: 600; text-align: center; text-decoration: none;
}
.button:focus-visible, a:focus-visible { outline: 3px solid var(--ink); outline-offset: 3px; }
.small { color: var(--soft); font-size: .9375rem; border-top: 1px solid var(--line); padding-top: 1rem; }
[hidden] { display: none; }
`;

const SCRIPT = `
function show() {
  const invite = new URLSearchParams(location.hash.slice(1));
  const complete = ["b", "t", "k"].every((name) => invite.get(name));
  document.getElementById("open").href =
    "photoframe://join#u=" + encodeURIComponent(location.host) + "&" + location.hash.slice(1);
  document.getElementById("invite").hidden = !complete;
  document.getElementById("broken").hidden = complete || location.hash.length < 2;
  document.getElementById("nothing").hidden = location.hash.length > 1;
}
addEventListener("hashchange", show);
show();
`;

// A picture frame with a letter in it.
const DRAWING = `
<svg viewBox="0 0 128 96" fill="none" stroke="currentColor" stroke-width="4" stroke-linejoin="round" aria-hidden="true">
  <rect x="4" y="4" width="120" height="88" rx="8"/>
  <path d="M30 28h68v42H30zM30 30l34 24 34-24" stroke="var(--button)"/>
</svg>`;

const GET_APP = `<a href="${APP}" rel="noreferrer">github.com/elreycra/sd-photo-frame</a>`;

/** Makes the page. `problem` says why the mailbox does not work yet, if it does not. */
export function page(problem) {
  // Only the style and script that carry this random word may run.
  const nonce = crypto.randomUUID();
  const html = `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="robots" content="noindex">
<title>Photo frame mailbox</title>
<link rel="icon" href="data:,">
<style nonce="${nonce}">${STYLE}</style>
</head>
<body>
<main>
${DRAWING}
<section id="invite" hidden>
  <h1>You can send photos to a frame</h1>
  <p>Somebody shared their photo frame with you. Open the invite in the app, pick a photo, and it shows up on their frame.</p>
  <a class="button" id="open" href="#">Open in the app</a>
  <p>Nothing happens? Then this phone does not have the app yet. Get it at ${GET_APP}, then come back here and tap the button again. You can also copy the address of this page and paste it into the app.</p>
  <p class="small">Keep this link to yourself, like a house key. Everyone who has it can send photos to this frame.</p>
</section>
<section id="broken" hidden>
  <h1>This invite is not complete</h1>
  <p>A part of the link is missing. Copy the whole link and open it again, or ask for a new one.</p>
</section>
<section id="nothing">
  <h1>A mailbox for a photo frame</h1>
  <p>Photos wait here, locked, until a photo frame collects them.</p>
  <p>To send one, you need an invite link from the owner of the frame, and the app from ${GET_APP}.</p>
  <p class="small">${problem ?? "This mailbox is ready."}</p>
  <noscript><p>Opening an invite here needs JavaScript. You can also paste the link into the app.</p></noscript>
</section>
</main>
<script nonce="${nonce}">${SCRIPT}</script>
</body>
</html>
`;
  return new Response(html, {
    headers: {
      "Content-Type": "text/html; charset=utf-8",
      "Content-Security-Policy":
        `default-src 'none'; script-src 'nonce-${nonce}'; style-src 'nonce-${nonce}'; img-src data:; ` +
        "base-uri 'none'; form-action 'none'; frame-ancestors 'none'",
      "Referrer-Policy": "no-referrer",
      "Cache-Control": "no-store",
      "Strict-Transport-Security": "max-age=31536000",
      "X-Content-Type-Options": "nosniff",
    },
  });
}
