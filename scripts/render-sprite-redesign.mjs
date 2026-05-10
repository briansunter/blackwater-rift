/* Author the new sprite_tiles[] front section (indices 0..51).
 * Boss tiles (60..83) are kept untouched.
 *
 * Sprite-palette discipline: color 0 transparent, color 1 light highlight,
 * color 3 black silhouette. Color 2 (dark) only as soft AA where a hard
 * staircase would otherwise read as noise on DMG.
 *
 * Engine-bound indices that MUST keep their semantics (anything else is free):
 *   0           empty placeholder
 *   1..4        player ship (16x16 in TL,TR,BL,BR order)
 *   10          needle player shot          (game-logic.c:725..)
 *   12          drill player shot           (game-logic.c:717)
 *   13          fan player shot             (game-logic.c:707..)
 *   14          mine player shot            (game-logic.c:711)
 *   15          spark player shot           (game-logic.c:713..)
 *   16          charge indicator (small) /  small hazard warn glyph
 *   17          charge indicator (full)     (main.c:1717 / charge ring full)
 *   18          enemy bullet (small)
 *   19          enemy bullet (heavy)
 *   20          hazard active
 *   22          explosion
 *   24..35      pickups (BW_PICKUP_* in enum order)
 *   40..51      enemies (BW_ENEMY_* in enum order)
 */

import { fmtTile, tileBytes } from "./sprite-author.mjs";
import fs from "node:fs";
import path from "node:path";
import zlib from "node:zlib";

const designs = [];
function add(label, rows) {
  if (rows.length !== 8 || rows.some((r) => r.length !== 8)) {
    throw new Error(`tile "${label}" must be 8x8 (got ${rows.length} rows / widths ${rows.map((r) => r.length)})`);
  }
  designs.push({ label, rows, bytes: tileBytes(rows) });
}

// ---- 0 -------------------------------------------------------------------
add("empty", [
  "........",
  "........",
  "........",
  "........",
  "........",
  "........",
  "........",
  "........",
]);

// ---- 1..4: WISP ship 16x16 ------------------------------------------------
// Top-down silhouette pointing UP. Symmetric, with bright cockpit dot,
// canard nose, swept wings, and twin thruster tongues.
const ship16 = [
  "................",
  ".......33.......",
  "......3333......",
  "......3113......",
  "......3113......",
  "......3333......",
  ".....311113.....",
  "....3133331.....",
  "...3.13311.3....",
  "..3..133331..3..",
  ".3...133331...3.",
  "3....133331....3",
  "3..3.31..13.3..3",
  "...3.31..13.3...",
  "....3.3..3.3....",
  "....1.3..3.1....",
];
// Sanitize widths to exactly 16
for (let i = 0; i < ship16.length; i++) ship16[i] = ship16[i].slice(0, 16).padEnd(16, ".");

function split16(grid16, label) {
  const tl = grid16.map((r) => r.slice(0, 8));
  const tr = grid16.map((r) => r.slice(8, 16));
  add(`${label} TL`, tl.slice(0, 8));
  add(`${label} TR`, tr.slice(0, 8));
  add(`${label} BL`, tl.slice(8, 16));
  add(`${label} BR`, tr.slice(8, 16));
}
split16(ship16, "player ship");

// ---- 5: pod drone --------------------------------------------------------
add("pod drone", [
  "........",
  "..1331..",
  ".131331.",
  ".333333.",
  ".333333.",
  ".131331.",
  "..1331..",
  "........",
]);

// ---- 6..9: small fx glyphs -----------------------------------------------
add("fx tiny ring", [
  "........",
  "........",
  "..1331..",
  ".13..31.",
  ".13..31.",
  "..1331..",
  "........",
  "........",
]);
add("fx diamond", [
  "........",
  "...33...",
  "..1331..",
  ".133331.",
  ".133331.",
  "..1331..",
  "...33...",
  "........",
]);
add("fx drop", [
  "...33...",
  "..1331..",
  ".133331.",
  "13.33.31",
  "13.33.31",
  "13.33.31",
  ".133331.",
  "..1331..",
]);
add("fx dot", [
  "........",
  "........",
  "...33...",
  "..3333..",
  "..3333..",
  "...33...",
  "........",
  "........",
]);

// ---- 10: NEEDLE player shot (vertical streak with bright tip) ------------
add("shot needle", [
  "...11...",
  "...33...",
  "...33...",
  "...33...",
  "...33...",
  "...33...",
  "...33...",
  "...33...",
]);
// ---- 11: arrow up FX -----------------------------------------------------
add("fx arrow up", [
  "...33...",
  "..3333..",
  ".333333.",
  "33.33.33",
  "...33...",
  "...33...",
  "...33...",
  "........",
]);
// ---- 12: DRILL player shot (round piercing slug, also title deco) -------
add("shot drill", [
  "...33...",
  "..3333..",
  ".311113.",
  ".311113.",
  ".311113.",
  ".311113.",
  "..3333..",
  "...33...",
]);
// ---- 13: FAN player shot (3-way spread head) -----------------------------
add("shot fan", [
  "3..33..3",
  "33.33.33",
  ".3.33.3.",
  "..3333..",
  "..3333..",
  "...33...",
  "...33...",
  "...33...",
]);
// ---- 14: MINE player shot (spiked round mine) ---------------------------
add("shot mine", [
  "...33...",
  "3..33..3",
  "33.33.33",
  ".333333.",
  ".333333.",
  "33.33.33",
  "3..33..3",
  "...33...",
]);
// ---- 15: SPARK player shot (radial plus) --------------------------------
add("shot spark", [
  "....3...",
  ".3..3..3",
  "..33333.",
  ".3.333.3",
  "33333333",
  ".3.333.3",
  "..33333.",
  "3...3..3",
]);
// ---- 16: charge / warning small ring ------------------------------------
add("charge / warn small", [
  "........",
  "...11...",
  "..3..3..",
  ".3....3.",
  ".3....3.",
  "..3..3..",
  "...11...",
  "........",
]);
// ---- 17: charge full big ring (intense, with corner sparks) ------------
add("charge full big", [
  "1..33..1",
  ".333333.",
  "33....33",
  "3......3",
  "3......3",
  "33....33",
  ".333333.",
  "1..33..1",
]);
// ---- 18: enemy shot small (2-shade for visibility) ----------------------
add("enemy shot small", [
  "........",
  "...33...",
  "..3333..",
  "..3333..",
  "..3333..",
  "..3333..",
  "...33...",
  "........",
]);
// ---- 19: enemy shot heavy (4-shade halo) --------------------------------
add("enemy shot heavy", [
  "...11...",
  ".131331.",
  "13333331",
  "33333333",
  "33333333",
  "13333331",
  ".131331.",
  "...11...",
]);
// ---- 20: hazard active (jagged danger) ---------------------------------
add("hazard active", [
  "...33...",
  "..3.3...",
  ".3...3..",
  "33...33.",
  "33...33.",
  ".3...3..",
  "..3.3...",
  "...33...",
]);
// ---- 21..23: legacy fx slots (kept harmless) ----------------------------
add("fx ring", [
  "..1331..",
  ".131331.",
  "13....31",
  "33....33",
  "33....33",
  "13....31",
  ".131331.",
  "..1331..",
]);
add("explosion sparkle", [
  "....1...",
  ".1.31.31",
  "..3..1..",
  "13....31",
  "13....31",
  "..1..3..",
  "13.13.1.",
  "...1....",
]);
add("fx blank", [
  "........",
  "........",
  "........",
  "........",
  "........",
  "........",
  "........",
  "........",
]);

// ---- 24..35: pickups -----------------------------------------------------
// 24 WEAPON_N (Needle) — capsule with vertical bar
add("pickup N", [
  "..3333..",
  ".333333.",
  "31.33.13",
  "31.33.13",
  "31.33.13",
  "31.33.13",
  ".333333.",
  "..3333..",
]);
// 25 WEAPON_F (Fan) — capsule with V
add("pickup F", [
  "..3333..",
  ".333333.",
  "313..313",
  "31.33.13",
  "31.33.13",
  "31.33.13",
  ".333333.",
  "..3333..",
]);
// 26 WEAPON_D (Drill) — capsule with circle
add("pickup D", [
  "..3333..",
  ".333333.",
  "31.33.13",
  "31.11.13",
  "31.11.13",
  "31.33.13",
  ".333333.",
  "..3333..",
]);
// 27 WEAPON_M (Mine) — capsule with diamond
add("pickup M", [
  "..3333..",
  ".333333.",
  "31.33.13",
  "31.3.313",
  "313.3.13",
  "31.33.13",
  ".333333.",
  "..3333..",
]);
// 28 WEAPON_S (Spark) — capsule with lightning bolt
add("pickup S", [
  "..3333..",
  ".333333.",
  "31..3313",
  "31.33..3",
  "31..33.3",
  "313..3.3",
  ".333333.",
  "..3333..",
]);
// 29 POWER — up arrow inside ring
add("pickup PWR", [
  "..3333..",
  ".311113.",
  "31..3..3",
  "31.333.3",
  "31.333.3",
  "31..3..3",
  ".311113.",
  "..3333..",
]);
// 30 SPEED — chevron inside ring
add("pickup SPD", [
  "..3333..",
  ".3.33.3.",
  "313..313",
  "3..33..3",
  "3..33..3",
  "313..313",
  ".3.33.3.",
  "..3333..",
]);
// 31 SCORE — coin / gem
add("pickup SCORE", [
  "..3333..",
  ".333333.",
  "31.11.13",
  "31.13.13",
  "31.31.13",
  "31.11.13",
  ".333333.",
  "..3333..",
]);
// 32 SHIELD — heater silhouette
add("pickup SHIELD", [
  "33333333",
  "31....13",
  "31.11.13",
  "31.31.13",
  "31.11.13",
  "13....31",
  ".13..31.",
  "..1331..",
]);
// 33 BOMB — round bomb with fuse
add("pickup BOMB", [
  ".....11.",
  "....11..",
  "...3....",
  "..1331..",
  ".133331.",
  "1333.331",
  ".133331.",
  "..1331..",
]);
// 34 1UP — heart
add("pickup 1UP", [
  ".33..33.",
  "3333333.",
  "33333333",
  "33333333",
  "13333331",
  ".333333.",
  "..3333..",
  "...33...",
].map((r) => r.slice(0, 8).padEnd(8, ".")));
// 35 RIFT_MEDAL — diamond medal with cross
add("pickup MEDAL", [
  "...33...",
  "..3333..",
  ".333333.",
  "33.13.33",
  "33.31.33",
  ".333333.",
  "..3333..",
  "...33...",
]);

// ---- 36..39: explosion frames -------------------------------------------
add("expl f1", [
  "........",
  "........",
  "...11...",
  "..1331..",
  "..1331..",
  "...11...",
  "........",
  "........",
]);
add("expl f2", [
  "........",
  "...11...",
  "..1331..",
  ".133331.",
  ".133331.",
  "..1331..",
  "...11...",
  "........",
]);
add("expl f3", [
  "...11...",
  "..1331..",
  ".133331.",
  "13311331",
  "13311331",
  ".133331.",
  "..1331..",
  "...11...",
]);
add("expl f4", [
  "1..11..1",
  ".131331.",
  "13....31",
  "1......1",
  "1......1",
  "13....31",
  ".131331.",
  "1..11..1",
]);

// ---- 40..51: enemies (BW_ENEMY_* enum order) ----------------------------
// 40 SKIM_DART — fast dart, points DOWN at the player
add("enemy SKIM_DART", [
  "...33...",
  "..3333..",
  "..3333..",
  ".333333.",
  ".313313.",
  "13....31",
  "1......1",
  "........",
]);
// 41 SPLIT_GULL — V-winged gull
add("enemy SPLIT_GULL", [
  "........",
  "33....33",
  "313..313",
  "1331.331",
  ".3333333",
  "..13331.",
  "...3.3..",
  "........",
].map((r) => r.slice(0, 8).padEnd(8, ".")));
// 42 MUD_CRAWLER — crab/spider with legs
add("enemy MUD_CRAWLER", [
  "...33...",
  "..3333..",
  "1.3333.1",
  "13.33.31",
  "33.33.33",
  ".333333.",
  ".3.33.3.",
  "3..33..3",
]);
// 43 REEF_TURRET — stationary cannon
add("enemy REEF_TURRET", [
  "...33...",
  "..3333..",
  "13333331",
  "33.333.3",
  "33.333.3",
  "13333331",
  "..3333..",
  "...33...",
]);
// 44 IRON_LEECH — armored worm head
add("enemy IRON_LEECH", [
  "..1331..",
  ".133331.",
  "13.33.31",
  "33.33.33",
  "33.33.33",
  "13.33.31",
  ".133331.",
  "..1331..",
]);
// 45 SHELLBACK — armored crab
add("enemy SHELLBACK", [
  "3..33..3",
  "33.33.33",
  ".333333.",
  "31.33.13",
  "31.11.13",
  ".333333.",
  ".33..33.",
  "13....31",
]);
// 46 SPORE_POD — bulb with stem
add("enemy SPORE_POD", [
  "...33...",
  "..3333..",
  ".311113.",
  "31.11.13",
  "31.11.13",
  ".311113.",
  "..3333..",
  "...33...",
]);
// 47 CHAIN_MINE — round mine with 4 spikes
add("enemy CHAIN_MINE", [
  "...33...",
  "3..33..3",
  "33.33.33",
  ".333333.",
  ".333333.",
  "33.33.33",
  "3..33..3",
  "...33...",
]);
// 48 SIGNAL_WASP — wasp with wings + stinger
add("enemy SIGNAL_WASP", [
  "11....11",
  ".3....3.",
  ".333333.",
  "33.33.33",
  "33.33.33",
  ".333333.",
  "..3333..",
  "...33...",
]);
// 49 GATE_WALKER — heavy walker
add("enemy GATE_WALKER", [
  ".333333.",
  "31333313",
  "33.33.33",
  "33.33.33",
  "33.33.33",
  "33.33.33",
  "31.33.13",
  ".3....3.",
]);
// 50 RIFT_LARVA — segmented worm
add("enemy RIFT_LARVA", [
  "...33...",
  "..3113..",
  ".311113.",
  ".311113.",
  "..3333..",
  "...33...",
  "..1..1..",
  ".1....1.",
]);
// 51 CORE_EYE — staring eye
add("enemy CORE_EYE", [
  ".333333.",
  "31....13",
  "3..11..3",
  "3.1331.3",
  "3.1331.3",
  "3..11..3",
  "31....13",
  ".333333.",
]);

// ---- 52..59: spares (keep boss tiles starting at index 60) ---------------
// These are not used by spawn calls; harmless placeholders.
for (let i = 52; i < 60; i++) {
  add(`spare ${i}`, [
    "........",
    "........",
    "........",
    "........",
    "........",
    "........",
    "........",
    "........",
  ]);
}

// ----- emit ---------------------------------------------------------------
const lines = [];
for (const tile of designs) lines.push(fmtTile(tile.rows, tile.label));
const cText = lines.join("\n");

// Also render a preview PNG so we can review without rebuilding ROM.
const palette = [
  [248, 248, 232, 255],
  [170, 178, 154, 255],
  [82, 92, 82, 255],
  [18, 20, 18, 255],
];
function decode(bytes) {
  const out = new Uint8Array(64);
  for (let y = 0; y < 8; y++) {
    const lo = bytes[y * 2];
    const hi = bytes[y * 2 + 1];
    for (let x = 0; x < 8; x++) {
      const bit = 7 - x;
      out[y * 8 + x] = ((lo >> bit) & 1) | (((hi >> bit) & 1) << 1);
    }
  }
  return out;
}
function crc32(buffer) {
  let crc = 0xffffffff;
  for (const b of buffer) crc = crcTable[(crc ^ b) & 0xff] ^ (crc >>> 8);
  return (crc ^ 0xffffffff) >>> 0;
}
const crcTable = (() => {
  const t = new Uint32Array(256);
  for (let i = 0; i < 256; i++) {
    let c = i;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    t[i] = c >>> 0;
  }
  return t;
})();
function chunk(type, data) {
  const len = Buffer.alloc(4);
  len.writeUInt32BE(data.length);
  const t = Buffer.from(type, "ascii");
  const crc = Buffer.alloc(4);
  crc.writeUInt32BE(crc32(Buffer.concat([t, data])));
  return Buffer.concat([len, t, data, crc]);
}
function writePng(file, w, h, rgba) {
  const raw = Buffer.alloc((w * 4 + 1) * h);
  for (let y = 0; y < h; y++) {
    raw[y * (w * 4 + 1)] = 0;
    rgba.copy(raw, y * (w * 4 + 1) + 1, y * w * 4, (y + 1) * w * 4);
  }
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0);
  ihdr.writeUInt32BE(h, 4);
  ihdr[8] = 8; ihdr[9] = 6;
  fs.writeFileSync(file, Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk("IHDR", ihdr),
    chunk("IDAT", zlib.deflateSync(raw, { level: 9 })),
    chunk("IEND", Buffer.alloc(0)),
  ]));
}
const cols = 13;
const scale = 6;
const cell = 8 * scale + 4;
const rows = Math.ceil(designs.length / cols);
const w = cols * cell + 1;
const h = rows * cell + 1;
const canvas = Buffer.alloc(w * h * 4);
for (let i = 0; i < w * h; i++) {
  const c = palette[0];
  canvas[i * 4] = c[0]; canvas[i * 4 + 1] = c[1]; canvas[i * 4 + 2] = c[2]; canvas[i * 4 + 3] = 255;
}
function px(x, y, c) {
  if (x < 0 || y < 0 || x >= w || y >= h) return;
  const o = (y * w + x) * 4;
  canvas[o] = c[0]; canvas[o + 1] = c[1]; canvas[o + 2] = c[2]; canvas[o + 3] = 255;
}
for (let i = 0; i < designs.length; i++) {
  const cx = (i % cols) * cell + 2;
  const cy = Math.floor(i / cols) * cell + 2;
  const grid = decode(designs[i].bytes);
  for (let y = 0; y < 8; y++) {
    for (let x = 0; x < 8; x++) {
      const c = palette[grid[y * 8 + x]];
      for (let py = 0; py < scale; py++) {
        for (let px2 = 0; px2 < scale; px2++) {
          px(cx + x * scale + px2, cy + y * scale + py, c);
        }
      }
    }
  }
}
const outDir = path.join(process.cwd(), "artifacts", "art");
fs.mkdirSync(outDir, { recursive: true });
const previewFile = path.join(outDir, "sprite-redesign-preview.png");
writePng(previewFile, w, h, canvas);

// Also render the 16x16 player ship assembled, at large scale.
{
  const sScale = 12;
  const sw = 16 * sScale;
  const sh = 16 * sScale;
  const sCanvas = Buffer.alloc(sw * sh * 4);
  for (let i = 0; i < sw * sh; i++) {
    const c = palette[0];
    sCanvas[i * 4] = c[0]; sCanvas[i * 4 + 1] = c[1]; sCanvas[i * 4 + 2] = c[2]; sCanvas[i * 4 + 3] = 255;
  }
  function px2(x, y, c) {
    if (x < 0 || y < 0 || x >= sw || y >= sh) return;
    const o = (y * sw + x) * 4;
    sCanvas[o] = c[0]; sCanvas[o + 1] = c[1]; sCanvas[o + 2] = c[2]; sCanvas[o + 3] = 255;
  }
  // Tiles are in designs[1..4] in TL,TR,BL,BR order
  const order = [[1, 0, 0], [2, 8, 0], [3, 0, 8], [4, 8, 8]];
  for (const [idx, ox, oy] of order) {
    const grid = decode(designs[idx].bytes);
    for (let y = 0; y < 8; y++) {
      for (let x = 0; x < 8; x++) {
        const c = palette[grid[y * 8 + x]];
        for (let py = 0; py < sScale; py++) {
          for (let px3 = 0; px3 < sScale; px3++) {
            px2((ox + x) * sScale + px3, (oy + y) * sScale + py, c);
          }
        }
      }
    }
  }
  writePng(path.join(outDir, "sprite-ship-preview.png"), sw, sh, sCanvas);
}

console.log(`/* generated by scripts/render-sprite-redesign.mjs */`);
console.log(cText);
console.log(`// preview: ${path.relative(process.cwd(), previewFile)}`);
console.log(`// ${designs.length} tiles emitted (indices 0..${designs.length - 1})`);
