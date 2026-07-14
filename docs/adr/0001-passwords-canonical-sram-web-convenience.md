# ADR 0001 — Passwords are the canonical save; SRAM is web-shell convenience

Status: Accepted (2026-05-08)

## Context

The cartridge is built with header byte `0x148 = 0x03` (MBC1 + 8 KB SRAM + battery), so the hardware *can* hold a battery-backed save. The web shell (`src-web/save-store.js`) reads `instance.getCartridgeSaveRam()` after every cartridge-RAM write and persists the bytes to `localStorage` — so a browser player gets a transparent autosave.

But the design spec (`specification.md` §28) explicitly says:

> The game should use a simple password system instead of battery save.

…and `password.c` implements a 12-character password in the `WISP-XXX-XXX` format (`WISP-2D7-K9M`) covering `{stage, difficulty, lives, weapon, weapon power, speed, Rift Medals}`.

Two coherent ways to read this configuration: SRAM is an authoritative parallel save, or SRAM is a web-only convenience layered on top of a password-canonical design. They lead to different futures.

## Decision

**The password is the canonical save format.** SRAM is a web-shell convenience that must never carry progression state a password cannot express.

Concretely:

- The cart stays `0x03` (MBC1 + RAM + battery) so the web emulator can autosave between sessions without prompting.
- Anything written into SRAM must be **reproducible from a password** — i.e. SRAM may cache the current run's "soft" state (in-stage scroll position, partial weapon power, current lives within a stage), but the moment the player completes a stage the canonical record of that progression is the password.
- On real hardware, on first visit, and after `localStorage` is cleared, **passwords alone must be sufficient** to resume any progression that matters.
- New persistent state (unlocks, completion flags, leaderboard records, replay data) requires either expanding the password schema or being explicitly out-of-scope for save semantics — it must not silently land in SRAM only.
- The current compact schema does not encode the Boss Trial or Sound Test unlock flags; those remain session-local until a future schema decision adds them.

## Consequences

Positive:

- Honours the spec's "feels like a lost Game Boy cartridge" tone.
- Real-hardware play remains viable forever.
- The SRAM adapter remains available for emulator RAM writes, while the current ROM keeps passwords as its only working progression save path.
- Keeps the password schema as the single forcing function for "what counts as progression."

Negative / costs:

- We carry the `0x03` cart-type complexity (SRAM, battery flag) even though the on-cart ROM uses passwords. A future audit might mistake SRAM for the source of truth.
- Any feature that wants richer save semantics (replays, per-stage best times, ghost data) hits the password schema first and has to argue for an expansion — friction by design.
- Web players and cartridge players are not strictly equivalent: the web player's experience between sessions is smoother. We accept this asymmetry.

## Alternatives considered

- **B. SRAM canonical, passwords are an offline fallback.** Rejected: passwords would become lossy snapshots of richer state; would diverge web and cartridge players' worlds; would also slowly drift the cartridge experience into "real save = web only" territory.
- **C. Drop SRAM entirely (cart type `0x01`).** Rejected: cleanest mental model but kills the no-friction web autosave that already works. The asymmetry from option A is a feature, not a bug; option C overcorrects.

## Enforcement

Any change that adds writes to cartridge RAM or extends `save-store.js` must answer: "Is this state recoverable from a password? If not, why is it allowed to live only in SRAM?" If the answer is "it's not recoverable and we're OK with web/cartridge divergence," that's a new ADR, not an incremental change.
