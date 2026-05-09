# ADR 0006 — Scene transitions are centralized: handlers return `BWScene`, dispatcher is the only writer

Status: Accepted (2026-05-08)

## Context

`bw_game.scene` (a `BWScene` enum: `SPLASH`, `TITLE`, `OPTIONS`, `STAGE_SELECT`, `STAGE_INTRO`, `PLAY`, `PAUSE`, `STAGE_CLEAR`, `PASSWORD`, `GAME_OVER`, `ENDING`) was being written from ~24 sites across `game-logic.c`, in three clusters:

1. **Trivial inline writes** in per-scene update functions (`update_title`, `update_options`, `update_stage_select`, `update_password`, `update_game_over`) — mostly `bw_game.scene = BW_SCENE_TITLE` for back-out transitions.
2. **Lifecycle helpers** (`bw_start_main`, `bw_start_practice`, `bw_start_boss_trial`, `bw_start_stage`, `bw_continue_stage`, `enter_password_scene`, `enter_practice_select`) that did setup work — reset pool, scroll, lives, timers — and concluded by setting `bw_game.scene` themselves.
3. **Gameplay-driven transitions** deep inside `update_play` and its callees — `BW_SCENE_GAME_OVER` from death/collision (line 586), `BW_SCENE_ENDING` from boss completion (lines 1411, 1420), `BW_SCENE_PASSWORD` / `BW_SCENE_STAGE_CLEAR` from stage completion (1430, 1432), `BW_SCENE_PAUSE` from input (1462).

This made the scene graph un-greppable: answering "what scenes can reach `TITLE`?" or "what triggers a transition into `GAME_OVER`?" required reading the whole file. Tests could not verify a transition decision without running a full update tick and inspecting `bw_game.scene` after the fact.

## Decision

**`bw_game.scene` is written in exactly one place: the dispatcher in `bw_update`.** Every other site that wants to cause a transition does so by *returning* a `BWScene` value.

Concretely:

- **Every per-scene update function** has signature `BWScene update_X(uint8_t mask)` and returns the next scene. Returning the current scene means "stay." This includes scenes whose tick logic was previously inlined in the dispatcher: `update_stage_intro`, `update_pause`, `update_stage_clear`, `update_ending` are extracted into their own functions.
- **Lifecycle helpers** (`bw_start_main`, `bw_start_practice`, `bw_start_boss_trial`, `bw_start_stage`, `bw_continue_stage`, `enter_password_scene`, `enter_practice_select`) return `BWScene` instead of `void` and return the target scene rather than writing to `bw_game.scene`. Handlers chain them naturally: `return bw_start_main(bw_game.difficulty);`.
- **Deep gameplay-driven transitions** inside `update_play` use a `BWScene pending_scene` field on `BWGame` as a play-internal staging slot. `update_play` initializes `bw_game.pending_scene = BW_SCENE_PLAY` at its top, lets nested code (collision callbacks, boss logic, level-completion checks) write `pending_scene` instead of `scene`, and returns `bw_game.pending_scene` at the bottom. Only `update_play` and its callees may touch `pending_scene` — it is an internal seam, not part of the external interface, even though the field lives on `BWGame` for storage convenience.
- **The dispatcher** reduces to a switch on `bw_game.scene` that calls the matching `update_X(mask)` and writes the returned value back to `bw_game.scene`. It is the only writer of `scene` in the entire codebase.

## Consequences

Positive:

- **Locality of the scene graph.** All transitions out of any scene are visible in that scene's `update_X` function. The full graph is the union of return statements across `update_*`.
- **Testability of transitions.** A test can call `update_title(mask)` directly and assert the returned `BWScene` without running a full tick or inspecting global state. Mid-tick play transitions can be probed by reading `bw_game.pending_scene` after running `update_play` partway (e.g. just collision resolution).
- **Lifecycle helpers express their effect at the type level.** The return type tells you a helper transitions; a `void` helper provably doesn't.
- **The dispatcher is uniform.** Every scene has exactly one `update_*` function; no special-case inline cases remain.

Negative / costs:

- **`BWGame` gains one field (`pending_scene`)** with an invariant that lives in a comment ("only `update_play` and its callees may write this"). Discipline-enforced, not type-enforced.
- **Every lifecycle-helper call site changes** — handlers must `return` the helper's result rather than calling it for side effect.
- **Four extracted update functions** (`update_stage_intro`, `update_pause`, `update_stage_clear`, `update_ending`) cost a small amount of code over inlined dispatcher cases.
- **The "stay on current scene" idiom** (`return bw_game.scene;`) is mildly awkward — a sentinel like `BW_SCENE_KEEP` would read more clearly but adds an enum value that exists only as a return convention, not as an actual scene state. Rejected for the awkwardness.

## Alternatives considered

- **Half-centralize (b): convert only the trivial inline writes; leave lifecycle helpers and deep play-update transitions writing scene directly, with a comment that this is intentional.** Rejected: leaves a half-applied rule that's worse than either pure option — readers can't trust that "dispatcher writes scene" is the rule.
- **Don't refactor (c): document the current three-cluster pattern as deliberate.** Rejected: the test-impact win is real (currently transition decisions can only be verified by inspecting global state after a full tick), and the locality improvement is meaningful.
- **Discriminated transition struct (ii): handlers return `{kind, target, setup_payload}` and the dispatcher invokes lifecycle helpers based on the payload.** Rejected: the lifecycle helpers vary in nontrivial ways (`bw_start_main` vs `bw_start_practice` vs `bw_start_boss_trial` reset different state); encoding the variation as data is just a function table in disguise. Keep the variation in real C functions.
- **Thread `BWScene` returns through every collision/play callee (β) instead of using a `pending_scene` field.** Rejected: ripples a return value through the entire play subsystem to solve a problem that lives at 5 sites.
- **Static `request_play_transition()` helper** instead of bare `pending_scene` field. Rejected as over-engineering for a single-file invariant; revisit if the play subsystem ever spans multiple files.
- **`BW_SCENE_KEEP` sentinel for "stay."** Rejected: introduces an enum value that exists only as a return convention; `return bw_game.scene;` is clear enough.

## Enforcement

- `bw_game.scene = …` during a tick may appear in exactly one location: the assignment at the end of `bw_update`'s dispatch switch. The single exception is `bw_init`'s initial cold-setup assignment (`bw_game.scene = BW_SCENE_TITLE`), which is initialization, not a transition. A grep that finds any other site is a regression.
- Any lifecycle helper that transitions a scene (`bw_start_main`, `bw_start_practice`, `bw_start_boss_trial`, `bw_start_stage`, `bw_continue_stage`, `start_boss_trial_stage`, `enter_password_scene`, `enter_practice_select`) returns the target scene and **does not** write `bw_game.scene`. Callers — update handlers chain via `return bw_start_X(…);`; tests assign explicitly via `bw_game.scene = bw_start_X(…);`.
- `bw_game.pending_scene` may be written only by `update_play` and functions reachable from it (`player_dies`, `update_stage_flow`). Other scenes' update functions return `BWScene` directly and do not touch `pending_scene`.
- Adding a new scene means adding both a `BWScene` enum value and an `update_<name>` function returning `BWScene`. The dispatcher's switch must cover it.
