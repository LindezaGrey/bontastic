// Printout simulator — kept in an IIFE so its consts (SERVICE_UUID, etc.)
// don't collide with the Controlcenter's inline Vue script (raw mustaches
// otherwise, because the Vue script dies with a duplicate const error).
(function () {
const LOGO_B64 = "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";
const PAPER_W = 384;

const logoImg = new Image();
logoImg.src = 'data:image/png;base64,' + LOGO_B64;

// --- paper state -------------------------------------------------------
const canvas = document.getElementById('paper');
const ctx = canvas.getContext('2d');
let y = 0;

function ensureHeight(need) {
  if (y + need > canvas.height) {
    const bigger = document.createElement('canvas');
    bigger.width = canvas.width;
    bigger.height = Math.max(canvas.height * 2, y + need);
    bigger.getContext('2d').drawImage(canvas, 0, 0);
    const cssW = canvas.style.width, cssH = canvas.style.height;
    canvas.width = bigger.width; canvas.height = bigger.height;
    ctx.drawImage(bigger, 0, 0);
    canvas.style.width = cssW; canvas.style.height = cssH;
  }
}

function clearPaper() {
  const cssW = canvas.style.width;
  canvas.width = PAPER_W; canvas.height = 400;
  canvas.style.width = cssW || '384px';
  canvas.style.height = 'auto';
  ctx.fillStyle = '#f4f2ec';
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  y = 0;
}
clearPaper();

function feed(n) { // n blank lines at current line height
  const h = n * settings().lineHeight;
  ensureHeight(h); y += h;
}

// --- settings ----------------------------------------------------------
function settings() {
  return {
    font: +document.getElementById('font').value,
    size: +document.getElementById('size').value,
    justify: +document.getElementById('justify').value,
    lineHeight: +document.getElementById('lineHeight').value || 30,
    bold: document.getElementById('dec1').checked,
    inverse: document.getElementById('dec2').checked,
    strike: document.getElementById('dec4').checked,
    doubleWidth: document.getElementById('dec8').checked,
    // NOTE: flip180 (printer mounted 180°) needs no rendering change here:
    // the firmware rotates the glyphs (ESC {), so the sheet reads correctly
    // either way — this preview shows the reading orientation. Only the
    // upside-down DECORATION (dec16) changes what the sheet looks like.
    upsideDown: document.getElementById('dec16').checked,
  };
}
function syncUpsideView() {
  document.getElementById('paperwrap').classList.toggle('upside', settings().upsideDown);
}
document.querySelectorAll('.controls input, .controls select').forEach(el =>
  el.addEventListener('change', syncUpsideView));

// font metrics in dots: A = 12x24, B = 9x17 (from firmware getCharsPerLine)
function cell() {
  const s = settings();
  const cw = s.font ? 9 : 12;
  const ch = s.font ? 17 : 24;
  const dw = (s.size === 2) || s.doubleWidth;
  const dh = (s.size >= 1);
  return { w: cw * (dw ? 2 : 1), h: ch * (dh ? 2 : 1) };
}
function charsPerLine() {
  const base = settings().font ? 42 : 32;
  const dw = (settings().size === 2) || settings().doubleWidth;
  return dw ? base / 2 : base;
}

// --- text --------------------------------------------------------------
// mirrors the firmware: processTextForPrinter maps emoji -> shortcode, here simplified
function processText(t) { return t; }

// wrapText — same greedy algorithm as PrintHelpers.cpp
function wrapText(text, maxWidth) {
  const lines = [];
  let start = 0; const len = text.length;
  while (start < len) {
    let end = text.indexOf('\n', start);
    if (end === -1) end = len;
    let line = text.slice(start, end);
    if (line.endsWith('\r')) line = line.slice(0, -1);
    if (line === '') { lines.push(''); start = end + 1; continue; }
    let ls = 0;
    while (ls < line.length) {
      if (line.length - ls <= maxWidth) { lines.push(line.slice(ls)); break; }
      let bp = line.lastIndexOf(' ', ls + maxWidth);
      if (bp === -1 || bp < ls) bp = ls + maxWidth;
      lines.push(line.slice(ls, bp));
      ls = bp;
      if (line[ls] === ' ') ls++;
    }
    start = end + 1;
  }
  return lines;
}

function drawTextLine(str, style, justifyOverride) {
  const c = cell();
  const lineH = style.lineHeight * (style.size >= 1 ? 2 : 1);
  ensureHeight(lineH);
  const fs = style.font ? 15 : 19;
  ctx.font = `${style.bold ? 'bold ' : ''}${fs}px "Courier New", monospace`;
  // measure at cell granularity
  const units = Math.min(str.length, charsPerLine());
  const textW = units * c.w;
  let x = 0;
  const just = justifyOverride !== undefined ? justifyOverride : style.justify;
  if (just === 1) x = (PAPER_W - textW) / 2;
  else if (just === 2) x = PAPER_W - textW;
  if (style.inverse) {
    ctx.fillStyle = '#1c1c1c';
    ctx.fillRect(x, y, textW, lineH);
    ctx.fillStyle = '#f4f2ec';
  } else {
    ctx.fillStyle = '#1c1c1c';
  }
  ctx.textBaseline = 'top';
  for (let i = 0; i < units; i++) {
    const ch = str[i];
    const chW = ctx.measureText(ch).width;
    const scale = Math.min(c.w / chW, 1.4);
    ctx.save();
    ctx.translate(x + i * c.w, y + (lineH - c.h) / 2);
    ctx.scale(scale, c.h / fs);
    ctx.fillText(ch, 0, 0);
    ctx.restore();
  }
  if (style.strike) {
    ctx.fillStyle = '#1c1c1c';
    ctx.fillRect(x, y + lineH / 2, textW, 2);
  }
  y += lineH;
}

// println with hardware-style pixel wrapping; firmware's own wrapText only
// kicks in for upside-down, replicate that too
function println(text, opts = {}) {
  const s = settings();
  const style = { ...s, lineHeight: s.lineHeight };
  let lines = [text];
  if (s.upsideDown && !opts.noWrap) {
    lines = wrapText(text, charsPerLine());
    lines.reverse();
  }
  for (const l of lines) {
    // hardware wrap (pixel based, here char based — same result with monospace cells)
    const max = charsPerLine();
    let rest = l;
    do {
      drawTextLine(rest.slice(0, max), style, opts.justify);
      rest = rest.slice(max);
    } while (rest.length);
  }
}

// --- raster ------------------------------------------------------------
function raster(img, wDots, hDots) {
  ensureHeight(hDots);
  ctx.drawImage(img, 0, 0, img.width, img.height, 0, y, wDots, hDots);
  y += hDots;
}

// --- QR ----------------------------------------------------------------
function qrCanvas(text, moduleDots) {
  const c = document.createElement('canvas');
  try {
    if (typeof qrcode === 'function') {
      const qr = qrcode(0, 'M');
      qr.addData(text);
      qr.make();
      const n = qr.getModuleCount();
      const border = 4;
      c.width = c.height = (n + 2 * border) * moduleDots;
      const g = c.getContext('2d');
      g.fillStyle = '#fff'; g.fillRect(0, 0, c.width, c.height);
      g.fillStyle = '#111';
      for (let r = 0; r < n; r++)
        for (let col = 0; col < n; col++)
          if (qr.isDark(r, col)) g.fillRect((col + border) * moduleDots, (r + border) * moduleDots, moduleDots, moduleDots);
      return c;
    }
  } catch (e) { /* fall through to placeholder */ }
  // offline placeholder
  const n = 29, border = 4;
  c.width = c.height = (n + 2 * border) * moduleDots;
  const g = c.getContext('2d');
  g.fillStyle = '#fff'; g.fillRect(0, 0, c.width, c.height);
  g.fillStyle = '#111';
  let seed = text.length;
  for (let r = 0; r < n; r++)
    for (let col = 0; col < n; col++) {
      seed = (seed * 31 + r * 7 + col * 13) % 97;
      if (seed % 2) g.fillRect((col + border) * moduleDots, (r + border) * moduleDots, moduleDots, moduleDots);
    }
  return c;
}

function qrPrint(text, justifyOverride) {
  const c = qrCanvas(text, 4);
  ensureHeight(c.height);
  let x = 0;
  const just = justifyOverride !== undefined ? justifyOverride : settings().justify;
  if (just === 1) x = (PAPER_W - c.width) / 2;
  else if (just === 2) x = PAPER_W - c.width;
  ctx.drawImage(c, x, y);
  y += c.height;
}

// --- sequences (exact firmware order) ----------------------------------
function simStartup() {
  // printStartupLogo(): logo (or upside-down) + feed(2)
  raster(logoImg, 384, 179);
  feed(2);
}

function simTimed() {
  // ContestQrModule::contestQrLoop()
  const s = settings();
  const ud = s.upsideDown;
  raster(logoImg, 384, 179);
  feed(2);
  // justify('C') is set before the QR part
  qrPrint('https://meshtastic.org/e/?add=true#CjESILQC2idq9-coIo9Sggdz78UgpetPU2o7-F2ITBLHMOyWGglib250YXN0aWMoATABEg8IATgDQANIAVAbaAHABgE', 1);
  println('Hint for the badge', { justify: 1 });
  feed(2);
}

function compactTime(t) {
  // "%d.%m. %H:%M"
  const m = t.match(/^(\d{4})-(\d{2})-(\d{2}) (\d{2}):(\d{2})/);
  if (!m) return t;
  return `${m[3]}.${m[2]}. ${m[4]}:${m[5]}`;
}

function printMessage(sender, timeStr, body, channel) {
  const s = settings();
  if (!document.getElementById('compact').checked) {
    // --- old layout (pre-rework printTextMessage) ---
    println('----------------');
    drawFromLine(sender, s, !s.inverse);
    println('Time: ' + timeStr);
    println(body);
    feed(2);
    return;
  }
  // --- compact layout proposal ---
  // One font-B header line: [ inverted " Sender " ] dd.mm. HH:MM <tag>
  // where <tag> is the channel name or "direct" for DMs.
  // Body: word-wrapped at chars/line (no mid-word splits), feed(1).
  const time = compactTime(timeStr);
  const max = charsPerLineB(); // header uses font B
  let tag = channel || 'direct';
  const tagMax = max > 16 ? max - 16 : 1;
  if (tag.length > tagMax) tag = tag.slice(0, tagMax);
  let snd = sender || '?';
  const maxSender = Math.max(1, max - (2 + 1 + time.length + 1 + tag.length));
  if (snd.length > maxSender) snd = snd.slice(0, maxSender);
  // When flipped, the first printed line ends up at the BOTTOM of the reading
  // view — print the body (reversed) first and the header LAST (same as the
  // firmware), so the header lands on top after rotating the sheet.
  let lines = wrapText(body, charsPerLine());
  if (s.upsideDown) {
    lines.reverse();
    for (const l of lines) {
      let rest = l;
      do {
        drawTextLine(rest.slice(0, charsPerLine()), s, s.justify);
        rest = rest.slice(charsPerLine());
      } while (rest.length);
    }
    drawHeaderCompact(snd, time, s, tag);
  } else {
    drawHeaderCompact(snd, time, s, tag);
    for (const l of lines) {
      let rest = l;
      do {
        drawTextLine(rest.slice(0, charsPerLine()), s, s.justify);
        rest = rest.slice(charsPerLine());
      } while (rest.length);
    }
  }
  feed(1);
}

function charsPerLineB() { return 42; }

function drawHeaderCompact(sender, time, s, tag) {
  // font B line: inverse-padded sender, then time and channel/direct tag
  const cw = 9 * ((s.size === 2) || s.doubleWidth ? 2 : 1);
  const ch = 17 * (s.size >= 1 ? 2 : 1);
  const lineH = s.lineHeight * (s.size >= 1 ? 2 : 1);
  ensureHeight(lineH);
  const fs = 15;
  ctx.font = `${s.bold ? 'bold ' : ''}${fs}px "Courier New", monospace`;
  const blocks = [{ text: ' ' + sender + ' ', inv: true },
                  { text: ' ' + time + ' ' + (tag || 'direct'), inv: false }];
  const totalW = blocks.reduce((a, b) => a + b.text.length * cw, 0);
  let x = 0;
  if (s.justify === 1) x = (PAPER_W - totalW) / 2;
  else if (s.justify === 2) x = PAPER_W - totalW;
  ctx.textBaseline = 'top';
  for (const b of blocks) {
    if (b.inv) { ctx.fillStyle = '#1c1c1c'; ctx.fillRect(x, y, b.text.length * cw, lineH); }
    ctx.fillStyle = b.inv ? '#f4f2ec' : '#1c1c1c';
    for (let i = 0; i < b.text.length; i++) {
      const chW = ctx.measureText(b.text[i]).width;
      const scale = Math.min(cw / chW, 1.4);
      ctx.save();
      ctx.translate(x + i * cw, y + (lineH - ch) / 2);
      ctx.scale(scale, ch / fs);
      ctx.fillText(b.text[i], 0, 0);
      ctx.restore();
    }
    x += b.text.length * cw;
  }
  y += lineH;
}

function simMessage() {
  printMessage(
    document.getElementById('sender').value || '?',
    document.getElementById('timestamp').value,
    processText(document.getElementById('body').value));
}

function simMeshtastic() {
  // MeshtasticClient TEXT_MESSAGE_APP: sender = node long name from NODEINFO,
  // fallback "!%08x" of the node number; time = packet.rx_time from the node.
  printMessage(
    document.getElementById('sender').value || '!a1b2c3d4',
    document.getElementById('timestamp').value,
    processText(document.getElementById('body').value));
}

function simMeshCoreChannel() {
  // MeshCoreClient.handleChannelMsg(): channel text arrives as
  // "<sender>: <msg>"; sender = name before the first ": " (fallback: channel
  // name). Channel name shown would be the sender here.
  const body = document.getElementById('body').value;
  let sender = 'Public';
  let text = body;
  const sep = body.indexOf(': ');
  if (sep > 0 && sep < 33) {
    sender = body.slice(0, sep);
    text = body.slice(sep + 2);
  }
  printMessage(sender, document.getElementById('timestamp').value, processText(text), 'Public');
}

function simMeshCoreDirect() {
  // MeshCoreClient.handleContactMsg(): sender = 6-byte pubkey prefix
  // formatted as hex (no contact-name lookup implemented on device).
  printMessage(
    'A1B2C3',
    document.getElementById('timestamp').value,
    processText(document.getElementById('body').value));
}

function drawFromLine(sender, s, inverse) {
  // "From: " printed in current style, sender printed with opposite of inverse setting
  const c = cell();
  const lineH = s.lineHeight * (s.size >= 1 ? 2 : 1);
  ensureHeight(lineH);
  const fs = s.font ? 15 : 19;
  ctx.font = `${s.bold ? 'bold ' : ''}${fs}px "Courier New", monospace`;
  const fromW = Math.min(6, charsPerLine()) * c.w;
  const sndUnits = Math.min(sender.length, Math.max(0, charsPerLine() - 6));
  const textW = fromW + sndUnits * c.w;
  let x = 0;
  if (s.justify === 1) x = (PAPER_W - textW) / 2;
  else if (s.justify === 2) x = PAPER_W - textW;
  ctx.textBaseline = 'top';
  // "From: "
  ctx.fillStyle = '#1c1c1c';
  for (let i = 0; i < 6; i++) drawCharAt('From: '[i], x + i * c.w, y + (lineH - c.h) / 2, c, fs, false);
  // sender, inverted
  if (inverse) { ctx.fillStyle = '#1c1c1c'; ctx.fillRect(x + fromW, y, sndUnits * c.w, lineH); }
  ctx.fillStyle = inverse ? '#f4f2ec' : '#1c1c1c';
  for (let i = 0; i < sndUnits; i++) drawCharAt(sender[i], x + fromW + i * c.w, y + (lineH - c.h) / 2, c, fs, false);
  y += lineH;
}
function drawCharAt(ch, x, yTop, c, fs, fill) {
  ctx.font = `${settings().bold ? 'bold ' : ''}${fs}px "Courier New", monospace`;
  const chW = ctx.measureText(ch).width;
  const scale = Math.min(c.w / chW, 1.4);
  ctx.save();
  ctx.translate(x, yTop);
  ctx.scale(scale, c.h / fs);
  ctx.fillText(ch, 0, 0);
  ctx.restore();
}

// --- real printer over Web Bluetooth (raw ESC/POS tunnel) --------------
// The simulator owns no BLE connection of its own: it piggybacks on the
// Controlcenter link (service exposed as window.bontasticLink).
const RAW_PRINT_UUID = '5a1a001a-8f19-4a86-9a9e-7b4f7f9b0002';
let rawChar = null;
let sharedLinkReady = false;

function bleStatus(msg) { document.getElementById('bleStatus').textContent = 'raw-print tunnel: ' + msg; }

function setConnectedState(connected) {
  sharedLinkReady = connected;
  document.getElementById('btnPrint').disabled = !connected;
}

// Reuse the Controlcenter's existing GATT link. Returns true on success.
async function trySharedLink() {
  const service = window.bontasticLink;
  if (!service) {
    rawChar = null;
    return false;
  }
  try {
    rawChar = await service.getCharacteristic(RAW_PRINT_UUID);
    setConnectedState(true);
    bleStatus('shared with controlcenter link');
    return true;
  } catch (err) {
    rawChar = null;
    return false;
  }
}

// Watch the controlcenter link: acquire the raw-print characteristic when
// the link comes up, drop it when the link goes away.
setInterval(async () => {
  const service = window.bontasticLink;
  if (!service) {
    if (sharedLinkReady) {
      rawChar = null;
      setConnectedState(false);
      bleStatus('not connected — establish the link at the top');
    }
    return;
  }
  if (!sharedLinkReady) {
    await trySharedLink();
  }
}, 500);

function escposFromCanvas() {
  // crop trailing blank rows (keep 8 rows of padding)
  const img = ctx.getImageData(0, 0, PAPER_W, canvas.height).data;
  let lastInk = 0;
  for (let row = 0; row < canvas.height; row++) {
    for (let x = 0; x < PAPER_W; x++) {
      if (img[(row * PAPER_W + x) * 4] < 128) lastInk = row;
    }
  }
  if (lastInk === 0 && img[0] > 128) {
    // nothing on the paper at all
    return null;
  }
  return { img, h: Math.min(canvas.height, lastInk + 1 + 8) };
}

// Build one small, self-contained raster slice (own GS v 0 header). Slices
// keep the printer's buffer demand tiny and make the stream self-syncing:
// a glitch can only corrupt one slice, the next starts with a fresh header.
const SLICE_ROWS = 64;

function rasterSlice(img, yStart, rows) {
  const wBytes = PAPER_W / 8;
  const bytes = [0x1D, 0x76, 0x30, 0x00, wBytes & 0xFF, 0x00,
                 rows & 0xFF, (rows >> 8) & 0xFF];
  const row = new Uint8Array(wBytes);
  for (let y2 = 0; y2 < rows; y2++) {
    row.fill(0);
    const py = yStart + y2;
    for (let x = 0; x < PAPER_W; x++) {
      if (img[(py * PAPER_W + x) * 4] < 128) row[x >> 3] |= 0x80 >> (x & 7);
    }
    bytes.push(...row);
  }
  return Uint8Array.from(bytes);
}

async function printToReal() {
  if (!rawChar && !(await trySharedLink())) { bleStatus('not connected'); return; }
  const sheet = escposFromCanvas();
  if (!sheet) {
    bleStatus('paper is blank - run a sequence button first');
    return;
  }
  try {
    const chunkSize = 480; // < MTU-3 (NimBLE MTU 512)
    let sent = 0;
    const slices = Math.ceil(sheet.h / SLICE_ROWS);
    for (let sIdx = 0; sIdx < slices; sIdx++) {
      const rows = Math.min(SLICE_ROWS, sheet.h - sIdx * SLICE_ROWS);
      const slice = rasterSlice(sheet.img, sIdx * SLICE_ROWS, rows);
      for (let off = 0; off < slice.length; off += chunkSize) {
        const sub = slice.subarray(off, Math.min(off + chunkSize, slice.length));
        // spec.rename: writeValueWithResponse (newer) vs writeValue (legacy)
        if (rawChar.writeValueWithResponse) {
          await rawChar.writeValueWithResponse(sub);
        } else {
          await rawChar.writeValue(sub);
        }
        await new Promise(r => setTimeout(r, 30)); // let the 9600-baud UART drain
        sent += sub.length;
      }
      bleStatus(`printing... slice ${sIdx + 1}/${slices} (${sent} bytes)`);
      await new Promise(r => setTimeout(r, 60)); // let the printer actually print the slice
    }
    bleStatus(`printed ${sheet.h} rows in ${slices} slices`);
    if (document.getElementById('autoClear').checked) clearPaper();
  } catch (err) {
    // the shared controlcenter link may have dropped — try to re-acquire
    rawChar = null;
    if (window.bontasticLink && (await trySharedLink())) {
      bleStatus('link re-established, try printing again');
    } else {
      bleStatus('print failed: ' + err.message);
    }
  }
}

function simPosition() {
  // printPosition() is a stub in the firmware — only a BLE log, nothing printed.
  println('(position prints are disabled in firmware — stub only)', { justify: 1 });
  feed(1);
}

function simInfo() {
  // printInfo(label, value)
  println('Manufacturer: Espressif');
  feed(1);
}

window.simStartup = simStartup;
window.simTimed = simTimed;
window.simMessage = simMessage;
window.simMeshtastic = simMeshtastic;
window.simMeshCoreChannel = simMeshCoreChannel;
window.simMeshCoreDirect = simMeshCoreDirect;
window.simPosition = simPosition;
window.simInfo = simInfo;
window.clearPaper = clearPaper;
window.printToReal = printToReal;
})();
