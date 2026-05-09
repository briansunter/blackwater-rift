# ADR 0002 — Game logic is portable C99; GBDK and hardware I/O are isolated to `main.c`

Status: Accepted (2026-05-08)

## Context

GBDK-2020 + SDCC is the only path to a real Game Boy ROM, but it's a slow, awkward build target for unit tests: there's no host-runnable test runner, and the only way to exercise behavior is to run the full ROM in an emulator. We already have `test/rom-smoke.test.mjs` for end-to-end smoke checks, but most logic — password encoding, scene transitions, object pool lifecycles, terrain generation, scoring — wants tight, host-runnable tests.

`src-rom/game-logic.c` is 2,000+ lines and growing. If it pulls in `<gb/gb.h>` or any GBDK type, it can only ever be tested through the emulator.

## Decision

**`src-rom/game-logic.c` and `src-rom/password.c` are portable C99 with no GBDK dependencies.** All GBDK headers (`<gb/gb.h>`, `<gb/hardware.h>`, `gbdk/*`) and all hardware register access live in `src-rom/main.c`. Tests in `test/c/` link the logic files against host `cc` (`make test-c`) and exercise them directly.

Concretely:

- `BW_BANKED` and `BW_PASSWORD_BANKED` are macros that expand to `BANKED` under SDCC and to nothing under the host compiler (`game-logic.h:6-17`). Bank attributes are an SDCC-only concept; the host compiler never sees them.
- Test-only helpers (`bw_test_collect_pickup`, `bw_test_spawn_enemy`, etc.) are exposed inside `#ifndef __SDCC` (`game-logic.h:277-288`). They are part of the public header but only compile on the host.
- `main.c` calls `bw_update`, `bw_collect_sprites`, `bw_build_bg*`, `bw_format_hud`, `bw_consume_sfx`, etc. — a narrow surface — and is the only file that touches VRAM, OAM, scanline interrupts, or `LCDC`/`BGP`.

## Consequences

Positive:

- Logic changes can be iterated on in milliseconds (`make test-c`), not seconds (build ROM + boot emulator + drive frames).
- Refactoring is safe: the test suite catches regressions in scene transitions, password round-trips, and pool exhaustion before they ever reach the ROM.
- Onboarding agents/humans don't need GBDK installed to work on game rules.

Negative / costs:

- `game-logic.c` cannot use any GBDK convenience (no `set_sprite_data`, no `joypad()`, no `BANKREF`). It must define its own input struct (`BWInput`) and sprite-emit struct (`BWSpriteEntry`).
- The header carries `#ifndef __SDCC` islands of test-only API, which is mildly ugly.
- A `BW_BANKED` macro hides bank assignment from anyone reading the header without context.

## Alternatives considered

- **B. Write game logic against GBDK directly, test only through the emulator.** Rejected: the emulator-driven smoke test is fine for golden-path checks but too slow and too coarse for the ~2k lines of state-machine logic we have. We'd stop writing tests.
- **C. Mock GBDK headers on the host.** Rejected: the surface area of GBDK is large and shimming it is more work than just keeping logic portable.

## Enforcement

Any `#include <gb/...>` or `#include <gbdk/...>` outside `main.c` is a regression. New rendering or hardware I/O belongs in `main.c`, called from logic via a narrow function on `bw_*`. If a logic change *requires* a GBDK type to express itself, that's a design smell — the logic probably wants a portable abstraction instead.
