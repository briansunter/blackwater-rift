// Headless end-to-end play harness for the real ROM.
//
// Boots test-artifacts/blackwater-rift-debug.gb in the gameboy-emulator npm
// package (the same emulator the web shell uses) with minimal DOM polyfills,
// drives the joypad, and reads bw_game fields straight out of WRAM using the
// linker map. Useful for long-session regression runs: stage progression,
// boss spawns, crashes (unknown opcodes throw), and stalls show up here that
// unit tests cannot see.
//
// Run with: make test-e2e
import assert from "node:assert/strict";
import fs from "node:fs";
import { test } from "node:test";

import { parseGameOffsets } from "./bw-game-offsets.mjs";

const ROM_PATH = new URL("../../test-artifacts/blackwater-rift-debug.gb", import.meta.url);
const MAP_PATH = new URL("../../test-artifacts/blackwater-rift-debug.map", import.meta.url);
const HEADER_PATH = new URL("../../src-rom/game-logic.h", import.meta.url);

/* ------------------------------------------------------------------ */
/* Emulator bootstrap (browser polyfills)                              */
/* ------------------------------------------------------------------ */

const frameCallbacks = [];
let simulatedNow = 0;

globalThis.self = globalThis;
globalThis.window = globalThis;
globalThis.ImageData = class ImageDataPolyfill {
  constructor(width, height, data) {
    this.width = width;
    this.height = height;
    this.data = data ?? new Uint8ClampedArray(width * height * 4);
  }
};
globalThis.AudioContext = class {
  constructor() {
    this.sampleRate = 44100;
    this.destination = {};
    this.audioWorklet = { addModule: async () => {} };
  }
  suspend() {}
  resume() {}
};
globalThis.AudioWorkletNode = class {
  connect() {}
};
globalThis.Blob = globalThis.Blob ?? class {};
globalThis.URL.createObjectURL = () => "blob:stub";
globalThis.requestAnimationFrame = (callback) => {
  frameCallbacks.push(callback);
  return frameCallbacks.length;
};
globalThis.cancelAnimationFrame = () => {};
globalThis.document = {
  addEventListener() {},
  removeEventListener() {}
};
Object.defineProperty(globalThis, "navigator", {
  value: { getGamepads: () => [] },
  configurable: true
});

const { default: emulatorModule } = await import("gameboy-emulator");
const Gameboy = emulatorModule?.Gameboy ?? emulatorModule;

/* ------------------------------------------------------------------ */
/* Map + bw_game access                                                */
/* ------------------------------------------------------------------ */

function symbolAddress(mapSource, symbol) {
  const match = mapSource.match(new RegExp(`([0-9A-F]{8})\\s+${symbol}\\b`));
  assert.ok(match, `symbol ${symbol} should exist in the linker map`);
  return Number.parseInt(match[1], 16);
}

/* Field offsets inside BWGame come from the header so adding a field cannot
 * silently break the harness. Validated at boot against known initial values. */
const parsedOffsets = parseGameOffsets(HEADER_PATH);
const OFF = {};
for (const [name, value] of Object.entries(parsedOffsets)) {
  OFF[name.replace(/_([a-z])/g, (_all, letter) => letter.toUpperCase())] = value;
}
assert.equal(OFF.scene, 0, "scene should be the first BWGame field");
assert.equal(OFF.stage, 12, "struct layout sanity check");

const SCENES = ["SPLASH", "TITLE", "STAGE_INTRO", "PLAY", "PAUSE", "STAGE_CLEAR", "PASSWORD", "STAGE_SELECT", "OPTIONS", "GAME_OVER", "ENDING"];

class Harness {
  constructor(mapSource) {
    this.gameboyBase = symbolAddress(mapSource, "_bw_game");
    this.gameboy = new Gameboy();
    const rom = fs.readFileSync(ROM_PATH);
    this.gameboy.loadGame(new Uint8Array(rom).buffer);
    this.gameboy.onFrameFinished(() => {});
    this.gameboy.run();
    this.frame = 0;
  }

  step(count = 1) {
    for (let i = 0; i < count; i++) {
      const callback = frameCallbacks.shift();
      if (!callback) throw new Error("emulator stopped scheduling frames");
      simulatedNow += 1000 / 60;
      callback(simulatedNow);
      this.frame++;
    }
  }

  read(offset) {
    return this.gameboy.memory.readByte(this.gameboyBase + offset);
  }

  read16(offset) {
    return this.read(offset) | (this.read(offset + 1) << 8);
  }

  read32(offset) {
    return (this.read(offset) | (this.read(offset + 1) << 8) | (this.read(offset + 2) << 16) | (this.read(offset + 3) << 24)) >>> 0;
  }

  write(offset, value) {
    this.gameboy.memory.writeByte(this.gameboyBase + offset, value & 0xff);
  }

  write16(offset, value) {
    this.write(offset, value & 0xff);
    this.write(offset + 1, (value >> 8) & 0xff);
  }

  scene() {
    return this.read(OFF.scene);
  }

  setButton(name, pressed) {
    this.gameboy.input[name] = pressed;
  }

  releaseAll() {
    for (const name of ["isPressingUp", "isPressingDown", "isPressingLeft", "isPressingRight", "isPressingA", "isPressingB", "isPressingStart", "isPressingSelect"]) {
      this.setButton(name, false);
    }
  }

  snap() {
    return {
      frame: this.frame,
      scene: SCENES[this.scene()] ?? this.scene(),
      stage: this.read(OFF.stage),
      lives: this.read(OFF.lives),
      scrollY: this.read16(OFF.scrollY),
      stageTimer: this.read16(OFF.stageTimer),
      bossSpawned: this.read(OFF.bossSpawned),
      bossPhase: this.read(OFF.bossPhase),
      bossGuard: this.read(OFF.bossGuard),
      weapon: this.read(OFF.weapon),
      weaponPower: this.read(OFF.weaponPower),
      bossHp: this.read16(OFF.bossHp),
      bossTimer: this.read16(OFF.bossTimer),
      score: this.read32(OFF.score)
    };
  }
}

/* ------------------------------------------------------------------ */

test("cartridge startup fits in mapped ROM", () => {
  // GBDK can successfully link a flat code image past $7fff.
  // Above that address the CPU fetches VRAM instead of the startup code.
  const map = fs.readFileSync(MAP_PATH, "utf8");
  const section = map.match(/^_GSFINAL\s+([0-9A-F]+)\s+([0-9A-F]+)/m);
  assert.ok(section, "startup section should be present");
  assert.ok(parseInt(section[1], 16) + parseInt(section[2], 16) <= 0x8000,
    "flat ROM code and its startup sections must end before VRAM");
});

test("ROM boots, reaches play, and clears stages without stalls or crashes", { timeout: 600000 }, () => {
  assert.ok(fs.existsSync(ROM_PATH), "debug ROM should be built (make debug-rom)");
  const harness = new Harness(fs.readFileSync(MAP_PATH, "utf8"));

  /* Validate struct offsets against the values bw_init/main write at boot.
   * The tile loader runs before main sets up game state, so wait for it. */
  harness.step(2);
  let bootGuard = 0;
  while (harness.read(OFF.splashTimer) === 0 && bootGuard < 600) {
    harness.step(1);
    bootGuard++;
  }
  assert.ok(bootGuard < 600, "main should initialize game state");
  assert.equal(harness.scene(), 0, "game should boot on the splash scene");
  assert.equal(harness.read(OFF.splashTimer) > 0, true, "splash timer should be running");
  assert.equal(harness.read(OFF.difficulty), 1, "default difficulty should be PILOT");
  assert.equal(harness.read(OFF.lives), 3, "PILOT should start with 3 lives");
  assert.equal(harness.read(OFF.weaponPower), 1, "weapon power should start at 1");

  /* Splash -> title. */
  let guard = 0;
  while (harness.scene() !== 1 && guard < 600) {
    harness.step(1);
    guard++;
  }
  assert.equal(harness.scene(), 1, "should reach the title scene after the splash");

  /* Start the main mission (default menu choice is GAME). */
  harness.setButton("isPressingStart", true);
  harness.step(3);
  harness.releaseAll();
  harness.step(2);
  assert.equal(harness.scene(), 2, "Start on GAME should enter the stage intro");

  const visitedStages = new Set();
  const stalledFrames = [];
  let lastStageTimer = -1;
  let lastStage = -1;
  let lastScene = -1;
  let lastSceneFrame = 0;
  let maxFrameInStage = 0;
  let finished = false;

  /* Sweep the full width along the bottom lane so shots cross the boss core,
   * tapping A for a fresh volley. Invulnerability keeps the run alive so it
   * can reach every stage and boss. */
  for (let i = 0; i < 90000 && !finished; i++) {
    harness.setButton("isPressingA", i % 8 < 2);
    const sweepingRight = Math.floor(i / 50) % 2 === 0;
    harness.setButton("isPressingRight", sweepingRight);
    harness.setButton("isPressingLeft", !sweepingRight);
    harness.setButton("isPressingUp", false);
    harness.setButton("isPressingDown", true);
    /* Keep the pilot alive and on the needle so the run reliably reaches every
     * stage and boss; weapon-specific behavior is covered by the C tests. */
    harness.write(OFF.invulnTimer, 200);
    harness.write(OFF.lives, 9);
    harness.write(OFF.weapon, 0);
    harness.write(OFF.weaponPower, 3);
    harness.step(1);

    const scene = harness.scene();
    if (scene !== lastScene) {
      if (process.env.BW_E2E_VERBOSE) {
        console.log(`frame ${i}: scene ${SCENES[lastScene] ?? lastScene} -> ${SCENES[scene] ?? scene}`, JSON.stringify(harness.snap()));
      }
      if (scene === 3) {
        lastStageTimer = -1;
        lastStage = harness.read(OFF.stage);
        maxFrameInStage = 0;
        visitedStages.add(lastStage);
      }
      lastScene = scene;
      lastSceneFrame = i;
    }
    if (scene === 10) finished = true; /* ENDING */

    if (scene === 3) {
      const timer = harness.read16(OFF.stageTimer);
      const stage = harness.read(OFF.stage);
      if (process.env.BW_E2E_VERBOSE && stage === 5 && maxFrameInStage % 1000 === 0) {
        console.log(`  stage5 t=${timer} hp=${harness.read16(OFF.bossHp)} phase=${harness.read(OFF.bossPhase)} scroll=${harness.read16(OFF.scrollY)} boss=${harness.read(OFF.bossSpawned)}`);
      }
      maxFrameInStage++;
      if (timer === lastStageTimer && harness.read(OFF.bossSpawned) === 0) {
        /* No world progress and no boss: count as a stall. */
        stalledFrames.push({ frame: i, stage, timer, maxFrameInStage });
        if (stalledFrames.length > 600) break;
      } else if (timer !== lastStageTimer) {
        stalledFrames.length = 0;
      }
      lastStageTimer = timer;
      const frameLimit = harness.read(OFF.bossSpawned) ? 12000 : 6000;
      assert.ok(maxFrameInStage < frameLimit, `stage ${stage} stalled for ${maxFrameInStage} frames (timer ${timer}, bossSpawned ${harness.read(OFF.bossSpawned)})`);
    }
  }

  assert.deepEqual([...visitedStages], [0, 1, 2, 3, 4, 5], "mission should visit all six stages in order");
  assert.ok(finished, `run should reach the ending; last scene ${SCENES[harness.scene()]}`);
});
