// Boots the debug ROM, warps to a scenario, steps frames, and writes the
// emulator's framebuffer to a PNG so renderer changes can be eyeballed.
//
//   make debug-rom
//   node test/e2e/screenshot.mjs play 900 test-artifacts/shot.png
import fs from "node:fs";
import zlib from "node:zlib";

import { parseGameOffsets } from "./bw-game-offsets.mjs";

globalThis.self = globalThis;
globalThis.window = globalThis;
globalThis.ImageData = class { constructor(w, h, d) { this.width = w; this.height = h; this.data = d ?? new Uint8ClampedArray(w * h * 4); } };
globalThis.AudioContext = class { constructor() { this.sampleRate = 44100; this.destination = {}; this.audioWorklet = { addModule: async () => {} }; } suspend() {} resume() {} };
globalThis.AudioWorkletNode = class { connect() {} };
globalThis.Blob = globalThis.Blob ?? class {};
globalThis.URL.createObjectURL = () => "blob:stub";
const frameCallbacks = [];
let simulatedNow = 0;
globalThis.requestAnimationFrame = (cb) => { frameCallbacks.push(cb); return frameCallbacks.length; };
globalThis.cancelAnimationFrame = () => {};
globalThis.document = { addEventListener() {}, removeEventListener() {}, visibilityState: "visible" };
Object.defineProperty(globalThis, "navigator", { value: { getGamepads: () => [] }, configurable: true });

const { default: emulatorModule } = await import("gameboy-emulator");
const Gameboy = emulatorModule?.Gameboy ?? emulatorModule;

const map = fs.readFileSync(new URL("../../test-artifacts/blackwater-rift-debug.map", import.meta.url), "utf8");
const bwGame = Number.parseInt(map.match(/([0-9A-F]{8})\s+_bw_game\b/)[1], 16);
const parsedOffsets = parseGameOffsets(new URL("../../src-rom/game-logic.h", import.meta.url));
const OFF = {};
for (const [name, value] of Object.entries(parsedOffsets)) {
  OFF[name.replace(/_([a-z])/g, (_all, letter) => letter.toUpperCase())] = value;
}

const scenario = process.argv[2] ?? "play";
const frames = Number(process.argv[3] ?? 600);
const outPath = process.argv[4] ?? "test-artifacts/shot.png";

const rom = fs.readFileSync(new URL("../../test-artifacts/blackwater-rift-debug.gb", import.meta.url));
const gameboy = new Gameboy();
gameboy.loadGame(new Uint8Array(rom).buffer);
gameboy.onFrameFinished(() => {});
gameboy.run();

function read(off) { return gameboy.memory.readByte(bwGame + off); }
function write(off, v) { gameboy.memory.writeByte(bwGame + off, v & 0xff); }
function write16(off, v) { write(off, v & 0xff); write(off + 1, (v >> 8) & 0xff); }

let booted = false;
for (let i = 0; i < frames; i++) {
  if (!booted && read(OFF.splashTimer) > 0) {
    /* Hand-warp into the play scene once main() has initialized (splash
     * timer is running). */
    booted = true;
    /* The splash scene inverts BGP; a normal title render would restore it. */
    gameboy.memory.writeByte(0xff47, 0xe4);
    write(OFF.invulnTimer, 200);
    write(OFF.lives, 5);
    write(OFF.weapon, 0);
    write(OFF.weaponPower, 3);
    if (scenario === "live") {
      /* Fall through the real boot: splash, then start the mission. */
    } else if (scenario === "play" || scenario === "open") {
      write(OFF.scene, 3); write(OFF.stage, 1); write16(OFF.stageTimer, 600); write16(OFF.nextWave, 600); write16(OFF.scrollY, 936); write(OFF.midbossSpawned, 1);
    } else if (scenario === "boss") {
      write(OFF.scene, 3); write(OFF.stage, 3); write16(OFF.stageTimer, 1219); write16(OFF.nextWave, 1300); write16(OFF.scrollY, 480); write(OFF.midbossSpawned, 1);
    } else if (scenario === "escape") {
      write(OFF.scene, 3); write(OFF.stage, 5); write16(OFF.stageTimer, 1219); write16(OFF.nextWave, 1300); write16(OFF.scrollY, 1100); write(OFF.midbossSpawned, 1); write16(OFF.bossHp, 1);
    } else if (scenario === "pause" || scenario === "pause-resume") {
      write(OFF.scene, 3); write(OFF.stage, 1); write16(OFF.stageTimer, 600); write16(OFF.nextWave, 600); write16(OFF.scrollY, 936); write(OFF.midbossSpawned, 1);
    }
  }
  if (scenario === "live") {
    if (read(OFF.scene) === 0 && i > 30) gameboy.input.isPressingStart = true;
    else if (read(OFF.scene) === 1) gameboy.input.isPressingStart = (i % 8) < 3;
    else gameboy.input.isPressingStart = false;
    gameboy.input.isPressingA = read(OFF.scene) === 3 && (i % 8) < 2;
    gameboy.input.isPressingRight = (Math.floor(i / 40) % 2) === 0;
    gameboy.input.isPressingLeft = !gameboy.input.isPressingRight;
  } else {
    gameboy.input.isPressingA = (i % 8) < 2;
    gameboy.input.isPressingRight = (Math.floor(i / 60) % 2) === 0;
    gameboy.input.isPressingLeft = !gameboy.input.isPressingRight;
    gameboy.input.isPressingDown = true;
  }
  if (scenario === "escape" && booted && read(OFF.bossSpawned)) write16(OFF.bossHp, 1);
  if (scenario === "pause" && booted && i === frames - 40) gameboy.input.isPressingStart = true;
  else if (scenario === "pause" && booted && i === frames - 30) gameboy.input.isPressingStart = false;
  else if (scenario === "pause-resume" && booted && i === frames - 160) gameboy.input.isPressingStart = true;
  else if (scenario === "pause-resume" && booted && i === frames - 150) gameboy.input.isPressingStart = false;
  else if (scenario === "pause-resume" && booted && i === frames - 80) gameboy.input.isPressingStart = true;
  else if (scenario === "pause-resume" && booted && i === frames - 70) gameboy.input.isPressingStart = false;
  const cb = frameCallbacks.shift();
  simulatedNow += 1000 / 60;
  cb(simulatedNow);
}

/* PNG encode (same approach as scripts/render-art.mjs). */
function crc32(buffer) {
  let crc = 0xffffffff;
  for (const byte of buffer) crc = crcTable[(crc ^ byte) & 0xff] ^ (crc >>> 8);
  return (crc ^ 0xffffffff) >>> 0;
}
const crcTable = (() => {
  const table = new Uint32Array(256);
  for (let i = 0; i < table.length; i++) {
    let c = i;
    for (let k = 0; k < 8; k++) c = (c & 1) ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    table[i] = c >>> 0;
  }
  return table;
})();
function pngChunk(type, data) {
  const typeBuffer = Buffer.from(type, "ascii");
  const length = Buffer.alloc(4);
  length.writeUInt32BE(data.length);
  const checksum = Buffer.alloc(4);
  checksum.writeUInt32BE(crc32(Buffer.concat([typeBuffer, data])));
  return Buffer.concat([length, typeBuffer, data, checksum]);
}
function writePng(filename, width, height, rgba) {
  const raw = Buffer.alloc((width * 4 + 1) * height);
  for (let y = 0; y < height; y++) {
    const row = y * (width * 4 + 1);
    raw[row] = 0;
    rgba.copy(raw, row + 1, y * width * 4, (y + 1) * width * 4);
  }
  const header = Buffer.alloc(13);
  header.writeUInt32BE(width, 0);
  header.writeUInt32BE(height, 4);
  header[8] = 8;
  header[9] = 6;
  const png = Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    pngChunk("IHDR", header),
    pngChunk("IDAT", zlib.deflateSync(raw, { level: 9 })),
    pngChunk("IEND", Buffer.alloc(0))
  ]);
  fs.writeFileSync(filename, png);
}

const screen = gameboy.gpu.screen;
const width = screen.width;
const height = screen.height;
const scale = 3;
const out = Buffer.alloc(width * scale * height * scale * 4);
const palette = [[248, 248, 240], [184, 184, 176], [104, 104, 96], [24, 24, 22]];
for (let y = 0; y < height * scale; y++) {
  for (let x = 0; x < width * scale; x++) {
    const source = (Math.floor(y / scale) * width + Math.floor(x / scale)) * 4;
    const r = screen.data[source];
    const g = screen.data[source + 1];
    const b = screen.data[source + 2];
    const luma = (r * 77 + g * 150 + b * 29) >> 8;
    const shade = luma > 218 ? 0 : luma > 146 ? 1 : luma > 72 ? 2 : 3;
    const color = palette[shade];
    const dest = (y * width * scale + x) * 4;
    out[dest] = color[0];
    out[dest + 1] = color[1];
    out[dest + 2] = color[2];
    out[dest + 3] = 255;
  }
}
writePng(outPath, width * scale, height * scale, out);
console.log(`wrote ${outPath} scenario=${scenario} scene=${read(OFF.scene)} stage=${read(OFF.stage)} scroll=${read(OFF.scrollY) | (read(OFF.scrollY + 1) << 8)}`);
process.exit(0);
