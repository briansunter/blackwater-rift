# ADR 0011 — The playfield updates incrementally: one row on scroll, patches on terrain change

Status: Accepted (2026-10-05)

## Context

`render_play` used to rebuild the whole 17-row playfield background whenever any of these happened:

- the scroll tile changed (every 8 logical ~60 Hz ticks, i.e. every ~16 frames);
- a destructible or gate opened (`terrain_version` changed);
- the boss spawned or died (`boss_state` changed);
- the scene changed between `PLAY` and `PAUSE`.

Cycle measurement of the real ROM (`make debug-rom && npm run profile`, see `test/e2e/profile.mjs`) puts one full 17×20 rebuild at **~150k CPU cycles** — 2.1 of the 70,224-cycle frame budgets, and up to ~331k on Rift Heart terrain. On hardware that is a multi-frame hitch every time a box is shot, every pause toggle, and — worst — every 16 frames during the Blackwater Core escape, the game's most dramatic sequence.

Two of those triggers are not real invalidation: opening one tile changes exactly one cell, and the boss body overlay occupies exactly two screen-fixed rows.

## Decision

The full rebuild is reserved for genuine wholesale invalidation; everything else is patched in place. `render_play` distinguishes:

- **Stage change / menu return** (`bw_game.stage` changed or `play_bg_full` set by `clear_screen`): rebuild all rows.
- **Scroll** (`scroll_tile` changed by ±1): rebuild exactly the one map row that scrolled into view (top row when scrolling down, bottom row when scrolling up). Larger jumps rebuild.
- **Terrain open** (`open_terrain`): the logic layer records the changed `(column, BG map row)` cells in `bw_game.terrain_patch_*` (a fixed 12-slot queue, overflow falls back to a full rebuild). The renderer consumes the queue with `bw_take_terrain_patches` and repaints only those rows. Cells outside the visible window are skipped — they are rebuilt fresh when they scroll in.
- **Boss appearance** (`boss_state` changed): repaint the two screen-fixed body rows (`scroll_tile + 3`, `scroll_tile + 4`) only.
- **Pause overlay**: the "P" is drawn at the map row currently at screen row 7 (a fixed map row scrolls off screen), and the one painted tile is restored on resume instead of rebuilding the map.

`paint_play_row` centralizes a single-row write, including the boss body overlay, so every incremental path produces the same pixels as a full rebuild.

## Consequences

Positive:

- The escape sequence costs one ~13k-cycle row update instead of a ~150k rebuild every 16 frames; p90 frame work during the escape drops from ~54k to ~35k cycles. Opening a destructible is a single-row patch.
- Pausing no longer triggers two full rebuilds.
- The pause indicator is actually visible at every scroll position (it previously drew to a fixed map row and was usually off screen).

Negative / costs:

- The renderer must maintain the map-row convention (`world row r ↔ BG map row (r + 2) mod 32`) in three places (full rebuild, scroll row, patch row). `paint_play_row` is the single implementation.
- `BWGame` carries a 12-entry patch queue (26 bytes) and `bw_take_terrain_patches` becomes part of the logic/renderer interface.
- If more than 12 cells change in one frame the renderer falls back to a full rebuild — correct, just slow.

## Verification

- `test/e2e/profile.mjs` scenarios `play`, `boss`, `escape`, `full` document the cycle budgets.
- `test/c/test_logic.c` covers the patch queue (`test_terrain_patches_mark_opened_cells`).
- `test/e2e/screenshot.mjs` renders the real emulator framebuffer for visual review of scrolling, the escape, and pause.
