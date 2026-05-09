# ADR 0003 — Object pool uses generational handles, not raw slot indices

Status: Accepted (2026-05-08)

## Context

`specification.md` §43.1 mandates a fixed-size object pool but doesn't say how callers refer to objects across frames. The pool (`bw_pool[BW_POOL_CAP]` in `game-logic.c`) holds 64 slots that are constantly recycled: enemies spawn and die, the player respawns, the boss is created and freed at scene transitions.

`bw_game.player` and `bw_game.boss` (`game-logic.h:243-244`) need to outlive any individual pool slot — they're read every frame, persist across `bw_start_stage`, and survive death/respawn. If a stale reference is dereferenced after a slot has been recycled into a different object type, the bug is silent (wrong `BWObject` is read or mutated) and only manifests as confusing gameplay.

## Decision

**A `BWHandle` is a packed `{slot, generation}` pair** stored as `uint16_t`: low byte = slot index, high byte = generation, with generation `0` reserved as the null sentinel (`game-logic.h:175-182`).

Every despawn bumps `bw_pool_gen[slot]` (`game-logic.c:404-405`, wrapping around `0` back to `1`). Every dereference goes through `bw_pool_alive` and `bw_pool_object_for(handle)` which compares the handle's generation to the slot's current generation (`game-logic.c:411-415`). A mismatched generation is treated as null — the caller gets back nothing, no crash.

## Consequences

Positive:

- Stale handles fail loud-but-safe: a despawned-then-recycled slot doesn't masquerade as the original object. The compare-and-skip pattern at `game-logic.c:454, 515, 688, 754, 769, 782` only does work if the entity is still the one the caller asked about.
- `bw_game.player` and `bw_game.boss` can be plain fields — no special "did this scene transition invalidate them?" bookkeeping at call sites.
- Tests can hold handles across frames without flakiness.

Negative / costs:

- Every dereference is two array lookups (`alive`, `gen`) plus a compare, not a single index.
- 16-bit handles cost twice as much as a `uint8_t` slot index. With ~64 slots and a handful of long-lived handles, the absolute cost is small, but the principle is real.
- Generation bookkeeping on every free, plus the `gen == 0 → 1` wraparound branch.

## Alternatives considered

- **B. Raw `uint8_t` slot indices.** Rejected: silent use-after-free is the default failure mode. Either every caller adds its own "is this still the same object?" guard (which is what generations encode anyway), or stale references corrupt gameplay invisibly.
- **C. Pointers into the pool.** Rejected: same hazard as raw indices, plus no portability — pointers don't survive the kind of memcpy-style state save we may want later.

## Enforcement

Never index `bw_pool[]` directly from callers — go through the `bw_pool_*_for(handle)` accessors (`game-logic.c:420-435`). New code that wants a long-lived reference to a pool object should store a `BWHandle`, not a slot index. If a function takes a slot index argument, it's an internal-to-pool helper; if it takes a `BWHandle`, it crosses the boundary and must validate generation before dereferencing.
