"use strict";
const $ = id => document.getElementById(id);
const el = (tag, props = {}, ...kids) => { const e = Object.assign(document.createElement(tag), props); e.append(...kids); return e; };
const CHIP = "ESP32-S3", FLASH = "4MB", APP_AT = 0x10000;
const calm = matchMedia("(prefers-reduced-motion:reduce)").matches;

// ---- lettering, drawn with the same pen as the pictures -----------------------
function letters(text, size) {
  text = text.replaceAll("’", "'");
  let x = 0, body = "";
  for (const ch of text) { const [w, d] = DATA.glyphs[ch]; if (d) body += `<path d="${d}" transform="translate(${x.toFixed(2)})"/>`; x += w + DATA.gap; }
  const w = x - DATA.gap + 1, k = size / 6;
  return `<svg class="letters" aria-hidden="true" width="${(w * k).toFixed(1)}" height="${(9 * k).toFixed(1)}" viewBox="-.5 -.7 ${w.toFixed(2)} 9" fill="none" stroke="currentColor" stroke-width="${Math.max(.69, 7.5 / size * 1.1).toFixed(2)}" stroke-linecap="round" stroke-linejoin="round">${body}</svg>`;
}
document.querySelectorAll("[data-letters]").forEach(h => { h.setAttribute("role", "heading"); h.setAttribute("aria-level", h.tagName[1]); h.setAttribute("aria-label", h.dataset.letters); h.innerHTML = letters(h.dataset.letters, +h.dataset.size); });

// ---- scenes -------------------------------------------------------------------
const tabs = DATA.scenes.map((s, i) => {
  const b = el("button", { type: "button", innerHTML: s.art, onclick: () => show(i) }, el("span", { className: "name", textContent: s.name }), el("span", { className: "line", textContent: s.line }));
  $("scenes").append(el("li", {}, b));
  return b;
});
async function show(i) {
  tabs.forEach((t, k) => t.setAttribute("aria-pressed", k === i));
  $("caption").textContent = `Preview: ${DATA.scenes[i].name}`;
  let src = DATA.scenes[i].live;
  if (calm) {                                       // a still frame for people who prefer less motion
    const im = Object.assign(new Image(), { src }); await im.decode();
    const c = el("canvas", { width: 128, height: 128 }); c.getContext("2d").drawImage(im, 0, 0); src = c.toDataURL();
  }
  $("live").setAttribute("href", src);
}

// ---- status -------------------------------------------------------------------
const flow = document.querySelector(".flow");
document.querySelectorAll(".flow,.wire").forEach(p => p.setAttribute("pathLength", 1));
function wire(state) { $("stage").setAttribute("class", state); }
function progress(pct) {
  wire("linked sending"); flow.style.strokeDashoffset = 1 - pct / 100;
  let n = $("pct");
  if (pct < 100) { if (!n) $("act").replaceChildren(n = el("div", { id: "pct" })); n.setAttribute("role", "progressbar"); n.setAttribute("aria-label", "Install progress"); n.setAttribute("aria-valuenow", pct); n.innerHTML = letters(pct + "%", 34); }
}
function say(head, text = "", buttons = []) {
  $("head").textContent = head; $("text").textContent = text;
  $("act").replaceChildren(...buttons.map(([label, f, quiet]) => { const b = el("button", { type: "button", onclick: f, className: quiet ? "quiet" : "", innerHTML: letters(label, 13) }); b.setAttribute("aria-label", label); return b; }));
}
const installButton = (label = "Install") => [label, install];
let busy = false;
function idle() {
  wire("");
  if (!navigator.serial) return say("Open this page in Chrome or Edge on a computer", "This browser can’t talk to USB boards. Safari, Firefox and phones don’t support it.");
  say("Plug in the board", "Use a USB-C cable that carries data, then press Install.", [installButton()]);
}

// ---- installing -------------------------------------------------------------
async function unpack(text) {
  const raw = Uint8Array.from(atob(text), ch => ch.charCodeAt(0));
  return new Uint8Array(await new Response(new Blob([raw]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer());
}
class Stop extends Error { constructor(head, text) { super(head); this.head = head; this.text = text; } }

// What is on the board now: "same", "older", "blank" or "other".
async function whatsThere(loader) {
  for (const [size, md5] of [[DATA.size, DATA.md5], ...DATA.older])
    if (await loader.flashMd5sum(APP_AT, size) === md5) return md5 === DATA.md5 ? "same" : "older";
  return (await loader.readFlash(APP_AT, 16)).every(b => b === 0xff) ? "blank" : "other";
}
const ask = (head, text, yes, no) => new Promise(done => wire("linked") || say(head, text, [[yes, () => done(true)], [no, () => done(false), true]]));

async function install() {
  if (busy) return;
  let port;
  try { port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x303a }] }); }
  catch (e) {
    if (e.name === "NotFoundError") return say("No board chosen", "Press Install and pick “USB JTAG/serial debug unit” in the list. If the list is empty, see “If the board isn’t found” below.", [installButton()]);
    return say("The browser wouldn’t open the board list", e.message, [installButton("Try again")]);
  }
  busy = true;
  const transport = new esptool.Transport(port, false);
  let stage = "connect", loader, end;
  const log = [];
  try {
    say("Connecting to the board", "Keep it plugged in."); wire("linking");
    loader = new esptool.ESPLoader({ transport, baudrate: 115200, romBaudrate: 115200, terminal: { clean() {}, writeLine: s => log.push(s), write: s => log.push(s) } });
    await loader.main();
    stage = "check";
    if (loader.chip.CHIP_NAME !== CHIP) throw new Stop("This isn’t an S3 Mini Pro", `The board has an ${loader.chip.CHIP_NAME} chip and this needs an ${CHIP}. Nothing was changed.`);
    const size = await loader.detectFlashSize();
    if (size !== FLASH) throw new Stop("This isn’t an S3 Mini Pro", `It has the right chip but ${size || "an unknown amount"} of storage, where the S3 Mini Pro has ${FLASH}. Nothing was changed.`);
    say("Checking what’s on the board");
    const now = await whatsThere(loader);
    let go = true;
    if (now === "same") go = await ask("This board already has Molecule Sim", "It’s the same version. Installing again is safe.", "Install again", "Leave it");
    else if (now === "other") go = await ask("There’s something else on this board", "It could be another project, or an install that didn’t finish. Installing replaces it, and this page can’t bring it back.", "Replace it", "Leave it");
    if (!go) end = () => say("Nothing was changed", "The board is running what it had before.", [installButton()]);
    else {
      stage = "write";
      say(now === "older" ? "Updating Molecule Sim" : "Installing Molecule Sim", "Don’t unplug the board or close this page."); progress(0);
      const fileArray = [];
      for (const b of DATA.boot) fileArray.push({ address: b.address, data: await unpack(b.data) });
      fileArray.push({ address: APP_AT, data: await unpack(DATA.app) });
      const sizes = fileArray.map(f => f.data.length), all = sizes.reduce((a, b) => a + b);
      // Every part is read back as a checksum by the board; a mismatch throws.
      await loader.writeFlash({ fileArray, flashMode: "keep", flashFreq: "keep", flashSize: "keep", eraseAll: false, compress: true,
        reportProgress: (i, done, total) => progress(Math.floor(100 * (sizes.slice(0, i).reduce((a, b) => a + b, 0) + sizes[i] * done / total) / all)) });
      stage = "done";
      end = () => { say("Molecule Sim is on your board", "It’s restarting now. If it shows a test card, press any button on the board when the card has no red edge. If the screen stays dark, unplug the board and plug it back in.", [installButton("Install on another board")]); progress(100); };
    }
  } catch (e) {
    console.error(stage, e, log.join("\n"));
    end = () => {
      wire("");
      const again = [installButton("Try again")];
      if (e instanceof Stop) say(e.head, e.text, again);
      else if (stage === "write") say("The install didn’t finish", "The board won’t start until it does. Check the cable, then press Try again.", again);
      else if (stage === "connect" && /open/i.test(e.message)) say("Another program is using the board", "Close any serial monitor or other tab that is connected to it, then try again.", again);
      else say("The board didn’t answer", "Nothing was changed. Unplug it, hold the left button while you plug it back in, then let go and try again.", again);
    };
  }
  if (loader && loader.chip) try { await loader.after("hard_reset"); } catch (e) { console.warn("reset", e); }
  try { await transport.disconnect(); } catch (e) { console.warn("close", e); }
  busy = false;
  if (stage !== "done") wire("");
  end();
}
addEventListener("beforeunload", e => { if (busy) e.preventDefault(); });

show(DATA.scenes.length - 1);
idle();
