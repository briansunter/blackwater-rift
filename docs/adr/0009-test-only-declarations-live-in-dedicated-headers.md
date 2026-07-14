# ADR 0009 — Test-only declarations live in dedicated `*-test.h` headers, not in the production public surface

Status: Accepted (2026-05-08)

## Context

`src-rom/game-logic.h` previously ended with a block of declarations gated by `#ifndef __SDCC`:

```c
#ifndef __SDCC
uint8_t bw_current_music_track(void) BW_BANKED;
const char *bw_stage_name(uint8_t stage) BW_BANKED;
const char *bw_difficulty_name(uint8_t difficulty) BW_BANKED;
void bw_test_collect_pickup(uint8_t pickup);
void bw_test_award_score(uint16_t points);
void bw_test_spawn_enemy_shot(int16_t x, int16_t y, uint8_t heavy);
void bw_test_spawn_enemy(uint8_t type, int16_t x, int16_t y);
void bw_test_spawn_player_shot(int16_t x, int16_t y, uint8_t power);
int16_t bw_test_enemy_hp(uint8_t type);
void bw_test_set_object_position(uint8_t type, uint8_t subtype, int16_t x, int16_t y);
int16_t bw_test_player_vy(void);
#endif
```

The test header now also owns host-only pool/background inspection helpers (`bw_live_objects`, `bw_count_objects`, `bw_count_objects_of`, and `bw_build_bg`). These exist because the host test harness (`make test-c`) needs two capabilities the production gameplay surface deliberately doesn't expose:

1. **Setup hatches** — construct exact scenarios (`bw_test_spawn_enemy(BW_ENEMY_REEF_TURRET, 80, 80)`, `bw_test_set_object_position(BW_OBJ_PLAYER, 0u, 80, 122)`, `bw_test_collect_pickup(BW_PICKUP_POWER)`) that normal game flow doesn't easily produce. Production spawns through the wave system; production positions the player through input + physics; production collects pickups through collision.
2. **Introspection hatches** — read internal state (`bw_test_enemy_hp`, `bw_test_player_vy`) for assertions. Production never reads these.

ADR-0002 already acknowledged these `#ifndef __SDCC` islands as "mildly ugly" but accepted them as the cost of host testability. Two things have shifted since then:

- **The hatches are heavily used.** `test/c/test_logic.c` calls `bw_test_spawn_enemy` 10+ times, `bw_test_set_object_position` 5+ times, `bw_test_player_vy` 4+ times, etc. They are load-bearing for the test suite, not a temporary scaffold.
- **The candidate-#4 architecture review reframed the friction.** The earlier read ("the hatches suggest the production surface is too narrow — promote a real spawn API") doesn't survive contact with the actual test usage: tests reach for things production *shouldn't* expose (arbitrary position-setting, internal HP reads), not things production *should* expose. Production has no use for these.

So the question isn't whether the hatches should exist — they should — but **where their declarations live**.

ADR-0007 simultaneously left a path open for future per-actor test exposure ("declare desired functions in `enemies.h` / `bosses.h` under `#ifndef __SDCC`"). If we leave the current pattern in place, that future expansion will sprinkle `#ifndef __SDCC` islands across multiple production-facing headers.

## Decision

**Test-only declarations move out of production-facing public headers and into dedicated `*-test.h` headers.** Specifically:

- `src-rom/game-logic-test.h` holds the host-only setup, introspection, and test-background declarations. The `#ifndef __SDCC` guard wraps the file's contents.
- `src-rom/game-logic.h` becomes test-free: the trailing `#ifndef __SDCC` block is removed.
- `test/c/test_logic.c` adds `#include "game-logic-test.h"` alongside its existing `#include "game-logic.h"`.
- `src-rom/main.c` includes only `game-logic.h` (unchanged). The new test header is invisible to production.
- Existing function names stay (`bw_test_*`, `bw_current_music_track`, `bw_stage_name`, `bw_difficulty_name`). Renaming the three non-`bw_test_*` introspection helpers is out of scope — placement now disambiguates.

Future per-actor test exposure (the path ADR-0007 left open) follows the same pattern: `src-rom/enemies-test.h` and `src-rom/bosses-test.h` if and when per-actor unit testing earns the surface. Those headers would declare the relevant `static`-today functions as `extern`, gated by `#ifndef __SDCC`, paired with removing the `static` qualifier on the corresponding definitions.

## Consequences

Positive:

- **Production-facing headers contain only production-facing declarations.** A reader of `game-logic.h` no longer hits a "what is this `#ifndef` block doing here" speed bump. The public surface ADR-0002 cares about (the narrow `bw_*` interface) is what's actually visible.
- **Single, named pattern for test exposure.** `*-test.h` headers tell the reader "this is part of the test fixture, not the production interface" by name and location, not by preprocessor archaeology.
- **Scales cleanly to future actor files.** When ADR-0007's per-actor test exposure becomes valuable, the convention is already in place.
- **The deliberate choice is now defended.** Future architecture reviews that flag test escape hatches (this one did) will find an ADR explaining why they exist and why they live where they do.

Negative / costs:

- **One more header to track per logical module that exposes a test surface.** Currently one (`game-logic-test.h`); potentially three if/when ADR-0007's per-actor exposure ships.
- **Tests must remember to include the test header.** Compilation errors are the safety net; the path is short.
- **Mechanical churn at adoption.** All current test files gain one `#include`, and the `#ifndef __SDCC` block in `game-logic.h` moves wholesale to the new file.
- **The three non-`bw_test_*` helpers** (`bw_current_music_track`, `bw_stage_name`, `bw_difficulty_name`) end up in a file named `*-test.h` despite not being literally for tests. Their host-only nature (gated `#ifndef __SDCC`) makes them effectively test-only in practice, but the naming is slightly imperfect. Acceptable; renaming is more churn than it's worth.

## Relation to ADR-0002

ADR-0002's portability stance is unchanged: game logic is portable C99; GBDK and hardware I/O stay isolated to `main.c`. The test surface still exists for the same reason (host-runnable tests on the logic).

What changes: ADR-0002 listed "the header carries `#ifndef __SDCC` islands of test-only API, which is mildly ugly" as an accepted cost. That cost is now retired — the islands move to a dedicated header. ADR-0002's enforcement clause that referenced this placement should be read in light of this ADR's relocation; the broader rule (no `#include <gb/...>` outside `main.c`) is unaffected.

## Alternatives considered

- **A — Status quo + ADR documenting the deliberate choice.** Rejected: leaves the `#ifndef __SDCC` clutter in the public header; doesn't scale to per-actor test exposure without spreading the same clutter across more files.
- **D — Drive tests through normal game flow** (construct waves that spawn the desired enemy at the desired position, run frames until the enemy lands where wanted, then assert). Rejected: test code becomes much more complex than production code; assertions become indirect; setup time per test balloons. The host test harness exists precisely to avoid this.
- **E — Promote real spawn / introspection interfaces to the production `bw_*` surface.** Rejected (re-examined from the original architecture review): production gameplay code has no use for them. Production spawns through the wave system, positions the player through input, collects pickups through collision, and never reads internal HP. Adding these to the production surface would widen `bw_*` for callers that don't exist.
- **F — Rename the test-only functions** (e.g., `bw_test_current_music_track`) but keep them in `game-logic.h`. Rejected: same clutter, just with longer names. Naming is a worse signal than placement.
- **G — Use a separate translation unit** (`game-logic-test.c`) instead of a separate header. Rejected: no benefit; the implementations of `bw_test_*` legitimately live in `game-logic.c` because they need access to `static` pool internals. Splitting the implementation forces re-exposing those internals via the same internal-header mechanism for marginal organizational gain.

## Enforcement

- No `#ifndef __SDCC` declarations in production-facing headers (`game-logic.h`, future `enemies.h`, `bosses.h`, anything else included by `main.c`). They go in `*-test.h` siblings.
- `*-test.h` headers must not be included from `main.c` or any code path that compiles into the ROM. A grep that finds such an include is a regression.
- New test-only setup or introspection helpers default to the corresponding `*-test.h`. Promoting one to a production header requires a real production caller, not a hypothetical one.
- Renaming the three non-`bw_test_*` helpers (`bw_current_music_track`, `bw_stage_name`, `bw_difficulty_name`) is out of scope for this ADR. If their placement causes confusion, raise it as a follow-up — don't quietly rename in passing.
