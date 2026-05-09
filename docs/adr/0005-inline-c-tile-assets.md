# ADR 0005 — Tile assets are hand-authored as inline C arrays, not generated from PNG

Status: Accepted (2026-05-08)

## Context

The standard GBDK-2020 asset pipeline is `png2asset`: artists draw tiles in an image editor, a Python tool converts PNG → 2-bit tile data → C source. It's the canonical recommendation in the GBDK ecosystem and in the `gbdk-2020` skill in this repo.

Blackwater Rift's content is small, monochrome, silhouette-driven, and includes a lot of UI/font/HUD tiles that are easier to express as patterns than to paint. The team is also AI-collaborator-heavy — agents author and modify tiles directly in source the same way they edit any other code.

## Decision

**Tile data lives as hand-authored hex byte arrays in `src-rom/assets.c`**, using `TILE2`/`TILE8` macros (`assets.c:7-8`) to make 8×8 layouts readable. Each tile carries an inline `/* name */` comment. The whole asset blob is parked in ROM bank 3 (`#pragma bank 3` at `assets.c:1`) and exposed to other banks via `BANKREF(...)` declarations.

There is no `png2asset` step in the build. The `Makefile` compiles `src-rom/*.c` with `lcc` and that's it.

## Consequences

Positive:

- Zero build-tool dependency. No Python, no `png2asset` binary, no PNG inputs to source-control alongside their generated outputs.
- Tiles diff cleanly in git. A one-pixel change is one hex digit, not a binary blob.
- Comments live next to the bytes they describe (`/* water */`, `/* hazard */`, `/* gate */`).
- AI agents can author or modify tiles directly without a roundtrip through an image editor.
- The smoke test (`test/rom-smoke.test.mjs:14-22`) can lift tile bytes back out of source via regex (`parseTileRows`) and verify counts, pixel densities, and structural invariants. With a PNG pipeline, the tests would have to parse generated C or the PNGs themselves.

Negative / costs:

- No visual editor. A new tile is hand-written hex; getting a recognizable silhouette right takes a few iterations.
- Not friendly to human artists who think in pixels-on-canvas rather than in 16 hex bytes.
- The `TILE2`/`TILE8` macros are project-local conventions a newcomer must learn before reading `assets.c`.

## Alternatives considered

- **`png2asset` PNG pipeline.** Rejected: adds a Python toolchain and a PNG-vs-generated-C source-of-truth question, and the smoke tests would have to follow. Not worth it for an art budget that's mostly silhouettes and font tiles.
- **External tile editor with custom export.** Rejected: more moving parts, no clear win over inline C for this scale of content.

## Enforcement

New tiles go in `assets.c` as `TILE2(...)` or `TILE8(...)` rows with a descriptive comment. If the asset budget grows past what's comfortable to hand-author (rough threshold: a couple of full backgrounds with painted detail), revisit this ADR — that's when `png2asset` starts to pay off. Don't introduce a PNG step for one or two tiles; either author them inline or write a new ADR superseding this one.
