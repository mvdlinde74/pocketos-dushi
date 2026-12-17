// Two Islands Riddim: a visual step sequencer for two islands.
// Aruba (left, sand and turquoise) and Jamaica (right, green and gold)
// share one 16-step grid. The raith-web-v1 format has no audio, so every
// hit is made visible: ripples, a breathing island and a spoken word.
// Team Dushi (Michel) with Team PocketOS. MIT licensed.

// Everything lives in one closure so no name collides with the runner.
const app = (() => {
const W = 800, H = 480;
const STEPS = 16, LANES = 4;
const GX = 132, GY = 62, CW = 34, CH = 76, GAP = 4;   // grid geometry
const BY = 402, BH = 66;                                // button bar
const BUTTONS = ["PLAY", "-", "+", "WIND", "RIDDIM", "CLEAR"];
const BX = [12, 140, 216, 292, 428, 616], BW = [120, 68, 68, 128, 180, 172];
const LANE_NAMES = ["TAMBU", "WIRI", "DROP", "SKANK"];
const LANE_WORDS = ["BOEM", "TSJIK", "BA-DUM", "TAK"];
const WINDS = [[0, "KALM"], [0.18, "BRIES"], [0.34, "PASAAT"]];
// [button name, TAMBU, WIRI, DROP, SKANK, tempo (0 = keep), wind]
// Patterns are simple, original grids in the feel of each style.
const PRESETS = [
  ["TWO ISLANDS", ["x..x..x.x..x..x.", "x.x.x.x.x.x.x.x.", "........x.......", "....x.......x..."], 96, 1],
  ["IRIE DROP", ["........x.......", "x.x.x.x.x.x.x.x.", "........x.......", "....x.......x..."], 76, 2],
  ["YARD SHAKE", ["....x.......x...", "..x...x...x...x.", "x......xx.......", "x..x..x...x.x..."], 100, 0],
  ["DEMBOW DUSHI", ["...x..x....x..x.", "x.x.x.x.x.x.x.x.", "x...x...x...x...", "......x.......x."], 92, 0],
  ["CLAVE CALOR", ["...x..x....x..x.", "..x...x...x...x.", "x...x...x...x...", "x..x..x...x.x..."], 96, 0],
  ["COMBINA 297", ["x..x..x.x..x..x.", "x.xxx.xxx.xxx.xx", "x...x...x...x...", "..x...x...x...x."], 124, 0],
  ["TAMBU NIGHT", ["x..x..x...x.x...", "x.xxx.xxx.xxx.xx", "................", "................"], 0, 1],
  ["STEPPERS", ["x...x...x...x...", "..x...x...x...x.", "x...x...x...x...", "....x.......x..."], 84, 1],
  ["SCHONE LEI", ["................", "................", "................", "................"], 0, -1],
];

let gpu, cell = [], playing = true, bpm = 96, wind = 1, preset = 0;
let step = 0, stepClock = 0, beatFlash = [0, 0, 0, 0], island = [0, 0];
let ripples = [], words = [], t = 0, cursor = {x: 0, y: 0}, cursorShow = 0;
let prevKeys = 0, touches = new Map(), lastStatus = "";

// ---- colour helpers -------------------------------------------------------
function c565(r, g, b) { return gpu.rgb(r, g, b); }
function rgba(r, g, b, a) { return (((r & 255) << 24) | ((g & 255) << 16) | ((b & 255) << 8) | (a & 255)) >>> 0; }
const PAL = {};
function palette() {
  PAL.sea = c565(9, 44, 66); PAL.night = c565(6, 22, 34); PAL.bar = c565(4, 14, 22);
  PAL.sand = c565(238, 205, 150); PAL.turq = c565(32, 196, 205); PAL.turqDim = c565(14, 70, 84);
  PAL.green = c565(28, 150, 70); PAL.gold = c565(255, 200, 20); PAL.greenDim = c565(16, 66, 40);
  PAL.goldDim = c565(92, 74, 18); PAL.white = 0xffff; PAL.red = c565(225, 40, 50);
  PAL.cellOff = c565(18, 46, 64); PAL.button = c565(20, 52, 72); PAL.buttonOn = c565(255, 200, 20);
}
const LANE_ON = () => [PAL.turq, PAL.sand, PAL.green, PAL.gold];
const LANE_RGBA = [rgba(80, 230, 235, 255), rgba(250, 225, 170, 255), rgba(70, 210, 110, 255), rgba(255, 210, 40, 255)];

function loadPreset(i) {
  preset = i;
  const p = PRESETS[i];
  for (let l = 0; l < LANES; l++) for (let s = 0; s < STEPS; s++) cell[l][s] = p[1][l][s] === "x";
  if (p[2]) bpm = p[2];
  if (p[3] >= 0) wind = p[3];
}

// ---- timing -----------------------------------------------------------------
function stepLength(s) {
  const base = 60 / bpm / 4, swing = WINDS[wind][0];
  return s % 2 === 0 ? base * (1 + swing) : base * (1 - swing);
}
function trigger(s) {
  for (let l = 0; l < LANES; l++) {
    if (!cell[l][s]) continue;
    beatFlash[l] = 1;
    island[l < 2 ? 0 : 1] = 1;
    if (ripples.length < 28) ripples.push({x: GX + s * CW + (CW - GAP) / 2, y: GY + l * CH + (CH - GAP) / 2, age: 0, lane: l});
    if (words.length < 8) words.push({lane: l, age: 0});
  }
}

// ---- input --------------------------------------------------------------------
function hitCell(x, y) {
  if (x < GX || y < GY) return null;
  const s = Math.floor((x - GX) / CW), l = Math.floor((y - GY) / CH);
  if (s < 0 || s >= STEPS || l < 0 || l >= LANES) return null;
  if ((x - GX) % CW >= CW - GAP || (y - GY) % CH >= CH - GAP) return null;
  return {s, l};
}
function hitButton(x, y) {
  if (y < BY || y >= BY + BH) return -1;
  for (let i = 0; i < BUTTONS.length; i++) if (x >= BX[i] && x < BX[i] + BW[i]) return i;
  return -1;
}
function press(i) {
  if (i === 0) { playing = !playing; if (playing) { stepClock = 0; trigger(step); } }
  else if (i === 1) bpm = Math.max(60, bpm - 4);
  else if (i === 2) bpm = Math.min(160, bpm + 4);
  else if (i === 3) wind = (wind + 1) % WINDS.length;
  else if (i === 4) loadPreset((preset + 1) % PRESETS.length);
  else if (i === 5) loadPreset(PRESETS.length - 1);
}
function handleTouch() {
  const now = gpu.contacts(), seen = new Set();
  for (const c of now) {
    seen.add(c.id);
    const known = touches.get(c.id);
    if (!known) {
      const hc = hitCell(c.x, c.y);
      if (hc) {
        const v = !cell[hc.l][hc.s];
        cell[hc.l][hc.s] = v;
        if (v) { beatFlash[hc.l] = 0.7; ripples.length < 28 && ripples.push({x: GX + hc.s * CW + 15, y: GY + hc.l * CH + 36, age: 0, lane: hc.l}); }
        touches.set(c.id, {paint: v, last: hc.l * STEPS + hc.s});
      } else {
        const b = hitButton(c.x, c.y);
        if (b >= 0) press(b);
        touches.set(c.id, {paint: null, last: -1});
      }
      cursorShow = 0;
    } else if (known.paint !== null) {
      const hc = hitCell(c.x, c.y);
      if (hc && hc.l * STEPS + hc.s !== known.last) { cell[hc.l][hc.s] = known.paint; known.last = hc.l * STEPS + hc.s; }
    }
  }
  for (const id of [...touches.keys()]) if (!seen.has(id)) touches.delete(id);
}
function handleKeys() {
  const keys = gpu.keys(), down = keys & ~prevKeys;
  prevKeys = keys;
  if (!down) return;
  cursorShow = 6;
  const rows = LANES + 1, cols = cursor.y === LANES ? BUTTONS.length : STEPS;
  if (down & 1) cursor.x = (cursor.x + cols - 1) % cols;
  if (down & 2) cursor.x = (cursor.x + 1) % cols;
  if (down & 4) cursor.y = (cursor.y + rows - 1) % rows;
  if (down & 8) cursor.y = (cursor.y + 1) % rows;
  const newCols = cursor.y === LANES ? BUTTONS.length : STEPS;
  if (cursor.x >= newCols) cursor.x = newCols - 1;
  if (down & 16) {
    if (cursor.y === LANES) press(cursor.x);
    else cell[cursor.y][cursor.x] = !cell[cursor.y][cursor.x];
  }
  if (down & 32) press(0);
}

// ---- drawing ------------------------------------------------------------------
function ring(cx, cy, r, color) {
  const n = 14;
  let px = cx + r, py = cy;
  for (let i = 1; i <= n; i++) {
    const a = i * 6.2831853 / n, x = Math.round(cx + Math.cos(a) * r), y = Math.round(cy + Math.sin(a) * r);
    gpu.line(px, py, x, y, color);
    px = x; py = y;
  }
}
function disc(cx, cy, r, color) {
  for (let dy = -r; dy <= r; dy += 2) {
    const w = Math.round(Math.sqrt(r * r - dy * dy));
    gpu.rect(cx - w, cy + dy, 2 * w + 1, 2, color);
  }
}
// vectorText draws on a baseline; measured on the pinned runtime the cap
// height is about 0.75 em and each glyph advances about 0.96 em.
function textWidth(s, size) { return Math.round((s.length * 0.96 - 0.2) * size); }
function text(x, top, s, size, color) { gpu.vectorText(x, top + Math.round(size * 0.75), s, size, color); }
function centerText(x, w, top, s, size, color) { text(x + Math.max(0, Math.floor((w - textWidth(s, size)) / 2)), top, s, size, color); }

function drawIsland(left) {
  // Aruba: labels beside its two lanes (top), island art below.
  // Jamaica: island art on top, labels beside its two lanes (bottom).
  const x0 = left ? 0 : 680, w = 120, pulse = island[left ? 0 : 1], lift = Math.round(pulse * 8);
  gpu.rect(x0, 50, w, 346, PAL.night);
  const artTop = left ? 214 : 54, artBottom = left ? 392 : 210;
  // sea with moving wave lines under each island
  for (let i = 0; i < 3; i++) {
    const y = artBottom - 34 + i * 12, off = Math.floor((t * 24 + i * 11) % 24);
    for (let x = x0 - 24 + off; x < x0 + w; x += 24) gpu.line(Math.max(x0, x), y, Math.min(x0 + w - 1, x + 10), y - 3, rgba(40, 160, 190, 170));
  }
  const ground = artBottom - 40;
  if (left) {
    disc(x0 + 88, artTop + 30, 14 + Math.round(pulse * 4), PAL.gold);
    gpu.rect(x0 + 8, ground - lift, w - 16, 16 + lift, PAL.sand);
    gpu.rect(x0 + 22, ground - 10 - lift, w - 44, 12, PAL.sand);
    const tx = x0 + 34, ty = ground - 10 - lift, brown = rgba(120, 80, 44, 255);
    gpu.line(tx, ty, tx + 12, ty - 44, brown); gpu.line(tx + 1, ty, tx + 13, ty - 44, brown);
    gpu.line(tx + 12, ty - 44, tx + 56, ty - 58, brown); gpu.line(tx + 12, ty - 43, tx + 56, ty - 57, brown);
    for (let i = 0; i < 6; i++) gpu.rect(tx + 12 + i * 8, ty - 64 + Math.abs(i - 2) * 2, 12, 10, PAL.green);
    centerText(x0, w, artBottom - 22, "ARUBA", 16, rgba(80, 230, 235, 255));
  } else {
    for (let i = 0; i < 44; i++) {
      const hx = x0 + 6 + Math.round(i * 2.5), u = i / 43;
      const hy = ground - lift - Math.round(48 * Math.sin(u * 3.14159) * (0.7 + 0.3 * Math.sin(u * 9)));
      gpu.rect(hx, hy, 3, ground + 6 - hy, PAL.green);
    }
    gpu.rect(x0 + 8, artTop + 4, w - 16, 8, PAL.gold);
    gpu.rect(x0 + 8, artTop + 12, w - 16, 8, PAL.green);
    gpu.rect(x0 + 8, artTop + 20, w - 16, 5, c565(10, 10, 10));
    centerText(x0, w, artBottom - 22, "JAMAICA", 14, rgba(255, 210, 40, 255));
  }
  for (const l of left ? [0, 1] : [2, 3]) {
    const y = GY + l * CH + 18, col = beatFlash[l] > 0.3 ? rgba(255, 255, 255, 255) : LANE_RGBA[l];
    centerText(x0, w, y, LANE_NAMES[l], 17, col);
  }
}

function drawGrid() {
  const on = LANE_ON();
  // island tint behind the lanes
  gpu.rect(GX - 4, GY - 4, STEPS * CW + 4, 2 * CH, PAL.turqDim);
  gpu.rect(GX - 4, GY - 4 + 2 * CH, STEPS * CW + 4, 2 * CH, PAL.greenDim);
  // playhead column
  const px = GX + step * CW;
  if (playing) gpu.rect(px - 3, GY - 4, CW - GAP + 6, LANES * CH, PAL.goldDim);
  for (let l = 0; l < LANES; l++) {
    for (let s = 0; s < STEPS; s++) {
      const x = GX + s * CW, y = GY + l * CH, active = cell[l][s];
      const beat = s % 4 === 0;
      let col = active ? on[l] : (beat ? PAL.button : PAL.cellOff);
      if (active && playing && s === step) col = PAL.white;
      const grow = active && playing && s === step ? 2 : 0;
      gpu.rect(x - grow, y - grow, CW - GAP + 2 * grow, CH - GAP + 2 * grow, col);
      if (active) gpu.rect(x + 4, y + CH - GAP - 8, CW - GAP - 8, 3, l < 2 ? PAL.sea : PAL.night);
    }
  }
  // the wave between the islands, between Aruba and Jamaica lanes
  const wy = GY + 2 * CH - 4;
  for (let x = GX; x < GX + STEPS * CW - GAP; x += 6) {
    const y = wy + Math.round(Math.sin(x / 22 + t * 3) * 2);
    gpu.rect(x, y - 1, 4, 3, PAL.turq);
  }
  // keyboard cursor
  if (cursorShow > 0 && cursor.y < LANES) {
    const x = GX + cursor.x * CW - 3, y = GY + cursor.y * CH - 3, w = CW - GAP + 6, h = CH - GAP + 6;
    gpu.rect(x, y, w, 3, PAL.red); gpu.rect(x, y + h - 3, w, 3, PAL.red);
    gpu.rect(x, y, 3, h, PAL.red); gpu.rect(x + w - 3, y, 3, h, PAL.red);
  }
}

function drawRipples(dt) {
  for (const r of ripples) {
    r.age += dt;
    const k = r.age / 0.7, rad = 6 + Math.round(k * 46), a = Math.max(0, Math.round(255 * (1 - k)));
    const base = LANE_RGBA[r.lane] & 0xffffff00;
    ring(r.x, r.y, rad, (base | a) >>> 0);
    if (k < 0.5) ring(r.x, r.y, Math.round(rad * 0.55), (base | a) >>> 0);
  }
  ripples = ripples.filter(r => r.age < 0.7);
}

function drawWords(dt) {
  for (const w of words) {
    w.age += dt;
    const left = w.lane < 2, x0 = left ? 0 : 680;
    const y = GY + w.lane * CH + 50 - Math.round(w.age * 24);
    const a = Math.max(0, Math.round(255 * (1 - w.age / 0.6)));
    centerText(x0, 120, y, LANE_WORDS[w.lane], 16, ((LANE_RGBA[w.lane] & 0xffffff00) | a) >>> 0);
  }
  words = words.filter(w => w.age < 0.6);
}

function drawHeader() {
  gpu.rect(0, 0, W, 50, PAL.bar);
  text(14, 17, "TWO ISLANDS RIDDIM", 20, rgba(255, 255, 255, 255));
  const info = bpm + " BPM";
  text(392, 18, info, 18, rgba(255, 210, 40, 255));
  text(540, 18, WINDS[wind][1], 18, rgba(80, 230, 235, 255));
  // four beat lights
  for (let i = 0; i < 4; i++) {
    const lit = playing && Math.floor(step / 4) === i;
    gpu.rect(724 + i * 18, 18, 12, 14, lit ? PAL.gold : PAL.button);
  }
}

function drawButtons() {
  gpu.rect(0, BY - 6, W, H - BY + 6, PAL.bar);
  for (let i = 0; i < BUTTONS.length; i++) {
    const sel = cursorShow > 0 && cursor.y === LANES && cursor.x === i;
    const hot = i === 0 && playing;
    gpu.rect(BX[i], BY, BW[i], BH, hot ? PAL.buttonOn : PAL.button);
    if (sel) { gpu.rect(BX[i], BY, BW[i], 4, PAL.red); gpu.rect(BX[i], BY + BH - 4, BW[i], 4, PAL.red); }
    let label = BUTTONS[i];
    if (i === 0) label = playing ? "STOP" : "PLAY";
    if (i === 4) label = PRESETS[preset][0];
    const size = label.length > 8 ? 15 : (label.length > 5 ? 19 : 22);
    const ink = hot ? rgba(4, 14, 22, 255) : rgba(255, 255, 255, 255);
    centerText(BX[i], BW[i], BY + Math.round((BH - size * 0.75) / 2), label, size, ink);
  }
}

return {
  init(g) {
    gpu = g;
    palette();
    for (let l = 0; l < LANES; l++) cell.push(new Array(STEPS).fill(false));
    loadPreset(0);
    trigger(0);
  },
  frame(g, dt, seconds) {
    if (!gpu) this.init(g);
    t = seconds;
    handleTouch();
    handleKeys();
    if (playing) {
      stepClock += dt;
      let guard = 0;
      while (stepClock >= stepLength(step) && guard++ < 8) {
        stepClock -= stepLength(step);
        step = (step + 1) % STEPS;
        trigger(step);
      }
    }
    for (let l = 0; l < LANES; l++) beatFlash[l] = Math.max(0, beatFlash[l] - dt * 4);
    island[0] = Math.max(0, island[0] - dt * 5); island[1] = Math.max(0, island[1] - dt * 5);
    if (cursorShow > 0) cursorShow -= dt;

    gpu.clear(PAL.sea);
    drawHeader();
    drawIsland(true);
    drawIsland(false);
    drawGrid();
    drawRipples(dt);
    drawWords(dt);
    drawButtons();
    lastStatus = (playing ? "PLAY " : "STOP ") + bpm + " BPM " + WINDS[wind][1] + " " + PRESETS[preset][0] + " step " + (step + 1);
  },
  status() { return lastStatus || "Tap a step to start the riddim"; }
};
})();
