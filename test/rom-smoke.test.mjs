import assert from "node:assert/strict";
import fs from "node:fs";
import { test } from "node:test";

const romPath = new URL("../dist/blackwater-rift.gb", import.meta.url);
const webRomPath = new URL("../public/roms/blackwater-rift.gb", import.meta.url);
const logicPath = new URL("../src-rom/game-logic.c", import.meta.url);
const headerPath = new URL("../src-rom/game-logic.h", import.meta.url);
const mainPath = new URL("../src-rom/main.c", import.meta.url);
const assetsPath = new URL("../src-rom/assets.c", import.meta.url);
const passwordPath = new URL("../src-rom/password.c", import.meta.url);
const specPath = new URL("../specification.md", import.meta.url);
const makefilePath = new URL("../Makefile", import.meta.url);

/* Returns the raw bytes for a tile (8 bytes for TILE8 / 16 bytes for TILE2),
 * tagged so silhouette tests can fold the two bitplanes correctly. */
function parseTileRows(source, symbol) {
  const escaped = symbol.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
  const match = source.match(new RegExp(`const\\s+uint8_t\\s+${escaped}\\[\\]\\s*=\\s*\\{([\\s\\S]*?)\\n\\};`));
  assert.ok(match, `${symbol} should be declared`);
  return [...match[1].matchAll(/TILE(8|2)\(([^)]*)\)/g)].map((tile) => {
    const bytes = tile[2].split(",").map((value) => Number.parseInt(value.trim(), 16));
    bytes.encoding = tile[1] === "8" ? "8" : "2";
    return bytes;
  });
}

/* Count silhouette pixels (any pixel where the color index is non-zero).
 * For TILE8 the byte IS the silhouette. For TILE2 the silhouette per row is
 * `p0 | p1` (any pixel that isn't background). Keeps the test meaningful
 * regardless of whether a sprite uses 1-bit or 4-shade encoding. */
function activePixelCount(rows) {
  const silhouetteRows = [];
  if (rows.encoding === "2") {
    for (let i = 0; i < rows.length; i += 2) silhouetteRows.push((rows[i] | rows[i + 1]) & 0xff);
  } else {
    silhouetteRows.push(...rows);
  }
  return silhouetteRows.reduce((total, row) => {
    let value = row;
    while (value) {
      total += value & 1;
      value >>= 1;
    }
    return total;
  }, 0);
}

function parseMusicRows(source) {
  const match = source.match(/const\s+uint16_t\s+music_notes\[11\]\[8\]\s*=\s*\{([\s\S]*?)\n\};/);
  assert.ok(match, "music_notes should be declared");
  return [...match[1].matchAll(/\{([^{}]+)\}/g)].map((row) =>
    row[1].split(",").map((value) => Number.parseInt(value.trim(), 10))
  );
}

test("ROM is built with the expected Game Boy header", () => {
  assert.ok(fs.existsSync(romPath), "dist/blackwater-rift.gb should exist");
  const rom = fs.readFileSync(romPath);
  assert.ok(rom.length >= 0x8000, "ROM should be at least one 32K cartridge image");

  const title = rom.subarray(0x0134, 0x0144).toString("ascii").replace(/\0+$/g, "");
  assert.match(title, /BLACKWATER/);
  assert.equal(rom[0x0147], 0x03, "cartridge should use MBC1 like the working pogo2 example");
});

test("browser ROM copy matches the built ROM", () => {
  assert.deepEqual(fs.readFileSync(webRomPath), fs.readFileSync(romPath));
});

test("implementation uses fixed-size object pool and advertises the specification surfaces", () => {
  const logic = fs.readFileSync(logicPath, "utf8");
  const header = fs.readFileSync(headerPath, "utf8");
  const main = fs.readFileSync(mainPath, "utf8");
  const spec = fs.readFileSync(specPath, "utf8");
  const makefile = fs.readFileSync(makefilePath, "utf8");

  assert.match(header, /typedef uint16_t BWHandle;/);
  assert.match(logic, /BW_POOL_CAP/);
  assert.match(logic, /bw_pool_spawn/);
  assert.doesNotMatch(logic, /CECS_IMPLEMENTATION/);
  assert.doesNotMatch(logic, /cecs_spawn/);
  assert.match(header, /BW_STAGE_COUNT 6u/);
  assert.match(header, /BW_WEAPON_COUNT 5u/);
  assert.match(header, /BW_ENEMY_TYPE_COUNT 12u/);
  assert.doesNotMatch(header, /BW_OBJ_POD|BW_SFX_POD/);
  assert.match(logic, /SUNKEN DOCKS/);
  assert.match(logic, /GLASS REEF/);
  assert.match(logic, /RIFT HEART/);
  assert.match(logic, /DOCKMAW BARGE/);
  assert.match(logic, /BLACKWATER CORE/);
  assert.match(logic, /detonate_bomb/);
  assert.match(logic, /BW_PICKUP_BOMB/);
  assert.doesNotMatch(logic, /BW_POD_/);
  assert.match(logic, /bw_make_password/);
  assert.match(logic, /BW_DIFFICULTY_CADET/);
  assert.match(main, /BLACKWATER/);
  assert.match(main, /RIFT/);
  assert.match(main, /THE SEA ROSE/);
  assert.match(main, /CITIES SANK/);
  assert.match(main, /MACHINES WAKE/);
  assert.match(main, /PILOT THE WISP/);
  assert.match(main, /BREAK THE RIFT/);
  assert.match(main, /RIFT NODE:/);
  assert.match(main, /ACTIVE/);
  assert.match(main, /\(bw_game\.medals & 0x3fu\) == 0x3fu/);
  assert.match(main, /THE SIGNAL FADES/);
  assert.match(main, /THE SEA IS QUIET/);
  assert.match(main, /FOR NOW/);
  assert.match(main, /BELOW SILENCE/);
  assert.match(main, /OLD CITY LIGHTS/);
  assert.match(main, /RIFT SEALED/);
  assert.match(main, /SIGNAL LOST/);
  assert.match(main, /CONTINUE\?/);
  assert.match(main, /THE SEA CLOSES/);
  assert.match(main, /button_layout \? "B FIRE" : "A FIRE"/);
  assert.match(makefile, /src-rom\/game-logic.c/);
  assert.match(spec, /Full Version Content Checklist/);
  assert.match(spec, /If the player has fewer than all Rift Medals/);
  assert.match(spec, /If the player collected all Rift Medals/);
});

test("enemy and obstacle art keeps readable silhouettes", () => {
  const assets = fs.readFileSync(assetsPath, "utf8");
  const sprites = parseTileRows(assets, "sprite_tiles");
  const backgrounds = parseTileRows(assets, "bg_tiles");
  const enemies = sprites.slice(40, 52);
  const solidTerrain = [3, 5, 6, 7, 8, 9, 10, 11].map((index) => backgrounds[index].join(","));

  assert.equal(enemies.length, 12, "all enemy family tiles should be present");
  assert.equal(new Set(enemies.map((rows) => rows.join(","))).size, 12, "enemy families need unique silhouettes");
  for (const rows of enemies) {
    assert.ok(activePixelCount(rows) >= 14, "enemy silhouettes should be visible on monochrome hardware");
    assert.ok(activePixelCount(rows) <= 46, "enemy silhouettes should not collapse into solid squares");
  }
  assert.equal(new Set(solidTerrain).size, solidTerrain.length, "solid and hazardous terrain tiles should remain distinct");
});

test("music table preserves distinct stage identities", () => {
  const assets = fs.readFileSync(assetsPath, "utf8");
  const tracks = parseMusicRows(assets);
  const relayStorm = tracks[5];
  const riftHeart = tracks[6];
  const nodeGuardian = tracks[7];
  const collapseRun = tracks[8];
  const quietSea = tracks[9];
  const signalLost = tracks[10];

  assert.equal(tracks.length, 11, "music table should cover title, six stages, boss, final, ending, and game over");
  assert.ok(tracks.every((track) => track.length === 8), "each music loop should have eight steps");
  assert.deepEqual([relayStorm[1], relayStorm[3], relayStorm[5], relayStorm[7]], [0, 0, 0, 0], "Stage 5 should keep a stuttering signal rhythm");
  assert.ok(riftHeart.filter((note) => note === 0).length >= 5, "Stage 6 should stay sparse and slower-feeling");
  assert.ok(Math.max(...riftHeart) <= 1046, "Stage 6 should keep the darker low-register pulse");
  assert.ok(nodeGuardian.filter((note) => note === 1046).length >= 3, "Boss music should keep a repeated low guardian pulse");
  assert.ok(collapseRun.every((note) => note >= 1673), "Final phase should keep urgent high-register motion");
  assert.ok(quietSea.filter((note) => note === 0).length >= 5, "Ending music should remain quiet and sparse");
  assert.deepEqual(signalLost.filter((note) => note !== 0), [1379, 1253, 1155, 1046], "Game-over music should descend like a lost signal");
});

test("HUD renders on the window layer while the playfield scrolls independently", () => {
  const main = fs.readFileSync(mainPath, "utf8");
  assert.match(main, /draw_win_text\(0u,\s*0u,\s*hud\);/);
  assert.match(main, /hud_window_lcd[\s\S]*HIDE_WIN;/);
  assert.match(main, /add_LCD\(hud_window_lcd\);/);
  assert.match(main, /SCY_REG = \(uint8_t\)bw_game\.scroll_y;/);
});

/* Bw_make_password used to live in `#pragma bank 2`. The GBDK linker placed the
 * banked-call trampoline and the LCD STAT ISR dispatcher in bank 1 (since bank 0
 * was full), so calling bw_make_password switched bank 1 out at 0x4000-0x7FFF and
 * any return into the trampoline (or any LCD STAT interrupt during the call) read
 * 0xFF from the now-mapped bank 2 — which decodes to RST 38h, a one-byte loop into
 * the crash handler. The end-of-stage 0 transition (`update_stage_flow` →
 * `bw_make_password`) hit this every run, painting the screen with the 0x39/0x00
 * stack-overflow pattern and freezing. Fix: keep password.c in the same bank as
 * its only callers so no banked call is needed. */
test("password.c is not pinned to a bank that requires a banked call from update_stage_flow", () => {
  const password = fs.readFileSync(passwordPath, "utf8");
  assert.doesNotMatch(password, /#pragma\s+bank\s+\d+/, "password.c must not pin to a separate bank");
  const header = fs.readFileSync(headerPath, "utf8");
  assert.doesNotMatch(header, /BW_PASSWORD_BANKED\s+BANKED/, "password helpers must not use BANKED in the SDCC build");
});
