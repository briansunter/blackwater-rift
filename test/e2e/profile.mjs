// Cycle profiler: instruction-steps the real ROM and reports how many CPU
// cycles the game's main loop burns per frame, plus a few named functions.
// Frame budget on Game Boy is 70224 cycles. Scenarios warp WRAM directly so
// the same initialized ship can be sampled in each scenario.
//
//   make debug-rom
//   PROFILE_SCENARIO=play|boss|escape|full node test/e2e/profile.mjs
import fs from "node:fs";
import { parseGameOffsets } from "./bw-game-offsets.mjs";

globalThis.self = globalThis;
globalThis.window = globalThis;
globalThis.ImageData = class { constructor(w, h, d) { this.width = w; this.height = h; this.data = d ?? new Uint8ClampedArray(w * h * 4); } };
globalThis.AudioContext = class { constructor() { this.sampleRate = 44100; this.destination = {}; this.audioWorklet = { addModule: async () => {} }; } suspend() {} resume() {} };
globalThis.AudioWorkletNode = class { connect() {} };
globalThis.Blob = globalThis.Blob ?? class {};
globalThis.URL.createObjectURL = () => "blob:stub";
globalThis.requestAnimationFrame = () => {};
globalThis.cancelAnimationFrame = () => {};
globalThis.document = { addEventListener() {}, removeEventListener() {}, visibilityState: "visible" };
Object.defineProperty(globalThis, "navigator", { value: { getGamepads: () => [] }, configurable: true });

const { default: emulatorModule } = await import("gameboy-emulator");
const Gameboy = emulatorModule?.Gameboy ?? emulatorModule;

const map = fs.readFileSync(new URL("../../test-artifacts/blackwater-rift-debug.map", import.meta.url), "utf8");
function sym(name) {
  const m = map.match(new RegExp(`([0-9A-F]{8})\\s+${name}\\b`));
  if (!m) throw new Error(`missing symbol ${name}`);
  return Number.parseInt(m[1], 16);
}
function allSym(name) {
  const found = [];
  const re = new RegExp(`([0-9A-F]{8})\\s+${name}\\b`, "g");
  let m;
  while ((m = re.exec(map))) found.push(Number.parseInt(m[1], 16));
  return found;
}
const rom = fs.readFileSync(new URL("../../test-artifacts/blackwater-rift-debug.gb", import.meta.url));
const gameboy = new Gameboy();
gameboy.loadGame(new Uint8Array(rom).buffer);
const cpu = gameboy.cpu;
const gpu = gameboy.gpu;
const apu = gameboy.apu;

const ADDR = { bwUpdate: sym("_bw_updat"), collect: sym("_bw_colle"), bwGame: sym("_bw_game"), vsync: sym("_vsync") };
const buildAddrs = allSym("_bw_build");
const parsedOffsets = parseGameOffsets(new URL("../../src-rom/game-logic.h", import.meta.url));
const OFF = {};
for (const [name, value] of Object.entries(parsedOffsets)) {
  OFF[name.replace(/_([a-z])/g, (_all, letter) => letter.toUpperCase())] = value;
}

const SCENARIO = process.env.PROFILE_SCENARIO ?? "play";
const WARMUP = Number(process.env.PROFILE_WARMUP ?? 60);
const TARGET = Number(process.env.PROFILE_FRAMES ?? 240);

function read(off) { return gameboy.memory.readByte(ADDR.bwGame + off); }
function write(off, v) { gameboy.memory.writeByte(ADDR.bwGame + off, v & 0xff); }
function write16(off, v) { write(off, v & 0xff); write(off + 1, (v >> 8) & 0xff); }
function readWordAt(addr) { return gameboy.memory.readByte(addr) | (gameboy.memory.readByte(addr + 1) << 8); }

function warp() {
  write(OFF.invulnTimer, 200);
  write(OFF.lives, 5);
  gameboy.input.isPressingA = true;
  if (SCENARIO === "play" || SCENARIO === "full") {
    write(OFF.scene, 3); write(OFF.stage, 1); write16(OFF.stageTimer, 600); write16(OFF.nextWave, 600); write16(OFF.scrollY, 936); write(OFF.midbossSpawned, 1);
  } else if (SCENARIO === "boss") {
    write(OFF.scene, 3); write(OFF.stage, 3); write16(OFF.stageTimer, 1219); write16(OFF.nextWave, 1300); write16(OFF.scrollY, 480); write(OFF.midbossSpawned, 1);
  } else if (SCENARIO === "escape") {
    write(OFF.scene, 3); write(OFF.stage, 5); write16(OFF.stageTimer, 1219); write16(OFF.nextWave, 1300); write16(OFF.scrollY, 1000); write(OFF.midbossSpawned, 1);
  }
}

let cycles = 0;
let bootCycles = 0;
const collect = { count: 0, total: 0, max: 0 };
let collectReturn = 0;
let collecting = false;
let collectStart = 0;
const buildStats = buildAddrs.map((addr) => ({ addr, count: 0, total: 0, max: 0, start: 0, ret: 0, active: false }));
let frames = 0;
let warped = false;

/* Main-loop state machine:
 *   bw_update call -> (return) -> vsync call -> (return) -> render/music ->
 *   next bw_update call. Active work excludes the vsync wait. */
const STATE = { UPDATE: 0, UPDATE_EXIT: 1, VSYNC: 2, VSYNC_EXIT: 3, RENDER: 4 };
let state = STATE.UPDATE;
let updateReturn = 0;
let vsyncReturn = 0;
let segmentStart = 0;
let updateCycles = 0;
let activeSum = 0;
let activeMax = 0;
let updateSum = 0;
let updateMax = 0;
const activeSamples = [];

const cycleLimit = (600 + TARGET * 16) * 70224;
while (frames < TARGET) {
  if (cycles > cycleLimit) throw new Error(`ROM stalled before profile frame ${frames} in scene ${read(OFF.scene)}`);
  const pc = cpu.registers.programCounter.value;

  if (state === STATE.UPDATE) {
    if (pc === ADDR.bwUpdate) {
      if (!warped) {
        // Start through the menu so stage initialization allocates the Wisp.
        // Changing only the scene at boot profiles a world with no player.
        gameboy.input.isPressingStart = read(OFF.scene) === 1;
        if (read(OFF.scene) === 2) {
          bootCycles = cycles;
          warp();
          warped = true;
        }
      }
      updateReturn = readWordAt(cpu.registers.stackPointer.value);
      segmentStart = cycles;
      if (warped) state = STATE.UPDATE_EXIT;
    }
  } else if (state === STATE.UPDATE_EXIT) {
    if (pc === updateReturn) {
      updateCycles = cycles - segmentStart;
      state = STATE.VSYNC;
    }
  } else if (state === STATE.VSYNC) {
    if (pc === ADDR.vsync) {
      vsyncReturn = readWordAt(cpu.registers.stackPointer.value);
      state = STATE.VSYNC_EXIT;
    }
  } else if (state === STATE.VSYNC_EXIT) {
    if (pc === vsyncReturn) {
      segmentStart = cycles;
      state = STATE.RENDER;
    }
  } else if (state === STATE.RENDER) {
    if (pc === ADDR.bwUpdate) {
      gameboy.input.isPressingA = (frames % 12) < 2;
      gameboy.input.isPressingRight = Math.floor(frames / 36) % 2 === 0;
      gameboy.input.isPressingLeft = !gameboy.input.isPressingRight;
      if (SCENARIO === "escape" && read(OFF.bossSpawned)) write16(OFF.bossHp, 1);
      const active = updateCycles + (cycles - segmentStart);
      if (frames >= WARMUP) {
        activeSum += active;
        if (active > activeMax) activeMax = active;
        activeSamples.push(active);
        updateSum += updateCycles;
        if (updateCycles > updateMax) updateMax = updateCycles;
      }
      if (SCENARIO === "full") write(OFF.terrainPatchFull, 1);
      frames++;
      updateReturn = readWordAt(cpu.registers.stackPointer.value);
      segmentStart = cycles;
      state = STATE.UPDATE_EXIT;
    }
  }

  if (!collecting && pc === ADDR.collect) {
    collecting = true;
    collectStart = cycles;
    collectReturn = readWordAt(cpu.registers.stackPointer.value);
  } else if (collecting && pc === collectReturn) {
    collecting = false;
    const duration = cycles - collectStart;
    collect.count++;
    collect.total += duration;
    if (duration > collect.max) collect.max = duration;
  }
  for (const stat of buildStats) {
    if (!stat.active && pc === stat.addr) {
      stat.active = true;
      stat.start = cycles;
      stat.ret = readWordAt(cpu.registers.stackPointer.value);
    } else if (stat.active && pc === stat.ret) {
      stat.active = false;
      const duration = cycles - stat.start;
      stat.count++;
      stat.total += duration;
      if (duration > stat.max) stat.max = duration;
    }
  }

  const c = cpu.tick();
  gpu.tick(c);
  apu.tick(c);
  cycles += c;
}

const budget = 70224;
const measured = Math.max(1, frames - WARMUP);
activeSamples.sort((a, b) => a - b);
console.log(`scenario ${SCENARIO}: ${frames} frames (${measured} measured), budget ${budget} cycles/frame`);
console.log(`active work: avg ${Math.round(activeSum / measured)} p90 ${activeSamples[Math.floor(measured * 0.9)] ?? 0} max ${activeMax}`);
console.log(`  bw_update: avg ${Math.round(updateSum / measured)} max ${updateMax}`);
console.log(`  scene state: scene=${read(OFF.scene)} stage=${read(OFF.stage)} timer=${read(OFF.stageTimer) | (read(OFF.stageTimer + 1) << 8)} boss=${read(OFF.bossSpawned)} phase=${read(OFF.bossPhase)} hp=${read(OFF.bossHp) | (read(OFF.bossHp + 1) << 8)} scroll=${read(OFF.scrollY) | (read(OFF.scrollY + 1) << 8)}`);
console.log(`bw_collect_sprites: count ${collect.count} avg ${collect.count ? Math.round(collect.total / collect.count) : 0} max ${collect.max}`);
for (const stat of buildStats) {
  console.log(`build fn @0x${stat.addr.toString(16)}: count ${stat.count} avg ${stat.count ? Math.round(stat.total / stat.count) : 0} max ${stat.max}`);
}
const measuredCycles = cycles - bootCycles;
const fps = frames / (measuredCycles / 4194304);
console.log(`wall-equivalent: ${fps.toFixed(1)} fps (${Math.round(measuredCycles / frames)} cycles per loop iteration)`);
process.exit(0);
