# Blackwater Rift

> A monochrome, top-down forced-scrolling shooter for the original Game Boy Pocket — and a browser shell that runs the same ROM on your phone or laptop.

<p align="center">
  <a href="https://briansunter.github.io/blackwater-rift/"><strong>▶ Play in browser</strong></a>
  &nbsp;·&nbsp;
  <a href="https://github.com/briansunter/blackwater-rift">GitHub</a>
</p>

<p align="center">
  <a href="https://briansunter.github.io/blackwater-rift/">
    <img alt="Title screen running in the browser" src="docs/screenshots/chassis-title.png" width="48%" />
  </a>
  &nbsp;
  <a href="https://briansunter.github.io/blackwater-rift/">
    <img alt="Sunken Docks (Stage 1) running in the browser" src="docs/screenshots/chassis-ingame.png" width="48%" />
  </a>
</p>

Pilot the **S-09 Wisp**, a fragile experimental skimmer, through six vertically-scrolling stages of flooded ruins, mutated reefs, and machine swamps. Charge shots, drop screen-clearing bombs, dodge readable enemy patterns, and break the Rift before it opens. The cartridge is a real `.gb` ROM (64 KB, MBC1 + RAM + battery) — it boots on any Game Boy emulator and on real hardware.

---

## Table of contents

- [Play it](#play-it)
- [Gameplay](#gameplay)
  - [Controls](#controls)
  - [The Wisp](#the-wisp)
  - [Bombs](#bombs)
  - [Weapons](#weapons)
  - [Stages & bosses](#stages--bosses)
  - [Save system: passwords](#save-system-passwords)
- [How it works](#how-it-works)
  - [Two halves: ROM + web shell](#two-halves-rom--web-shell)
  - [Portable C99 game logic](#portable-c99-game-logic)
  - [The HUD trick (window layer + LYC)](#the-hud-trick-window-layer--lyc)
  - [Object pool with generational handles](#object-pool-with-generational-handles)
  - [Hand-authored tile assets](#hand-authored-tile-assets)
  - [The browser shell](#the-browser-shell)
- [Build & develop](#build--develop)
- [Tests](#tests)
- [Repo layout](#repo-layout)
- [Tech stack](#tech-stack)

---

## Play it

**Local development:**

```sh
# One-time: install the SDCC + GBDK-2020 toolchain into .tools/
npm run setup:gbdk

# Install web deps (Bun works too — bun install)
npm install

# Build the .gb ROM into public/roms/, then start Vite
npm run build:rom
npm run dev
```

Vite opens on `http://127.0.0.1:5173`. The page mounts a Game Boy chassis with a touch D-pad, A/B/Start/Select buttons, mute toggle, and a reset button. Keyboard works too: arrow keys, **Z** = B, **X** = A, **Enter** = Start, **Space** = Select.

You can also drop `public/roms/blackwater-rift.gb` into any Game Boy emulator (BGB, mGBA, SameBoy, GBC.live, …) or flash it onto an Everdrive — it's a stock MBC1 cartridge.

---

## Gameplay

### Controls

| Input              | Action                                       |
|--------------------|----------------------------------------------|
| D-pad              | Move the Wisp                                |
| **A** tap          | Fire primary weapon                          |
| **A** hold         | Charge shot (full charge ≈ 90 frames)        |
| **A** release      | Release charged shot                         |
| **B**              | Detonate a screen-clearing bomb (if any)     |
| **Start**          | Pause                                        |
| **Start + Select** | While paused: quit to title                  |
| **Select**         | Confirm / context-dependent in menus         |

On the web shell, **X = A/fire, Z = B/bomb, Enter = Start, Space = Select**, arrow keys move. The Options menu also offers an alternate layout that swaps the A/B button roles.

### The Wisp

![Stage 1: Sunken Docks opening](docs/screenshots/01-sunken-docks.png)

The Wisp dies in one hit (unless a Shield Cell is equipped). On death you drop one weapon-power level, lose one speed level (floor 0), respawn near the bottom of the screen, and most small bullets are cleared. If terrain has closed over the respawn point, the ship is shoved into the open channel instead of being pinned.

The Wisp has an 8×8 hull with a lit canopy and twin exhaust plumes. The hull takes hits. The exhaust is safe. Enemy shots announce themselves as a hollow ring, then harden into a solid diamond; only the diamond kills. Spikes and black pools on the ground are the terrain that kills. When something does connect, the screen inverts and the HUD names it (`BULLET`, `HAZARD`, `RAMMED`, `BOSS`, or `BLOCKED` if a Shield Cell ate the hit).

Fly within four pixels of a live bullet to **graze** it for 50 points and refresh your current score chain. Each bullet pays once and stays dangerous. The HUD confirms the graze. Spawn and bomb invulnerability suspend graze rewards.

Release fire after 45 frames for a charged attack. Hold through the full-charge tone at 90 frames for two extra damage per charged projectile.

On touchscreens, slide into a corner of the D-pad to dodge diagonally. Slide back to the center to stop.

Speed pickups raise movement speed from 0 (precise) to 3 (very fast, rare).

### Bombs

Tapping **B** detonates a **screen-clearing bomb**: every enemy bullet is wiped from the field, every live enemy and boss part takes 4 damage, a five-point explosion cluster blooms around the Wisp, and you get one second of invulnerability to escape the resulting chaos. It is the "I'm about to die" button.

Bombs are a consumable resource. You start each run with **3**, the count is capped at **9**, and **Bomb Capsules** dropped by destroyed enemies refill the stock. The current count is shown in the HUD as `B#`. A fresh run reads `L3 N1 B3 V1` — three lives, Needle Cannon at power 1, three bombs, speed 1. The letter is the equipped weapon (`N` `F` `D` `M` `S`), and a chain of three or more kills adds `x2` / `x3` / `x4` beside the score.

Use them sparingly: bombs that save you against a single bullet wave aren't there for the boss.

### Weapons

Five weapon types, three power levels each. Capsules replace the current weapon but preserve power level when they can.

| Symbol | Weapon         | Role                                |
|:------:|----------------|-------------------------------------|
| **N**  | Needle Cannon  | Balanced straight shooter           |
| **F**  | Fan Shell      | Wide spread                         |
| **D**  | Drill Beam     | Piercing precision                  |
| **M**  | Mine Wake      | Area-control bomb pattern           |
| **S**  | Spark Loop     | Chain weapon (links to small foes)  |

### Stages & bosses

Six stages, each with a unique terrain trick, a mid-stage hazard, and a named boss.

| # | Stage         | Boss               | Opening view                                              |
|:-:|---------------|--------------------|-----------------------------------------------------------|
| 1 | Sunken Docks  | Dockmaw Barge      | ![](docs/screenshots/01-sunken-docks.png)                 |
| 2 | Glass Reef    | Mirror Manta       | ![](docs/screenshots/02-glass-reef.png)                   |
| 3 | Bone Canal    | Lockjaw Engine     | ![](docs/screenshots/03-bone-canal.png)                   |
| 4 | Ash Flats     | Cinder Tread       | ![](docs/screenshots/04-ash-flats.png)                    |
| 5 | Night Relay   | Storm Wraith       | ![](docs/screenshots/05-night-relay.png)                  |
| 6 | Rift Heart    | Blackwater Core    | ![](docs/screenshots/06-rift-heart.png)                   |

Bosses are deliberate set-pieces — a few sprite parts on top of a chunky background body, each with one strong mechanic and clear phases. Mirror Manta's wing crystals deflect non-drill shots: aim for its center eye (or carry the Drill Beam) to break through phase 1.

| Dockmaw Barge (Stage 1) | Blackwater Core (Stage 6) |
|---|---|
| ![](docs/screenshots/boss-dockmaw.png) | ![](docs/screenshots/boss-blackwater-core.png) |

A contact sheet of every stage at three scroll positions (opening / midstage / boss) lives at [`docs/screenshots/contact-sheet.png`](docs/screenshots/contact-sheet.png) and is regenerated by `npm run render:art`.

Three difficulties: **Cadet** (5 lives, 5 continues, slow bullets, password every stage), **Pilot** (3 / 3 / normal / every two stages), **Ace** (2 / 1 / fast / no passwords). Practice mode unlocks after reaching Stage 3; Boss Trial unlocks after a clear in the current session (the compact password does not encode that unlock yet).

### Save system: passwords

The canonical save format is a **12-character password** with the shape `WISP-XXX-XXX` — six editable positions encoding `{stage, difficulty, lives, weapon, weapon power, speed, Rift Medals}`. Passwords are generated by `bw_make_password` and parsed by `bw_load_password` (`src-rom/password.c`). They round-trip losslessly across runs and across hardware.

The web shell includes an SRAM adapter for emulator cartridge-RAM writes, but the current ROM does not write progression to SRAM. Passwords are therefore the only working cross-session save path; any future SRAM-backed state must remain recoverable from a password. See [ADR-0001](docs/adr/0001-passwords-canonical-sram-web-convenience.md).

---

## How it works

### Two halves: ROM + web shell

```
┌────────────────────────────┐        ┌────────────────────────────┐
│ src-rom/  (C99 + GBDK)     │ build  │ public/roms/               │
│   game-logic.c   ◀──────── │ ─────▶ │   blackwater-rift.gb       │
│   main.c (GBDK/HW I/O)     │  lcc   │                            │
│   enemies.c, bosses.c      │        └──────────────┬─────────────┘
│   password.c, assets.c     │                       │ fetch
└────────────────────────────┘                       ▼
                                       ┌────────────────────────────┐
                                       │ src-web/  (Vite + JS)      │
                                       │   gameboy-emulator runs    │
                                       │   the ROM in canvas        │
                                       │   localStorage autosave    │
                                       │   touch controls, audio    │
                                       └────────────────────────────┘
```

The ROM is a stock MBC1 + RAM + battery cartridge (header byte `0x148 = 0x03`). The browser shell loads it into the [`gameboy-emulator`](https://www.npmjs.com/package/gameboy-emulator) npm package and renders each finished frame to a `<canvas>` with a Game-Boy-Pocket palette.

### Portable C99 game logic

Most engines for Game Boy homebrew couple game logic directly to GBDK headers. We don't: **`src-rom/game-logic.c`, `enemies.c`, `bosses.c`, and `password.c` are portable C99 with zero GBDK dependencies.** Only `src-rom/main.c` touches `<gb/gb.h>`, VRAM, OAM, scanline interrupts, or hardware registers.

This is enforced through a single macro trick:

```c
/* game-logic.h */
#ifndef BW_BANKED
#define BW_BANKED          /* host compiler: empty */
#endif
```

…which is currently empty for both builds. It leaves a named seam for a future bank assignment without making the host harness depend on SDCC attributes. The same `.c` files compile under `lcc` (for the cartridge) and `cc` (for `make test-c`).

The benefit is enormous: ~2,000 lines of state-machine logic — scene transitions, password encoding/decoding, object-pool lifecycle, terrain generation, scoring, charge-shot timing — get **millisecond-fast host tests** instead of "build ROM, boot emulator, drive frames, snapshot" cycles. See [ADR-0002](docs/adr/0002-portable-c-logic-vs-rendering.md).

### The HUD trick (window layer + LYC)

The top 16 pixels of the screen are pinned HUD (`L#` lives, `P#` weapon power, `B#` bombs, `V#` speed, 6-digit score). The 128 pixels below use the original 30 Hz logical scroll cadence (one integer-pixel `SCY_REG` step per two 60 Hz render frames), while moving sprites are rendered at the midpoint on the intervening frame. The naive "HUD as sprites" approach would burn 10–20 OAM slots permanently — and the 40-slot sprite budget is the binding constraint on the whole game.

Instead, the HUD lives on the **window layer**, and an **LCD STAT (LYC) interrupt at scanline 16** disables the window for the rest of the frame:

```
line  0  ─┐
          │  window visible  →  HUD shows (set_win_tiles)
line 15  ─┘
line 16  ─── LYC interrupt fires HIDE_WIN
line 17  ─┐
          │  window hidden   →  scrolling BG shows (SCY_REG = scroll_y)
line 143 ─┘
                              ─── VBL re-arms SHOW_WIN for next frame
```

Cost: zero sprites for the HUD, no per-line SCY juggling, and `SCY_REG` can be bumped freely. The wiring lives in `src-rom/main.c` around lines 89–105 and 189–191. See [ADR-0004](docs/adr/0004-hud-on-window-layer-with-mid-frame-disable.md).

### Incremental playfield updates

A full playfield rebuild generates 17 rows of 20 tiles. The Glass Reef profile measured about 110,000 CPU cycles for the rebuild function alone. Stage entry, a large scroll jump, or the closing Rift Heart corridor can require a rebuild.

Everything else is patched in place:

- **Scrolling** writes exactly one BG map row — the row that just scrolled into view.
- **Opened terrain** (destructibles, gates) records the changed `(column, map row)` cells in `bw_game.terrain_patch_*`; the renderer repaints those rows and nothing else. The queue overflows into a full rebuild if a frame somehow changes more than `BW_TERRAIN_PATCH_MAX` cells.
- **Boss appearance** touches only the two screen-fixed body rows.

Once the Rift Heart corridor closes, scrolling streams one row at a time. The HUD rewrites a row when its contents change. Object updates, collisions and sprite collection stop at the highest occupied pool slot.

With the ship moving and firing in the emulator, average active work per frame fell from 56,739 to 35,090 cycles in Glass Reef and from 51,570 to 31,298 against Cinder Tread. Each profile measured 180 frames after 60 warm-up frames. Run the same scenarios with `make debug-rom && npm run profile` and `PROFILE_SCENARIO=boss npm run profile`.

### Object pool with generational handles

Everything that moves — player, shots, enemies, enemy bullets, pickups, explosions, boss parts, hazards — lives in a single 64-slot pool (`bw_pool[]`). Cross-frame references would normally be brittle: slot 7 is the player this frame, an explosion the next.

The fix is a **generational handle**:

```c
typedef uint16_t BWHandle;        /* low byte = slot, high byte = generation */
#define BW_HANDLE_NULL 0          /* generation 0 is the null sentinel */
```

Every despawn bumps the slot's generation. Every dereference compares the handle's generation to the slot's current generation. Stale handles are **silently treated as null** — no crash, no wrong-type masquerade. `bw_game.player` and `bw_game.boss` are plain fields that survive scene transitions, deaths, and respawns. See [ADR-0003](docs/adr/0003-generational-handles-for-object-pool.md).

### Hand-authored tile assets

![Sprite tile sheet](docs/screenshots/sprite-tiles.png)

*84 sprite tiles — Wisp, weapons, all 12 enemy types, all 6 bosses, pickups, explosions, UI glyphs.*

![Background tile sheet](docs/screenshots/bg-tiles.png)

*14 base terrain and UI tiles, three terrain variants for each of the six stages, and the erupting Ash Flats vent.*

Tiles are **hand-authored hex** in `src-rom/assets.c`, using `TILE2`/`TILE8` macros so 8×8 layouts read like pixel art at a glance:

```c
TILE8(0x18, 0x3c, 0x7e, 0xff, 0xff, 0x7e, 0x3c, 0x18), /* wisp */
```

There is **no `png2asset` step** in the build — no Python, no PNG inputs to source-control alongside generated outputs. Tiles diff cleanly in git (one pixel = one hex digit), comments live next to bytes (`/* hazard */`), and AI agents can author or modify tiles without an image-editor roundtrip. The smoke tests parse `assets.c` directly with a regex and verify counts and pixel densities. See [ADR-0005](docs/adr/0005-inline-c-tile-assets.md).

You can regenerate the screenshots in this README with:

```sh
npm run render:art
# → artifacts/art/{stage-*.png, sprite-tiles.png, bg-tiles.png, contact-sheet.png}
```

That script compiles `tools/export_art.c` against the real game-logic sources, then asks the engine to emit each stage at chosen scroll positions — so the screenshots above are *the actual game state*, not mockups.

### The browser shell

`src-web/` is a tiny Vite app with five files:

| File                  | What it does                                                              |
|-----------------------|---------------------------------------------------------------------------|
| `main.js`             | Wires the runner to the DOM (canvas, status, sound, reset)                |
| `emulator-runner.js`  | Loads ROM via `fetch`, drives the emulator, converts frames to the Pocket palette, handles audio mute, and **detects vertical-tearing frames** to drop them |
| `input.js`            | Binds touch buttons + D-pad (with pointer capture) and keyboard           |
| `save-store.js`       | Mirrors cartridge SRAM to `localStorage` after every write                |
| `constants.js`        | ROM URL, keyboard map, storage keys                                       |

The frame renderer is worth a callout: it remaps the emulator's RGBA output to a fixed 4-shade Pocket palette via luma thresholds, and a `detectVerticalTearFrame` heuristic compares the current frame against the previous to detect mid-VBL scroll splits — if it finds a vertical shift > 6 px with a clean match, it drops the frame. This kills almost all visible tearing at low rendering cost.

Audio defaults to **muted** on first load (so a stale tab can't surprise you) and respects an explicit user toggle persisted to `localStorage`.

---

## Build & develop

Requirements: **Node 20+** (or Bun), a C compiler (`cc`) for the host test harness, and the GBDK-2020 toolchain (auto-installed via `scripts/setup-gbdk.sh`).

```sh
# Install GBDK-2020 + SDCC into .tools/gbdk
npm run setup:gbdk

# Build the .gb ROM into dist/ and public/roms/
npm run build:rom        # → make

# Run the web dev server (Vite)
npm run dev              # → http://127.0.0.1:5173

# Build the static site for deployment
npm run build:web        # → site-dist/

# Full build: ROM + site
npm run build

# Regenerate screenshots
npm run render:art       # → artifacts/art/
```

The repo follows the project convention of using **Bun** when available (`bun install`, `bun run dev`) — npm commands above also work.

A GitHub Actions workflow at `.github/workflows/` builds the ROM, builds the site, and deploys to GitHub Pages on every push to `master`.

---

## Tests

Four layers of tests, fastest first:

```sh
# Host-runnable C tests for game logic (millisecond feedback loop)
make test-c

# ROM smoke + web module tests (build ROM, parse assets, drive the emulator)
npm test

# Headless end-to-end playthrough of the real ROM (boots, clears all six
# stages, checks for stalls and crashes)
make test-e2e

# Cycle profiler against the real ROM: per-frame work in CPU cycles
make debug-rom
npm run profile                 # PROFILE_SCENARIO=play|boss|escape|full

# Render any game state to a PNG for visual review
npm run screenshot -- play 900 test-artifacts/shot.png
```

- **C unit tests** (`test/c/test_logic.c`) link the portable logic files against host `cc` and exercise password round-trips, scene transitions, object pool lifecycle, etc.
- **ROM smoke tests** (`test/rom-smoke.test.mjs`) verify the built `.gb` cart header, tile asset shape, and key invariants by parsing `assets.c` and the ROM directly.
- **Web module tests** (`test/web-modules.test.mjs`) exercise the runner, screen, input bindings, and save store in isolation.
- **E2E tests** (`test/e2e/`) boot `test-artifacts/blackwater-rift-debug.gb` in the same `gameboy-emulator` package the web shell uses, read `bw_game` straight out of WRAM via the linker map (field offsets derived from `game-logic.h`), and drive a full playthrough. `profile.mjs` instruction-steps the ROM to measure real cycle budgets; `screenshot.mjs` writes the emulator framebuffer to a PNG.

---

## Repo layout

```
.
├── src-rom/                 # The cartridge
│   ├── main.c               #   GBDK boot, IRQs, VRAM/OAM writes, audio (ONLY GBDK file)
│   ├── game-logic.c         #   Portable C99: scenes, pool, scoring, scrolling
│   ├── enemies.c            #   12 enemy types
│   ├── bosses.c             #   6 boss patterns/phases
│   ├── password.c           #   12-char password encode/decode
│   ├── assets.c             #   Hand-authored tile bytes (bank 3)
│   └── *.h                  #   Public API + internal/test-only headers
│
├── src-web/                 # The browser shell
│   ├── main.js              #   DOM wiring
│   ├── emulator-runner.js   #   ROM loader, frame palette mapper, tear detector
│   ├── input.js             #   Touch D-pad + keyboard
│   ├── save-store.js        #   localStorage ↔ cartridge SRAM
│   ├── constants.js
│   └── style.css            #   Game Boy chassis
│
├── tools/
│   └── export_art.c         # Host-compiled exporter — drives the engine to produce screenshots
├── scripts/
│   ├── setup-gbdk.sh        # Fetches GBDK-2020 into .tools/
│   └── render-art.mjs       # Compiles export_art.c, runs it, writes PNGs
│
├── test/                    # C, ROM, web, and headless e2e tests
│   └── e2e/                 #   Playthrough, cycle profiler, screenshot tools
├── docs/
│   ├── adr/                 # Architecture decisions (the "why")
│   ├── agents/              # Conventions for AI collaborators
│   └── screenshots/         # The PNGs referenced by this README
│
├── CONTEXT.md               # Shared vocabulary (HUD, pool, handle, password, …)
├── specification.md         # Original game design document
├── Makefile                 # ROM build (lcc) + host test-c target
├── index.html               # Web shell entry
├── vite.config.js
└── package.json
```

---

## Tech stack

- **GBDK-2020** + **SDCC** — C99 → Game Boy ROM toolchain
- **Vite 8** — dev server + static-site bundler for the web shell
- **[`gameboy-emulator`](https://www.npmjs.com/package/gameboy-emulator)** (npm, 1.1.2) — the in-browser Game Boy
- **Bun** — preferred package manager / runtime (npm is fine too)
- No frameworks on the web side — just modules, a `<canvas>`, and CSS

---

## Further reading

- `specification.md` — the original game design document (1,869 lines, exhaustive)
- `CONTEXT.md` — the vocabulary designer/coder/player share (HUD, Pool, Handle, Password, Run state…)
- `docs/adr/0001-…` through `0011-…` — the eleven architectural decisions and their trade-offs
