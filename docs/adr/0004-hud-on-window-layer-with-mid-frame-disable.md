# ADR 0004 — HUD lives on the window layer, disabled mid-frame to expose the scrolling BG

Status: Accepted (2026-05-08)

## Context

The HUD occupies the top 16 pixels (`BW_HUD_TILES_H = 2` tiles, `specification.md` §14.1). The play area below it uses the original 30 Hz logical scroll cadence via `SCY_REG = bw_game.scroll_y` (one integer-pixel step per two 60 Hz render frames); moving sprites are interpolated on the intervening render frame. The naive sprite-based HUD would burn ~10–20 of the 40 OAM slots permanently — and the sprite budget (`BW_MAX_RENDER_SPRITES = 40`) is the binding constraint of the entire game (§3.2 active object limits).

We need a way for the HUD to stay pinned at the top while the BG scrolls underneath.

## Decision

**The HUD is drawn onto the GB window layer; an LCD STAT (LYC) interrupt disables the window at scanline 16 to expose the scrolling BG below.**

Mechanism (`main.c:89-105`, `main.c:189-191`):

- HUD content is written via `set_win_tiles` (wrapped as `draw_win_text`).
- The VBL handler runs `SHOW_WIN` and sets `LYC_REG = PLAY_SPLIT_SCANLINE` (= 16).
- When the LCDC reaches line 16, the LCD STAT/LYC interrupt fires `HIDE_WIN`, hiding the window for the remainder of the frame.
- Lines 0–15: window visible → HUD shows. Lines 16–143: window hidden → scrolled BG shows.
- `SCY_REG` can be updated freely; the HUD is on the window and is unaffected by `SCY/SCX`.

## Consequences

Positive:

- Zero sprite cost. The full 40-OAM budget stays available for player, bullets, enemies, pickups, and bosses.
- HUD updates are tile writes (`set_win_tiles`), not per-frame OAM rebuilds.
- Scrolling logic stays naive: bump `SCY_REG`, no per-line bookkeeping.

Negative / costs:

- Two interrupt handlers (`add_VBL`, `add_LCD`) must stay tight — anything slow on the LCD STAT path delays `HIDE_WIN` past line 16 and the HUD bleeds into the play area.
- Window and BG share VRAM tile data, so HUD font tiles and play-area tiles compete for the same 256-tile space (see the `FONT_BASE 32` / `BG_TILE_COUNT 14` / `LOGO_BASE 180` partition in `main.c:8-15`).
- Anyone debugging "why is my HUD missing on certain scenes" needs to know that `WY_REG = 144` in `reset_bkg_scroll` parks the window off-screen during transitions, and that `SHOW_WIN` is re-armed every VBL.

## Alternatives considered

- **Sprite HUD.** Each digit/letter is an OAM entry. Simpler, no interrupts, but eats 10–20 sprite slots permanently from a budget that's already tight. Rejected.
- **BG-only HUD with an LYC-driven SCY split.** HUD lives in BG rows 0–1; LCD STAT at line 16 swaps `SCY_REG` from 0 to `scroll_y`. Equivalent in sprite cost, but requires writing `SCY` from inside the interrupt every frame (more fragile) and complicates the BG tilemap layout (HUD rows overlap with the area BG scrolls into). Rejected as more brittle.

## Future enhancement: smoother emulator presentation

The browser can look smoother than an accurate desktop emulator even though both run the same ROM. Its canvas renderer blends each frame 50/50 with the previous frame, while its emulator loop is presented through a 60 Hz `requestAnimationFrame` clock. This masks the repeated position produced by the 30 Hz logical scroll. mGBA follows the Game Boy's approximately 59.73 Hz timing more closely, so a modern 60 Hz display can expose both the repeated scroll position and periodic frame-pacing judder. An emulator reporting 60 FPS therefore does not imply 60 distinct background positions.

Investigate these options in order:

1. **Emulator-only temporal filtering.** Keep mGBA interframe blending enabled and evaluate its bundled Motion Blur shader around `0.5`, matching the browser's equal current/previous-frame blend. This preserves gameplay speed and ROM behavior, but adds visible ghosting and depends on emulator configuration.
2. **Ship a recommended mGBA profile or shader.** If the built-in filter is insufficient, create and document a project-owned shader that reproduces the browser palette blend. Keep it optional; the ROM must remain usable in unconfigured emulators and on hardware.
3. **Revisit ROM scroll cadence only as a design change.** Original Game Boy `SCY` accepts whole pixels, so one pixel every two display frames cannot become 60 distinct positions at the same average speed. Scrolling one pixel every frame would double visual speed; extending stage maps can preserve stage duration and encounter timing, but cannot preserve both the existing visual speed and unique 60 Hz positions. Treat that as a pacing redesign, not a performance fix.

Acceptance should compare a long stage segment in the browser, stock mGBA, filtered mGBA, and—if available—real DMG/Pocket hardware. Judge motion clarity, ghosting, input latency, and stable gameplay speed separately.

## Enforcement

Don't write HUD content via `set_bkg_tiles` — it's `set_win_tiles` (or `draw_win_text`). Don't increase `BW_HUD_TILES_H` without updating `PLAY_SPLIT_SCANLINE` and verifying the LYC handler still fires before the play area starts. Anyone adding new interrupt work must measure that `HIDE_WIN` still happens within the line-16 HBlank window.
