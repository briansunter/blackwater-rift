# ADR 0010 — Bomb mechanic replaces the Anchor Pod

Status: Accepted (2026-07-14)

## Context

The original design document describes an Anchor Pod that launches, recalls, blocks bullets, and changes mount position. The shipped implementation pivoted to a simpler bomb mechanic: the default A button fires/charges, the default B button detonates a bomb, and the alternate layout swaps those roles. The ROM has no live Pod object or Pod upgrade state.

Leaving the old design as if it were current makes the controls, object-pool vocabulary, audio enum, and completion checklist contradict the code and tests.

## Decision

The bomb mechanic is the current product contract. `CONTEXT.md`, `README.md`, the ROM, and automated tests describe the shipped behavior. The Anchor Pod passages in `specification.md` remain as historical design material, but are explicitly marked as superseded and are not acceptance criteria for the current ROM.

The default controls are:

- A tap/hold/release: fire and charge the primary weapon.
- B: detonate a stocked screen-clearing bomb.
- Options can swap the A/B roles.

## Consequences

- Pool and SFX APIs no longer carry unused Pod enum values.
- Bomb stock is run state, capped at nine, and shown in the HUD.
- Future work that restores a drone mechanic must be a new product decision, with a new object/state contract and updated tests/docs.
- The historical specification remains useful for design rationale, but contributors must consult the current context and ADR set before implementing Pod-era text.

