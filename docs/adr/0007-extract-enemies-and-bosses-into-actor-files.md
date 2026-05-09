# ADR 0007 — Extract per-subtype enemy and per-boss AI into `enemies.c` and `bosses.c` with a shared internal header

Status: Accepted (2026-05-08)

## Context

`update_enemy()` (`game-logic.c:1041–1123`) was an ~80-line function dispatching ~10 enemy subtypes (`IRON_LEECH`, `RIFT_LARVA`, `MUD_CRAWLER`, `SPLIT_GULL`, `REEF_TURRET`, `CORE_EYE`, `SHELLBACK`, `GATE_WALKER`, `SIGNAL_WASP`, `CHAIN_MINE`) plus an orthogonal `BW_FLAG_MINIBOSS` branch with stage-aware behavior (stage 2 fires, stage 4 spawns wasps, stage 5 lasers + larvae). All subtypes shared a common header (timer/cooldown bookkeeping, position read) and footer (`move_downscreen_object`, wall bounce, offscreen despawn).

`update_boss()` (`game-logic.c:1125+`) had the same shape: one function dispatching all bosses (`CINDER_TREAD`, `STORM_WRAITH`, `BLACKWATER_CORE`, `MIRROR_MANTA`, `LOCKJAW`, …) on `bw_game.stage`, with phase-aware behavior driven by `bw_game.boss_phase`.

Two consequences of the monolith:

1. **No locality per actor.** Answering "what does Iron Leech do?" required scanning past nine unrelated subtype branches; "what does Cinder Tread do in phase 2?" required walking through every other boss's phase logic.
2. **Adding a new enemy or boss meant surgical insertion** into a 2000-line file, with the change touching code that the new actor doesn't conceptually relate to.

The codebase will keep growing actors. The current shape gets worse as it grows.

## Decision

**Per-subtype enemy AI lives in `src-rom/enemies.c`. Per-boss AI lives in `src-rom/bosses.c`. Shared helpers needed by both files are declared in a new `src-rom/game-logic-internal.h`** included by `game-logic.c`, `enemies.c`, and `bosses.c`.

### Shape

The shells `update_enemy()` and `update_boss()` move into their owning files (`enemies.c` and `bosses.c`) alongside the per-actor functions they dispatch to. Only the shells are exposed via `game-logic-internal.h`; per-actor functions stay `static` to their file. The shells own the common header (`o->timer++`, `cooldown` decrement, position derivation) and footer (movement, bounce, despawn checks), and dispatch the per-actor AI by switch.

```c
/* enemies.c — shell + per-subtype functions all live here */
static void update_iron_leech(BWObject *o, BWVelocity *v, int16_t x, int16_t y) { ... }
/* ... 9 more per-subtype static functions ... */

void update_enemy(BWHandle entity, BWObject *o, BWPosition *p, BWVelocity *v) {
    int16_t x, y;
    o->timer++;
    if (o->cooldown) o->cooldown--;
    x = (int16_t)(p->x >> BW_FP_SHIFT);
    y = (int16_t)(p->y >> BW_FP_SHIFT);

    if (o->flags & BW_FLAG_MINIBOSS) update_miniboss_flag(o, x, y);

    switch (o->subtype) {
        case BW_ENEMY_IRON_LEECH:  update_iron_leech(o, v, x, y); break;
        /* ... 8 more cases ... */
        case BW_ENEMY_CHAIN_MINE:
            if (update_chain_mine(entity, o, v, x, y)) return;
            break;
        default: break;
    }

    move_downscreen_object(p, v);
    /* wall bounce + offscreen despawn */
}
```

`update_boss()` follows the same pattern in `bosses.c`: common header (timer increment, position, phase recalculation), switch on `bw_game.stage` to `update_boss_cinder_tread`, `update_boss_storm_wraith`, etc., no common footer (bosses don't despawn offscreen).

### Per-actor function conventions

- **Naming.** Enemies: `update_<name>` (`update_iron_leech`, `update_mud_crawler`). Bosses: `update_boss_<name>` (`update_boss_cinder_tread`). Mirrors the existing `update_player` / `update_enemy` / `update_boss` family.
- **Signature.** `static void update_<name>(BWObject *o, BWVelocity *v, int16_t x, int16_t y)` for the common case — `x` and `y` are the pre-computed pixel position from the shell, since most per-actor logic uses them. Functions that may despawn the entity (`update_chain_mine`) additionally take `BWHandle entity` as the first arg and return `uint8_t` (non-zero = self-despawned). The asymmetry is deliberate — most subtypes don't need the handle, and threading it everywhere is noise.
- **`MINIBOSS` flag.** Owned by `update_miniboss_flag(o, x, y)` in `enemies.c`. Orthogonal to subtype: any subtype can carry the flag, and the flag's stage-aware behavior is independent of the subtype's AI.
- **Visibility.** Per-actor functions are `static` to their owning file (`enemies.c` / `bosses.c`); only the shells (`update_enemy`, `update_boss`) are exposed via `game-logic-internal.h`. Tests do not call per-actor functions directly; they go through `bw_update` and the existing `bw_test_spawn_*` helpers.
- **Despawn convention.** Most per-actor functions return `void`. The exception is `update_chain_mine`, which returns `uint8_t` (non-zero = self-despawned); the shell checks the return and skips the common footer. Functions that return `void` may not call `bw_pool_despawn` on the entity.

### Shared internal header

`game-logic-internal.h` declares (as `extern`) the helpers and types that were previously `static` in `game-logic.c` and are now needed by `enemies.c` / `bosses.c`. Initial set:

- **Helpers**: `spawn_enemy`, `spawn_explosion`, `spawn_laser_column`, `fire_enemy_shot`, `difficulty_bullet_speed`, `move_downscreen_object`, `pos_of`, `cinder_tread_removed`, `boss_time_bonus`, `bw_pool_despawn`.
- **Types**: `BWPosition`, `BWVelocity`, `BWObject` — moved from `game-logic.c` so the actor files can compile without re-declaring them. `BWCollider`, `BWPoolRow`, and the pool storage stay private to `game-logic.c`.
- **Constants**: `BW_PLAYER_MIN_Y`, `BW_STAGE_SCROLL_START`, and the object-state flag set (`BW_FLAG_PIERCING`, `BW_FLAG_HEAVY`, `BW_FLAG_LASER`, `BW_FLAG_MINE`, `BW_FLAG_BOSS`, `BW_FLAG_BLOCKABLE`, `BW_FLAG_MINIBOSS`).
- **Shells**: `update_enemy`, `update_boss` — the only actor entry points the rest of the codebase calls.

Anything else `static` in `game-logic.c` stays `static`. The internal header is the deliberate seam between the three files; growing it is a real decision, not an accident.

### Banking

All three files (`game-logic.c`, `enemies.c`, `bosses.c`) **co-bank initially** — added to the `SRC` list in `Makefile` without per-file `#pragma bank` directives, so they live in whatever bank LCC places `game-logic.c` today. Same-bank calls cost nothing extra. If any of the actor files approaches bank limits (the current LCC config is `-Wm-yo4 -Wm-ya1` — 4 ROM banks, 1 RAM bank), split that file into its own bank by adding `#pragma bank N` and tagging dispatched functions with `BW_BANKED`. The shell dispatch in `game-logic.c` doesn't care; the macro makes the change local.

## Consequences

Positive:

- **Per-actor locality.** "Where does Iron Leech live?" → `enemies.c`. "Where does Cinder Tread phase 2 live?" → `bosses.c`, in `update_boss_cinder_tread`. Adding a new enemy is a self-contained file edit plus one new switch case in the shell.
- **The shells become readable.** `update_enemy` and `update_boss` are now the *structure* of an actor's tick, not the structure plus the actor's behavior.
- **The `MINIBOSS` flag's stage-awareness is contained** in `update_miniboss_flag` rather than threaded through `update_enemy`'s prologue.
- **Future actor files (`pickups.c`, `hazards.c`)** are mechanical: same internal-header pattern, same shell-and-dispatch shape.

Negative / costs:

- **`game-logic-internal.h` is a new surface.** Helpers that were file-local become module-private. Future readers must understand "this header is internal to the game-logic group; don't include it from `main.c`."
- **~8 helpers lose `static`.** Dead-code elimination at link time still removes anything truly unused, but the visibility change is real.
- **Two new entries in `SRC`** plus the corresponding `test-c` link line — the host test target must also link `enemies.c` and `bosses.c`.
- **Per-actor function asymmetry** (`BWHandle` arg only when needed) is mildly inconsistent. Worth it to keep most signatures clean.
- **Cross-file calls** if any future per-actor function in `enemies.c` needs to call one in `bosses.c` (or vice versa) require widening the internal header. Acceptable; flag at the time.

## Alternatives considered

- **F2 — one combined `actors.c` for enemies and bosses.** Rejected: mixes the two dispatch axes (subtype-keyed vs stage-keyed) in one file. The locality win drops because "where does Iron Leech live?" still has to disambiguate from boss code in the same file.
- **F3 — one file per enemy / boss** (`enemy_iron_leech.c`, `boss_cinder_tread.c`, …). Rejected: ~16 new files, 16 Makefile entries, premature given the current actor count. Revisit only if individual actors grow large enough that a file-per-actor pays back.
- **Function-table dispatch** (`static const enemy_update_fn enemy_updates[BW_ENEMY_COUNT]`). Rejected: SDCC and banked code don't love function pointers (banked-call thunks add cost; the table itself is non-trivial). Switch dispatch jumps cleanly and is the existing idiom.
- **Per-subtype functions return `bool` (true = continue with footer).** Rejected: `bw_pool_alive(entity)` after dispatch reads the same fact more directly without a return-value protocol.
- **Expose per-actor functions to tests via `#ifndef __SDCC` declarations now.** Rejected for now: tests work fine through `bw_update` plus `bw_test_spawn_*` setup. The path is open — declare desired functions in `enemies-test.h` / `bosses-test.h` (per ADR-0009's `*-test.h` pattern) if per-actor unit testing later proves valuable, paired with dropping `static` from the corresponding definitions.
- **Keep `update_enemy` / `update_boss` monolithic, document the smell.** Rejected: the locality friction is real and the structural cost of extraction is small (one internal header, two new files, no new ideas).

## Enforcement

- New enemy subtype: add the function to `enemies.c`, add a switch case in `update_enemy`'s shell, add the enum value. Not in `game-logic.c`.
- New boss: add the function to `bosses.c`, add a switch case in `update_boss`'s shell. Not in `game-logic.c`.
- A function in `enemies.c` or `bosses.c` that calls a `static` helper from `game-logic.c` is a regression — either move the helper to `game-logic-internal.h` deliberately, or rethink the call.
- `game-logic-internal.h` must not be included from `main.c` or anywhere outside the game-logic group. Including it in tests is allowed only if a test legitimately needs the internal seam (currently none do).
- Bank pressure: if `enemies.c` or `bosses.c` exceeds its bank's budget, that file gets its own `#pragma bank N` and its dispatched functions get `BW_BANKED`. The shell dispatch in `game-logic.c` is unchanged; the macro makes the move local.
