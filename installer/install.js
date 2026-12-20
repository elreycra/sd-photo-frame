// Puts the software on the frame over USB. Uses Espressif's esptool-js.
import { emptySettings, explain, isWhole, pickBuild, problem, progress } from "./builds.js";

const $ = (id) => document.getElementById(id);
const button = $("install");
const frame = $("frame");
const log = $("log");

let manifest;

function say(text, bad = false) {
  $("status").textContent = text;
  $("status").classList.toggle("bad", bad);
}

function note(text) {
  log.textContent += text.endsWith("\n") ? text : `${text}\n`;
  log.scrollTop = log.scrollHeight;
}

async function download(path) {
  const answer = await fetch(new URL(`firmware/${path}`, import.meta.url), { cache: "no-cache" });
  if (!answer.ok) throw problem("The software could not be downloaded. Check your internet connection and try again.");
  return answer;
}

async function getParts(build) {
  const parts = [];
  for (const { file, offset, sha256 } of build.parts) {
    const data = new Uint8Array(await (await download(file)).arrayBuffer());
    if (!(await isWhole(data, sha256))) throw problem("The download is damaged. Reload this page and try again.");
    parts.push({ address: offset, data });
  }
  return parts;
}

async function install() {
  const { ESPLoader, Transport } = await import("./vendor/esptool-js-0.7.1.js");
  const port = await navigator.serial.requestPort();
  const transport = new Transport(port);
  try {
    say("Saying hello to the frame …");
    const terminal = { clean() {}, writeLine: note, write: note };
    const loader = new ESPLoader({ transport, baudrate: 921600, romBaudrate: 115200, terminal });
    await loader.main();

    if (loader.chip.CHIP_NAME !== "ESP32-P4")
      throw problem(`This is another kind of board (${loader.chip.CHIP_NAME}). Nothing was changed on it.`);
    const revision = await loader.chip.getChipRevision(loader);
    const build = pickBuild(manifest, revision);
    if (!build) throw problem(`There is no software for this version of the chip yet (${revision}). Please tell us.`);

    say("Getting the software …");
    const files = await getParts(build);
    if ($("fresh").checked) files.push(emptySettings(manifest.settings));

    frame.classList.add("working");
    const sizes = files.map((file) => file.data.length);
    await loader.writeFlash({
      fileArray: files,
      flashMode: "keep",
      flashFreq: "keep",
      flashSize: "keep",
      eraseAll: false,
      compress: true,
      reportProgress(index, written, total) {
        const done = progress(sizes, index, written, total);
        frame.style.setProperty("--done", done.toFixed(3));
        say(`Developing … ${Math.round(done * 100)} %. Leave the cable in.`);
      },
    });
    await loader.after("hard_reset");
    frame.classList.remove("working");
    say("Done! Your frame starts now and says hello. Follow what it shows.");
  } finally {
    await transport.disconnect().catch(() => {});
  }
}

button.addEventListener("click", async () => {
  button.disabled = true;
  log.textContent = "";
  frame.style.setProperty("--done", "0");
  try {
    await install();
    button.textContent = "Install on another frame";
  } catch (error) {
    frame.classList.remove("working");
    note(String(error?.stack ?? error));
    say(explain(error), true);
    button.textContent = "Install again";
  }
  button.disabled = false;
});

async function start() {
  if (!("serial" in navigator)) {
    button.disabled = true;
    say("This browser cannot talk to the frame. Open this page in Chrome or Edge on a computer.", true);
    return;
  }
  try {
    manifest = await (await download("manifest.json")).json();
    $("version").textContent = `Software version ${manifest.version}`;
  } catch {
    button.disabled = true;
    say("The software is not here yet. Please come back later.", true);
  }
}
start();
