# ADR 0008 — Stage terrain rules stay as hand-authored bitmath in C, factored per-stage

Status: Accepted (2026-05-08)

## Context

`stage_base_tile_at(stage, x, row) → BWTile` (`game-logic.c:282–327`) decides which tile sits at every `(x, row)` cell of every stage. Today it's ~45 lines of inline bitmath: a giant if-else over `stage`, with each branch using stage-specific expressions on `band = row & 31`, `wobble = (row + x*3) & 15`, and similar modular constructions.

The function is **already deep** in the LANGUAGE.md sense — a tiny interface (three integers in, one tile out) hides the geometry of six entire stages. The cost-per-line of leverage is excellent.

The Explore agent that produced this candidate framed the function as "opaque bitmath, hard for designers to tweak" and proposed moving it to a stage data table interpreted by a small runtime. That framing implies a particular team profile (a designer who isn't a C author) and a particular author-iteration cost (decoding bitmath is expensive).

ADR-0005 already settled the analogous question for **tile assets**: the team is AI-collaborator-heavy; agents author and modify low-level content directly in source the same way they edit any other code; introducing a separate data format and interpreter is more friction than the inline form. The stage-terrain question has the same shape.

## Decision

**Stage tile rules stay as hand-authored bitmath in C.** No data table, no interpreter, no PNG-style stage editor. The function is factored into one `stage_<N>_tile_at(x, row)` function per stage, dispatched from `stage_base_tile_at`.

```c
static uint8_t stage_0_tile_at(uint8_t x, uint16_t row) {
    uint8_t band = (uint8_t)(row & 31u);
    if ((x < 4u || x > 15u) && band < 22u) return BW_TILE_WALL;
    if ((x == 5u || x == 14u) && (band == 10u || band == 11u)) return BW_TILE_TURRET_MOUNT;
    if ((x == 9u || x == 10u) && band == 18u) return BW_TILE_HAZARD;
    if ((x == 7u || x == 12u) && band == 26u) return BW_TILE_DESTRUCTIBLE;
    return BW_TILE_WATER;
}

static uint8_t stage_base_tile_at(uint8_t stage, uint8_t x, uint16_t row) {
    if (x == 0u || x == 19u) return BW_TILE_WALL;  /* shared border */
    switch (stage) {
        case 0: return stage_0_tile_at(x, row);
        case 1: return stage_1_tile_at(x, row);
        case 2: return stage_2_tile_at(x, row);
        case 3: return stage_3_tile_at(x, row);
        case 4: return stage_4_tile_at(x, row);
        default: return stage_5_tile_at(x, row);
    }
}
```

The per-stage functions stay in `game-logic.c` for now — this is ~50 lines of code split across 6 small functions, not enough mass to warrant its own file. If stage count or per-stage rule complexity grows materially, move them to a `stages.c` following the pattern of ADR-0007.

## Consequences

Positive:

- **Per-stage locality.** "What does stage 3 look like?" → `stage_3_tile_at`. Each stage's rules are findable by name; the giant if-else dissolves.
- **No new authoring surface.** Adding stage 7 = adding `stage_6_tile_at` (zero-indexed) and one switch case. No data format to learn, no interpreter to extend.
- **Shared border (`x == 0 || x == 19 → WALL`) is named once** in the dispatcher, not duplicated across six branches.
- **The decision is now defended.** ADR-0005's reasoning about hand-authored low-level content is extended to stage rules; future agents won't keep re-proposing data tables.

Negative / costs:

- **Bitmath remains opaque to readers who think in pixels-on-canvas.** Same cost ADR-0005 accepted for tiles. A reader learning the codebase has to understand `band` and `wobble` as patterns rather than inferring stage shape from a picture.
- **No visual stage editor, ever, under this ADR.** If the project grows to a scale where dedicated artists or designers are iterating on stages without writing C, this ADR needs to be revisited.

## Alternatives considered

- **B — Stage data table + small interpreter.** Each stage becomes a `BWStageLayout` struct of rules (probability bands, modular conditions, special-tile placements); a runtime interprets the struct against `(x, row)`. Rejected: the interpreter would have to express the same modular bitmath the C code expresses today, in a more verbose, less compositional form. Same rejection as ADR-0005's `png2asset` discussion — the format and runtime cost more than they save for content this team authors in code.
- **B' — Per-stage data files** (one PNG-or-text file per stage, parsed at build time into C). Rejected for the same reason, plus the build-pipeline cost ADR-0005 already declined to take on.
- **Status quo (no per-stage split).** Rejected: the ~45-line monolith hides which lines belong to which stage. The per-stage function split is mechanical and gives navigability for free.
- **Inline per-stage helper macros** (`#define STAGE0_RULES …`) instead of functions. Rejected: macros expand at every call site, hide the `band`/`wobble` locals, and aren't debuggable. Functions are strictly better here.

## Enforcement

- New stage: add `stage_<N>_tile_at(x, row)` in `game-logic.c`, add a switch case in `stage_base_tile_at`. Do not add stage logic to the dispatcher itself.
- Shared rules (the `x == 0 || x == 19 → WALL` border, anything else genuinely common) live in the dispatcher, not duplicated per stage.
- Proposing a data-table replacement: only with a new ADR superseding this one, and with a concrete trigger (designer joining the team without C, stage count clearing some threshold the team agrees on, or per-stage rule complexity outgrowing what the bitmath form readably expresses).
- If the per-stage functions outgrow their file (rough threshold: 200+ lines of stage code, or stages requiring helpers other parts of `game-logic.c` don't use), move them to `stages.c` per ADR-0007's actor-file pattern. That move is mechanical — co-bank with `game-logic.c`, expose any newly shared helpers via `game-logic-internal.h` — and doesn't require a new ADR.
