#include <gb/gb.h>
#include <gb/hardware.h>
#include <stdint.h>
#include <string.h>
#include "assets.h"
#include "game-logic.h"

#define BG_TILE_COUNT 14u
#define FONT_BASE 32u
#define FONT_COUNT 44u
#define SPRITE_BASE 96u
#define SPRITE_TILE_COUNT 84u
#define LOGO_BASE 180u
#define LOGO_TILE_COUNT 44u
#define DECO_BASE 224u
#define DECO_TILE_COUNT 8u
#define TILE_LOAD_CHUNK 8u
#define PLAY_BG_TILES_H (BW_SCREEN_TILES_H + 1u)
#define PLAY_SPLIT_SCANLINE (BW_HUD_TILES_H * 8u)

/* Per-letter offsets into title_logo_tiles[] (4 tiles per letter, TL,TR,BL,BR). */
#define LOGO_B  0u
#define LOGO_L  4u
#define LOGO_A  8u
#define LOGO_C 12u
#define LOGO_K 16u
#define LOGO_W 20u
#define LOGO_T 24u
#define LOGO_E 28u
#define LOGO_R 32u
#define LOGO_I 36u
#define LOGO_F 40u

/* Decoration tile indices (relative to DECO_BASE). */
#define DECO_FILL  0u
#define DECO_DITHER 1u
#define DECO_WAVE_A 2u
#define DECO_WAVE_B 3u
#define DECO_BAR_TOP 4u
#define DECO_BAR_BOT 5u
#define DECO_DOT   6u
#define DECO_DBAR  7u

#define BGP_NORMAL  0xE4u
#define BGP_INVERT  0x1Bu

static uint8_t bg_map[BW_SCREEN_TILES_W * PLAY_BG_TILES_H];
static BWSpriteEntry sprite_entries[BW_MAX_RENDER_SPRITES];
static uint8_t play_bg_stage = 0xffu;
static uint8_t play_bg_full = 1u;
static uint8_t play_bg_escape;
static uint8_t vent_active;
static uint8_t play_bg_boss = 0xffu;
static uint8_t play_bg_scroll_tile = 0xffu;
static uint8_t play_patch_x[BW_TERRAIN_PATCH_MAX];
static uint8_t play_patch_row[BW_TERRAIN_PATCH_MAX];
static uint8_t play_last_sprite_count = 0u;
static uint8_t ui_last_scene = 0xffu;
static uint8_t ui_last_choice = 0xffu;
static uint8_t ui_last_option = 0xffu;
static uint8_t ui_last_stage = 0xffu;
static uint8_t ui_last_selected_stage = 0xffu;
static uint8_t ui_last_difficulty = 0xffu;
static uint8_t ui_last_layout = 0xffu;
static uint8_t ui_last_lives = 0xffu;
static uint8_t ui_last_continues = 0xffu;
static uint8_t ui_last_password_mode = 0xffu;
static uint8_t ui_last_password_cursor = 0xffu;
static uint8_t ui_last_password_error = 0xffu;
static char ui_last_password_char = 0;
static uint32_t ui_last_score = 0xffffffffu;
static uint8_t tile_load_buffer[TILE_LOAD_CHUNK * 16u];

static const char *const ui_stage_names[BW_STAGE_COUNT] = {
    "SUNKEN DOCKS",
    "GLASS REEF",
    "BONE CANAL",
    "ASH FLATS",
    "NIGHT RELAY",
    "RIFT HEART"
};

static const char *const ui_difficulty_names[3] = {
    "CADET",
    "PILOT",
    "ACE"
};

static void reset_bkg_scroll(void) {
    move_bkg(0u, 0u);
    WY_REG = 144u;
}

static void hud_window_vbl(void) {
    LYC_REG = PLAY_SPLIT_SCANLINE;
    SHOW_WIN;
}

static void hud_window_lcd(void) {
    HIDE_WIN;
}

static void install_hud_window(void) {
    hud_window_vbl();
    STAT_REG |= STATF_LYC;
    add_VBL(hud_window_vbl);
    add_LCD(hud_window_lcd);
    set_interrupts(VBL_IFLAG | LCD_IFLAG);
    enable_interrupts();
}

static uint8_t font_tile_for(char c) {
    if (c >= 'A' && c <= 'Z') return (uint8_t)(FONT_BASE + (uint8_t)(c - 'A'));
    if (c >= '0' && c <= '9') return (uint8_t)(FONT_BASE + 26u + (uint8_t)(c - '0'));
    if (c == ':') return FONT_BASE + 37u;
    if (c == '-') return FONT_BASE + 38u;
    if (c == '@') return FONT_BASE + 42u;
    if (c == '>') return FONT_BASE + 43u;
    return FONT_BASE + 36u;
}

static const int8_t bw_bob_table[16] = {
    0, 1, 2, 3, 3, 2, 1, 0, -1, -2, -3, -3, -2, -1, 0, 0
};

static void place_ship_sprite(uint8_t sx, uint8_t sy) {
    set_sprite_tile(0u, (uint8_t)(SPRITE_BASE + 1u));
    set_sprite_tile(1u, (uint8_t)(SPRITE_BASE + 2u));
    set_sprite_prop(0u, 0u);
    set_sprite_prop(1u, 0u);
    move_sprite(0u, sx, sy);
    move_sprite(1u, sx, (uint8_t)(sy + 8u));
}

static void copy_asset_tiles(const uint8_t *source, uint8_t loaded, uint8_t chunk) __critical {
    uint8_t i;
    uint8_t total;
    uint16_t source_offset;
    total = (uint8_t)(chunk << 4);
    source_offset = (uint16_t)loaded << 4;
    SWITCH_ROM(3u);
    for (i = 0u; i < total; i++) tile_load_buffer[i] = source[source_offset + i];
    SWITCH_ROM(1u);
}

static void load_tile_block(uint8_t dest, uint8_t count, const uint8_t *source, uint8_t sprite_tileset) {
    uint8_t loaded;
    uint8_t chunk;
    loaded = 0u;
    while (loaded < count) {
        chunk = (uint8_t)(count - loaded);
        if (chunk > TILE_LOAD_CHUNK) chunk = TILE_LOAD_CHUNK;
        copy_asset_tiles(source, loaded, chunk);
        if (sprite_tileset) set_sprite_data((uint8_t)(dest + loaded), chunk, tile_load_buffer);
        else set_bkg_data((uint8_t)(dest + loaded), chunk, tile_load_buffer);
        loaded = (uint8_t)(loaded + chunk);
    }
}

static void load_initial_tiles(void) {
    load_tile_block(0u, BG_TILE_COUNT, bg_tiles, 0u);
    load_tile_block(FONT_BASE, FONT_COUNT, font_tiles, 0u);
    load_tile_block(SPRITE_BASE, SPRITE_TILE_COUNT, sprite_tiles, 1u);
    load_tile_block(LOGO_BASE, LOGO_TILE_COUNT, title_logo_tiles, 0u);
    load_tile_block(DECO_BASE, DECO_TILE_COUNT, title_deco_tiles, 0u);
}

static void clear_screen(uint8_t tile) {
    uint16_t i;
    reset_bkg_scroll();
    for (i = 0u; i < (uint16_t)(BW_SCREEN_TILES_W * BW_SCREEN_TILES_H); i++) bg_map[i] = tile;
    set_bkg_tiles(0, 0, BW_SCREEN_TILES_W, BW_SCREEN_TILES_H, bg_map);
    play_bg_full = 1u;
}

static uint8_t text_to_tiles(uint8_t x, const char *text) {
    uint8_t i;
    i = 0u;
    while (text[i] && (uint8_t)(x + i) < BW_SCREEN_TILES_W) {
        bg_map[i] = font_tile_for(text[i]);
        i++;
    }
    return i;
}

static void draw_text(uint8_t x, uint8_t y, const char *text) {
    set_bkg_tiles(x, y, text_to_tiles(x, text), 1u, bg_map);
}

static void draw_win_text(uint8_t x, uint8_t y, const char *text) {
    set_win_tiles(x, y, text_to_tiles(x, text), 1u, bg_map);
}

static void draw_center(uint8_t y, const char *text) {
    uint8_t len;
    len = 0u;
    while (text[len] && len < 20u) len++;
    draw_text((uint8_t)((20u - len) >> 1), y, text);
}

static void apply_feedback_palette(void) {
    uint8_t pal;
    if (bw_game.scene == BW_SCENE_SPLASH || bw_game.scene == BW_SCENE_TITLE) return;
    pal = bw_game.palette_flash ? BGP_INVERT : BGP_NORMAL;
    BGP_REG = pal;
    OBP0_REG = pal;
}

static void draw_score_6(uint8_t x, uint8_t y) {
    char buf[7];
    bw_format_score_6(buf, bw_game.score);
    buf[6] = 0;
    draw_text(x, y, buf);
}

enum HudMessage { HUD_GRAZE = BW_HIT_BLOCKED + 1u, HUD_BOSS_INBOUND, HUD_PAUSED };

static void draw_hud_detail(uint8_t message) {
    char line[21];
    uint8_t i;
    uint8_t cursor;
    const char *banner;
    memset(line, ' ', 20u);
    line[20] = 0;

    static const char *const banners[] = {
        0, "BULLET", "RAMMED", "HAZARD", "BOSS", "BLOCKED", "GRAZE  50", "BOSS INBOUND", "PAUSED  START RESUME"
    };
    banner = banners[message];
    if (banner) {
        for (i = 0u; banner[i] && i < 20u; i++) line[i] = banner[i];
        draw_win_text(0u, 1u, line);
        return;
    }

    if (bw_game.boss_spawned && !bw_game.boss_defeated) {
        uint8_t segs;
        line[0] = 'B'; line[1] = 'O'; line[2] = 'S'; line[3] = 'S';
        segs = bw_boss_health_segments();
        for (i = 0u; i < 8u; i++) line[5u + i] = (i < segs) ? 'X' : '-';
        if (bw_game.graze_timer) memcpy(line + 15u, "GRAZE", 5u);
        else { line[15] = 'S'; line[16] = (char)('1' + bw_game.stage); }
        draw_win_text(0u, 1u, line);
        return;
    }

    line[0] = 'S';
    line[1] = (char)('1' + bw_game.stage);
    line[2] = ' ';
    cursor = 3u;
    for (i = 0u; ui_stage_names[bw_game.stage][i] && cursor < 20u; i++) {
        line[cursor++] = ui_stage_names[bw_game.stage][i];
    }
    draw_win_text(0u, 1u, line);
}

static const char *menu_label(uint8_t index) {
    uint8_t practice;
    uint8_t password_index;
    uint8_t boss_index;
    practice = (uint8_t)(bw_game.practice_unlocked || bw_game.highest_stage >= 2u);
    password_index = practice ? 2u : 1u;
    boss_index = (uint8_t)(password_index + 1u);
    if (index == 0u) return "GAME";
    if (practice && index == 1u) return "PRACTICE";
    if (index == password_index) return "PASSWORD";
    if (bw_game.boss_trial_unlocked && index == boss_index) return "BOSS";
    return "OPTIONS";
}

static void draw_marker(uint8_t y, uint8_t enabled) {
    draw_text(3u, y, enabled ? ">" : " ");
}

static void draw_stage_label(uint8_t y, uint8_t stage) {
    char stage_line[8];
    stage_line[0] = 'S';
    stage_line[1] = 'T';
    stage_line[2] = 'A';
    stage_line[3] = 'G';
    stage_line[4] = 'E';
    stage_line[5] = ' ';
    stage_line[6] = (char)('1' + stage);
    stage_line[7] = 0;
    draw_center(y, stage_line);
}

static void draw_big_letter(uint8_t x, uint8_t y, uint8_t letter_offset) {
    uint8_t row[2];
    row[0] = (uint8_t)(LOGO_BASE + letter_offset);
    row[1] = (uint8_t)(LOGO_BASE + letter_offset + 1u);
    set_bkg_tiles(x, y, 2u, 1u, row);
    row[0] = (uint8_t)(LOGO_BASE + letter_offset + 2u);
    row[1] = (uint8_t)(LOGO_BASE + letter_offset + 3u);
    set_bkg_tiles(x, (uint8_t)(y + 1u), 2u, 1u, row);
}

static void draw_wave_row(uint8_t y) {
    uint8_t i;
    for (i = 0u; i < BW_SCREEN_TILES_W; i++) {
        bg_map[i] = (uint8_t)(DECO_BASE + ((i & 1u) ? DECO_WAVE_B : DECO_WAVE_A));
    }
    set_bkg_tiles(0u, y, BW_SCREEN_TILES_W, 1u, bg_map);
}

static void render_splash(void) {
    static uint8_t splash_tick = 0u;
    uint8_t i;
    uint8_t pos;
    uint8_t pos2;
    uint8_t bright;
    int8_t bob;

    if (ui_last_scene != BW_SCENE_SPLASH) {
        BGP_REG = BGP_INVERT;
        clear_screen(BW_TILE_EMPTY);
        draw_center(8u, "@BSUNTER");
        draw_center(10u, "PRESENTS");
        splash_tick = 0u;
    }

    /* Two horizontal shine bars at rows 4 and 13, with bright spots sliding
     * left-to-right and right-to-left over the dither texture. */
    for (i = 0u; i < BW_SCREEN_TILES_W; i++) bg_map[i] = (uint8_t)(DECO_BASE + DECO_DITHER);
    set_bkg_tiles(0u, 4u, BW_SCREEN_TILES_W, 1u, bg_map);
    set_bkg_tiles(0u, 13u, BW_SCREEN_TILES_W, 1u, bg_map);

    pos = (uint8_t)((splash_tick >> 2) % BW_SCREEN_TILES_W);
    pos2 = (uint8_t)(BW_SCREEN_TILES_W - 1u - pos);
    bright = (uint8_t)(DECO_BASE + DECO_FILL);
    set_bkg_tiles(pos, 4u, 1u, 1u, &bright);
    set_bkg_tiles(pos2, 13u, 1u, 1u, &bright);

    /* Bouncing 16x16 ship sprite, center-bottom. */
    bob = bw_bob_table[splash_tick & 0x0Fu];
    place_ship_sprite(
        (uint8_t)(76u + DEVICE_SPRITE_PX_OFFSET_X),
        (uint8_t)(116u + bob + DEVICE_SPRITE_PX_OFFSET_Y));
    for (i = 2u; i < 40u; i++) hide_sprite(i);

    splash_tick++;
}

static void render_title(void) {
    static uint16_t title_tick = 0u;
    static const uint8_t blackwater_off[10] = {
        LOGO_B, LOGO_L, LOGO_A, LOGO_C, LOGO_K, LOGO_W, LOGO_A, LOGO_T, LOGO_E, LOGO_R
    };
    static const uint8_t rift_off[4] = {LOGO_R, LOGO_I, LOGO_F, LOGO_T};
    uint8_t i;
    uint8_t choices;
    uint8_t practice;
    uint16_t sweep_phase;
    uint16_t sweep_step;
    uint8_t ship_x;
    uint8_t ship_y;
    uint8_t fire_phase;

    if (ui_last_scene != BW_SCENE_TITLE) {
        BGP_REG = BGP_NORMAL;
        clear_screen(BW_TILE_EMPTY);
        draw_wave_row(0u);
        draw_wave_row(17u);
        for (i = 0u; i < 10u; i++) {
            draw_big_letter((uint8_t)(i << 1), 2u, blackwater_off[i]);
        }
        for (i = 0u; i < 4u; i++) {
            draw_big_letter((uint8_t)(6u + (i << 1)), 5u, rift_off[i]);
        }
        title_tick = 0u;
    }

    practice = (uint8_t)(bw_game.practice_unlocked || bw_game.highest_stage >= 2u);
    choices = (uint8_t)(3u + practice);
    if (bw_game.boss_trial_unlocked) choices++;
    for (i = 0u; i < choices; i++) {
        draw_marker((uint8_t)(9u + i), (uint8_t)(bw_game.title_choice == i));
        draw_text(5u, (uint8_t)(9u + i), menu_label(i));
    }

    if ((title_tick & 0x10u) == 0u) {
        draw_center(15u, "PRESS START");
    } else {
        for (i = 0u; i < BW_SCREEN_TILES_W; i++) bg_map[i] = BW_TILE_EMPTY;
        set_bkg_tiles(0u, 15u, BW_SCREEN_TILES_W, 1u, bg_map);
    }

    /* Slow horizontal sweep: 256 frames each direction = ~8.5 s round trip. */
    sweep_phase = (uint16_t)(title_tick & 0x01FFu);
    sweep_step = (sweep_phase < 256u) ? sweep_phase : (uint16_t)(511u - sweep_phase);
    ship_x = (uint8_t)(8u + (sweep_step >> 1));
    ship_y = 56u;

    place_ship_sprite(
        (uint8_t)(ship_x + DEVICE_SPRITE_PX_OFFSET_X),
        (uint8_t)(ship_y + DEVICE_SPRITE_PX_OFFSET_Y));

    /* Periodic shot: bullet visible for 30 frames out of every 90, traveling upward. */
    fire_phase = (uint8_t)(title_tick % 90u);
    if (fire_phase < 30u) {
        uint8_t by = (uint8_t)(ship_y - 4u - fire_phase);
        set_sprite_tile(2u, (uint8_t)(SPRITE_BASE + 12u));
        set_sprite_prop(2u, 0u);
        move_sprite(2u,
            (uint8_t)(ship_x + 4u + DEVICE_SPRITE_PX_OFFSET_X),
            (uint8_t)(by + DEVICE_SPRITE_PX_OFFSET_Y));
    } else {
        hide_sprite(2u);
    }
    for (i = 3u; i < 40u; i++) hide_sprite(i);

    title_tick++;
}

static void render_options(void) {
    clear_screen(BW_TILE_EMPTY);
    draw_center(2u, "OPTIONS");
    draw_marker(6u, (uint8_t)(bw_game.option_choice == 0u));
    draw_text(5u, 6u, "DIFFICULTY");
    draw_text(5u, 7u, ui_difficulty_names[bw_game.difficulty]);
    draw_marker(9u, (uint8_t)(bw_game.option_choice == 1u));
    draw_text(5u, 9u, "BUTTONS");
    draw_text(5u, 10u, bw_game.button_layout ? "B FIRE" : "A FIRE");
    draw_marker(12u, (uint8_t)(bw_game.option_choice == 2u));
    draw_text(5u, 12u, bw_game.sound_test_unlocked ? "SOUND TEST" : "BACK");
}

static void render_stage_select(void) {
    clear_screen(BW_TILE_EMPTY);
    draw_center(3u, "PRACTICE");
    draw_stage_label(6u, bw_game.selected_stage);
    draw_center(8u, ui_stage_names[bw_game.selected_stage]);
}

static void render_intro(void) {
    uint8_t cinematic;
    uint8_t reveal;
    uint8_t i;

    cinematic = (uint8_t)(bw_game.run_mode == BW_MODE_MAIN_MISSION && bw_game.stage == 0u);

    if (ui_last_scene != BW_SCENE_STAGE_INTRO) {
        clear_screen(BW_TILE_EMPTY);
        draw_wave_row(0u);
        draw_wave_row(17u);
        draw_stage_label(2u, bw_game.stage);
        draw_center(4u, ui_stage_names[bw_game.stage]);
        if (!cinematic) {
            draw_center(10u, "RIFT NODE:");
            draw_center(12u, "ACTIVE");
        }
        for (i = 0u; i < 40u; i++) hide_sprite(i);
    }

    if (cinematic) {
        /* Sequential reveal: timer starts at 240, decrements each frame.
         * One line appears every 40 frames (~0.67 s). */
        reveal = (uint8_t)((240u - bw_game.intro_timer) / 40u);
        if (reveal >= 1u) draw_center(7u,  "THE SEA ROSE");
        if (reveal >= 2u) draw_center(8u,  "CITIES SANK");
        if (reveal >= 3u) draw_center(9u,  "MACHINES WAKE");
        if (reveal >= 4u) draw_center(11u, "PILOT THE WISP");
        if (reveal >= 5u) {
            draw_center(13u, "BREAK THE RIFT");
            draw_center(15u, "GRAZE FOR SCORE");
        }
    }
}

/* Builds one BG map row and writes it, applying the boss body overlay when
 * the row is one of the two screen-fixed body rows. */
static void paint_play_row(uint8_t scroll_tile, uint8_t screen_row, uint8_t boss_state) {
    uint8_t map_row = (uint8_t)((scroll_tile + screen_row) & 31u);
    uint8_t *row_buf = &bg_map[BW_HUD_TILES_H * BW_SCREEN_TILES_W];
    bw_build_bg_row(row_buf, (uint16_t)(scroll_tile + screen_row - BW_HUD_TILES_H));
    if (boss_state) {
        if (screen_row == 3u) {
            row_buf[8] = BW_TILE_BOSS_BODY;
            row_buf[9] = BW_TILE_BOSS_BODY;
            row_buf[10] = BW_TILE_BOSS_BODY;
            row_buf[11] = BW_TILE_BOSS_BODY;
        } else if (screen_row == 4u) {
            row_buf[9] = BW_TILE_BOSS_BODY;
            row_buf[10] = BW_TILE_BOSS_BODY;
        }
    }
    set_bkg_tiles(0u, map_row, BW_SCREEN_TILES_W, 1u, row_buf);
}

static void rebuild_play_background(uint8_t scroll_tile) {
    uint8_t i;
    bw_build_scrolled_bg(bg_map);
    for (i = BW_HUD_TILES_H; i < PLAY_BG_TILES_H; i++) {
        set_bkg_tiles(0u, (uint8_t)((scroll_tile + i) & 31u), BW_SCREEN_TILES_W, 1u, &bg_map[(uint16_t)i * BW_SCREEN_TILES_W]);
    }
    play_bg_scroll_tile = scroll_tile;
}

static void render_play(void) {
    uint8_t count;
    uint8_t i;
    uint8_t boss_state;
    uint8_t boss_changed;
    uint8_t show_body;
    uint8_t escape = (uint8_t)(bw_game.stage == BW_BOSS_BLACKWATER_CORE && bw_game.boss_phase == 2u);
    uint8_t scroll_tile;
    uint8_t patch_count;
    static uint8_t last_weapon, last_stock, last_chain, last_message, last_graze;
    static uint16_t last_hp;
    uint8_t weapon = (uint8_t)((bw_game.weapon << 4) | bw_game.weapon_power);
    uint8_t stock = (uint8_t)((bw_game.bombs << 4) | bw_game.speed_level);
    uint8_t refresh = (uint8_t)(play_bg_full || ui_last_scene != bw_game.scene || play_bg_stage != bw_game.stage);
    uint8_t message = 0u;
    char hud[21];
    boss_state = (uint8_t)(bw_game.boss_spawned && !bw_game.boss_defeated);
    WY_REG = 0u;
    SCY_REG = (uint8_t)bw_game.scroll_y;
    scroll_tile = (uint8_t)(bw_game.scroll_y >> 3);
    boss_changed = (uint8_t)(play_bg_boss != boss_state);
    show_body = (uint8_t)(boss_state && !escape);

    if (play_bg_stage != bw_game.stage) {
        const uint8_t *theme = stage_terrain_tiles + (uint16_t)bw_game.stage * 48u;
        uint8_t floor = (bw_game.stage == 0u || bw_game.stage == 2u) ? BW_TILE_WATER : BW_TILE_GROUND;
        load_tile_block(floor, 1u, theme, 0u);
        load_tile_block(BW_TILE_WALL, 2u, theme + 16u, 0u);
    }
    if (bw_game.stage == BW_BOSS_CINDER_TREAD) {
        uint8_t active = bw_game.stage_timer & 32u;
        if (active != vent_active || play_bg_stage != bw_game.stage) {
            load_tile_block(BW_TILE_VENT_WARN, 1u, active ? active_vent_tile : bg_tiles + BW_TILE_VENT_WARN * 16u, 0u);
            vent_active = active;
        }
    }
    if (play_bg_full || play_bg_stage != bw_game.stage || play_bg_escape != escape) {
        rebuild_play_background(scroll_tile);
        play_bg_full = 0u;
        bw_take_terrain_patches(play_patch_x, play_patch_row, BW_TERRAIN_PATCH_MAX); /* covered by the rebuild */
    } else {
        patch_count = bw_take_terrain_patches(play_patch_x, play_patch_row, BW_TERRAIN_PATCH_MAX);
        if (patch_count == BW_TERRAIN_PATCH_FULL) {
            rebuild_play_background(scroll_tile);
        } else {
            if (play_bg_scroll_tile != scroll_tile) {
                uint8_t scroll_delta = (uint8_t)(play_bg_scroll_tile - scroll_tile);
                if (scroll_delta == 1u || scroll_delta == 0xffu) {
                    /* Exactly one map row scrolled into view: patch it. */
                    uint8_t row_index = (scroll_delta == 1u) ? BW_HUD_TILES_H : (uint8_t)(PLAY_BG_TILES_H - 1u);
                    paint_play_row(scroll_tile, row_index, show_body);
                    play_bg_scroll_tile = scroll_tile;
                } else {
                    /* Big jump (continue warp): rebuild everything. */
                    rebuild_play_background(scroll_tile);
                }
            }
            if (boss_changed) {
                /* Only the two screen-fixed body rows change when the boss
                 * appears or dies: repaint those instead of the map. */
                uint8_t row;
                for (row = 3u; row <= 4u; row++) {
                    paint_play_row(scroll_tile, row, show_body);
                }
            }
            for (i = 0u; i < patch_count; i++) {
                uint8_t offset = (uint8_t)((play_patch_row[i] - scroll_tile) & 31u);
                if (offset >= BW_HUD_TILES_H && offset < (uint8_t)PLAY_BG_TILES_H) {
                    paint_play_row(scroll_tile, offset, show_body);
                }
            }
        }
    }

    play_bg_stage = bw_game.stage;
    play_bg_boss = boss_state;
    play_bg_escape = escape;

    if (refresh || ui_last_score != bw_game.score || ui_last_lives != bw_game.lives ||
        weapon != last_weapon || stock != last_stock || last_chain != bw_game.chain_count) {
        bw_format_hud(hud);
        hud[20] = 0;
        draw_win_text(0u, 0u, hud);
        last_weapon = weapon;
        last_stock = stock;
        last_chain = bw_game.chain_count;
    }
    if (bw_game.scene == BW_SCENE_PAUSE) message = HUD_PAUSED;
    else if (bw_game.hit_timer) message = bw_game.hit_cause;
    else if (!boss_state && bw_game.graze_timer) message = HUD_GRAZE;
    else if (!bw_game.boss_spawned && bw_game.boss_warning_played) message = HUD_BOSS_INBOUND;
    if (refresh || boss_changed || message != last_message || bw_game.boss_hp != last_hp ||
        last_graze != (bw_game.graze_timer != 0u)) {
        draw_hud_detail(message);
        last_message = message;
        last_hp = bw_game.boss_hp;
        last_graze = (bw_game.graze_timer != 0u);
    }
    count = bw_collect_sprites(sprite_entries, BW_MAX_RENDER_SPRITES);
    for (i = 0u; i < count; i++) {
        set_sprite_tile(i, (uint8_t)(SPRITE_BASE + sprite_entries[i].tile));
        set_sprite_prop(i, sprite_entries[i].flags);
        move_sprite(i, (uint8_t)(sprite_entries[i].x + DEVICE_SPRITE_PX_OFFSET_X), (uint8_t)(sprite_entries[i].y + DEVICE_SPRITE_PX_OFFSET_Y));
    }
    for (; i < play_last_sprite_count; i++) hide_sprite(i);
    play_last_sprite_count = count;
}

static void render_stage_clear(void) {
    clear_screen(BW_TILE_EMPTY);
    draw_wave_row(2u);
    draw_center(5u, "STAGE CLEAR");
    draw_center(12u, "SECTOR SECURED");
    draw_score_6(7u, 9u);
}

static void bgmap_text(uint8_t x, uint8_t y, const char *text) {
    uint16_t base;
    uint8_t i;
    base = (uint16_t)y * BW_SCREEN_TILES_W + x;
    for (i = 0u; text[i] && (uint8_t)(x + i) < BW_SCREEN_TILES_W; i++) {
        bg_map[base + i] = font_tile_for(text[i]);
    }
}

static void bgmap_center(uint8_t y, const char *text) {
    uint8_t len;
    len = 0u;
    while (text[len] && len < 20u) len++;
    bgmap_text((uint8_t)((20u - len) >> 1), y, text);
}

static void render_password(void) {
    uint16_t i;
    reset_bkg_scroll();
    for (i = 0u; i < (uint16_t)(BW_SCREEN_TILES_W * BW_SCREEN_TILES_H); i++) bg_map[i] = BW_TILE_EMPTY;
    bgmap_center(2u, "PASSWORD");
    bgmap_center(7u, bw_game.password);
    if (bw_game.password_mode) {
        bg_map[(uint16_t)8u * BW_SCREEN_TILES_W + 4u + bw_game.password_cursor] = font_tile_for('-');
        bgmap_center(11u, "UP DN CHANGE");
        bgmap_center(12u, "LR MOVE");
        bgmap_center(14u, "A LOAD");
        bgmap_center(15u, "B BACK");
        if (bw_game.password_error_timer) bgmap_center(17u, "INVALID");
    } else {
        bgmap_center(11u, "PRESS A");
    }
    set_bkg_tiles(0u, 0u, BW_SCREEN_TILES_W, BW_SCREEN_TILES_H, bg_map);
    play_bg_full = 1u;
}

static void render_game_over(void) {
    clear_screen(BW_TILE_EMPTY);
    draw_center(3u, "SIGNAL LOST");
    draw_text(4u, 6u, "SCORE");
    draw_score_6(10u, 6u);
    if (bw_game.continues_left) {
        draw_center(9u, "CONTINUE?");
        draw_text(4u, 12u, bw_game.title_choice == 0u ? ">YES" : " YES");
        draw_text(11u, 12u, bw_game.title_choice == 1u ? ">NO" : " NO");
    } else {
        draw_center(9u, "THE SEA CLOSES");
    }
}

static void render_ending(void) {
    clear_screen(BW_TILE_EMPTY);
    if ((bw_game.medals & 0x3fu) == 0x3fu) {
        /* Full good ending: BELOW SILENCE / OLD CITY LIGHTS / RIFT SEALED */
        draw_center(4u, "BELOW SILENCE");
        draw_center(6u, "OLD CITY LIGHTS");
        draw_center(11u, "RIFT SEALED");
    } else {
        /* Full normal ending: THE SIGNAL FADES / THE SEA IS QUIET / FOR NOW */
        draw_center(4u, "THE SIGNAL FADES");
        draw_center(7u, "THE SEA IS QUIET");
        draw_center(10u, "FOR NOW");
    }
}

static void render_frame(void) {
    uint8_t ui_scene;
    uint8_t ui_dirty;
    uint8_t ui_animated;

    ui_scene = (uint8_t)(bw_game.scene != BW_SCENE_PLAY && bw_game.scene != BW_SCENE_PAUSE);
    ui_animated = (uint8_t)(bw_game.scene == BW_SCENE_SPLASH ||
                            bw_game.scene == BW_SCENE_TITLE ||
                            bw_game.scene == BW_SCENE_STAGE_INTRO);
    ui_dirty = (uint8_t)(
        bw_game.scene != ui_last_scene ||
        bw_game.title_choice != ui_last_choice ||
        bw_game.option_choice != ui_last_option ||
        bw_game.stage != ui_last_stage ||
        bw_game.selected_stage != ui_last_selected_stage ||
        bw_game.difficulty != ui_last_difficulty ||
        bw_game.button_layout != ui_last_layout ||
        bw_game.lives != ui_last_lives ||
        bw_game.continues_left != ui_last_continues ||
        bw_game.password_mode != ui_last_password_mode ||
        bw_game.password_cursor != ui_last_password_cursor ||
        bw_game.password_error_timer != ui_last_password_error ||
        bw_game.password[bw_game.password_cursor] != ui_last_password_char ||
        bw_game.score != ui_last_score);

    if (ui_scene && !ui_dirty && !ui_animated) return;

    if (ui_scene && !ui_animated) {
        uint8_t i;
        for (i = 0u; i < 40u; i++) hide_sprite(i);
        play_last_sprite_count = 0u;
    }

    if (bw_game.scene == BW_SCENE_SPLASH) render_splash();
    else if (bw_game.scene == BW_SCENE_TITLE) render_title();
    else if (bw_game.scene == BW_SCENE_OPTIONS) render_options();
    else if (bw_game.scene == BW_SCENE_STAGE_SELECT) render_stage_select();
    else if (bw_game.scene == BW_SCENE_STAGE_INTRO) render_intro();
    else if (!ui_scene) render_play();
    else if (bw_game.scene == BW_SCENE_STAGE_CLEAR) render_stage_clear();
    else if (bw_game.scene == BW_SCENE_PASSWORD) render_password();
    else if (bw_game.scene == BW_SCENE_GAME_OVER) render_game_over();
    else if (bw_game.scene == BW_SCENE_ENDING) render_ending();

    apply_feedback_palette();

    ui_last_scene = bw_game.scene;
    ui_last_choice = bw_game.title_choice;
    ui_last_option = bw_game.option_choice;
    ui_last_stage = bw_game.stage;
    ui_last_selected_stage = bw_game.selected_stage;
    ui_last_difficulty = bw_game.difficulty;
    ui_last_layout = bw_game.button_layout;
    ui_last_lives = bw_game.lives;
    ui_last_continues = bw_game.continues_left;
    ui_last_password_mode = bw_game.password_mode;
    ui_last_password_cursor = bw_game.password_cursor;
    ui_last_password_error = bw_game.password_error_timer;
    ui_last_password_char = bw_game.password[bw_game.password_cursor];
    ui_last_score = bw_game.score;
}

static void init_sound(void) {
    uint8_t i;
    /* 32-sample sine wave (4-bit samples, packed high-nibble-first).
     * Smooth fundamental, weak harmonics — gives Ch3 a soft bass tone. */
    static const uint8_t sine_wave[16] = {
        0x89u, 0xacu, 0xdeu, 0xefu, 0xffu, 0xeeu, 0xdcu, 0xa9u,
        0x86u, 0x53u, 0x21u, 0x10u, 0x00u, 0x11u, 0x23u, 0x56u
    };
    rAUDENA = AUDENA_ON;
    rAUDVOL = (uint8_t)(AUDVOL_VOL_LEFT(5) | AUDVOL_VOL_RIGHT(5));
    rAUDTERM = (uint8_t)(AUDTERM_1_LEFT | AUDTERM_2_LEFT | AUDTERM_3_LEFT | AUDTERM_4_LEFT |
                         AUDTERM_1_RIGHT | AUDTERM_2_RIGHT | AUDTERM_3_RIGHT | AUDTERM_4_RIGHT);
    rAUD1SWEEP = 0;
    rAUD1ENV = 0;
    rAUD2ENV = 0;
    rAUD3ENA = 0;
    for (i = 0u; i < 16u; i++) AUD3WAVE[i] = sine_wave[i];
    rAUD3ENA = 0x80u;
    rAUD3LEVEL = 0;
    rAUD4ENV = 0;
}

static void play_square(uint16_t note, uint8_t volume, uint8_t duty) {
    rAUD1SWEEP = 0;
    rAUD1LEN = (uint8_t)(duty | AUDLEN_LENGTH(22));
    rAUD1ENV = (uint8_t)(AUDENV_VOL(volume) | AUDENV_DOWN | AUDENV_LENGTH(2));
    rAUD1LOW = (uint8_t)note;
    rAUD1HIGH = (uint8_t)(((note >> 8) & 0x07u) | AUDHIGH_RESTART | AUDHIGH_LENGTH_ON);
}

static void play_noise(uint8_t poly, uint8_t volume) {
    rAUD4LEN = 18u;
    rAUD4ENV = (uint8_t)(AUDENV_VOL(volume) | AUDENV_DOWN | AUDENV_LENGTH(2));
    rAUD4POLY = poly;
    rAUD4GO = (uint8_t)(AUDHIGH_RESTART | AUDHIGH_LENGTH_ON);
}

static void play_sfx(uint8_t sfx) {
    switch (sfx) {
        case BW_SFX_PLAYER_SHOT: play_square(1812u, 3u, AUDLEN_DUTY_25); break;
        case BW_SFX_CHARGE_START: play_square(1881u, 2u, AUDLEN_DUTY_12_5); break;
        case BW_SFX_CHARGE_FULL: play_square(1923u, 5u, AUDLEN_DUTY_50); break;
        case BW_SFX_PICKUP: play_square(1881u, 5u, AUDLEN_DUTY_25); break;
        case BW_SFX_WARNING: play_square(1452u, 5u, AUDLEN_DUTY_50); break;
        case BW_SFX_PLAYER_DEATH: play_noise(0x76u, 9u); break;
        case BW_SFX_ENEMY_DESTROYED: play_noise(0x65u, 6u); break;
        case BW_SFX_BOSS_DAMAGE: play_noise(0x54u, 7u); break;
        case BW_SFX_ENEMY_HIT: play_noise(0x22u, 4u); break;
    }
}

static uint8_t current_music_track(void) {
    if (bw_game.scene == BW_SCENE_TITLE) return 1u;
    if (bw_game.scene == BW_SCENE_SPLASH || bw_game.scene == BW_SCENE_OPTIONS ||
        bw_game.scene == BW_SCENE_PASSWORD || bw_game.scene == BW_SCENE_STAGE_SELECT) return 0u;
    if (bw_game.scene == BW_SCENE_GAME_OVER) return 11u;
    if (bw_game.scene == BW_SCENE_ENDING) return 10u;
    if (bw_game.boss_spawned) {
        if (bw_game.stage == BW_BOSS_BLACKWATER_CORE && bw_game.boss_phase == 2u) return 9u;
        return 8u;
    }
    return (uint8_t)(2u + bw_game.stage);
}

/* Title theme — small, atmospheric, lives in bank 1 to avoid touching assets banking. */
static const uint16_t title_melody[16] = {
    1750u, 0u,    1650u, 0u,    1798u, 0u,    1783u, 1750u,
    1714u, 0u,    1650u, 1602u, 1650u, 0u,    1750u, 0u
};
static const uint16_t title_bass[8] = {
    856u,  0u,    1155u, 0u,    1253u, 0u,    856u,  0u
};

static void update_music(void) {
    static uint8_t last_track = 0u;
    static uint8_t step = 0u;
    static uint8_t tick = 0u;
    uint8_t track;
    uint8_t index;
    uint8_t delay;
    uint16_t note;
    track = current_music_track();
    if (track != last_track) {
        last_track = track;
        step = 0u;
        tick = 0u;
        rAUD2ENV = 0u;
        rAUD2HIGH = AUDHIGH_RESTART;
        rAUD3LEVEL = 0u;
    }
    tick++;
    delay = 42u;
    if (track == 1u) delay = 18u;
    if (track == 8u) delay = 30u;
    if (track == 9u) delay = 24u;
    if (tick >= delay) {
        tick = 0u;
        if (track == 0u || track > 11u) return;
        if (track == 1u) {
            uint16_t bnote;
            note = title_melody[step & 15u];
            if (note != 0u) {
                rAUD2LEN = (uint8_t)(AUDLEN_DUTY_50 | AUDLEN_LENGTH(0));
                rAUD2ENV = (uint8_t)(AUDENV_VOL(6) | AUDENV_DOWN | AUDENV_LENGTH(7));
                rAUD2LOW = (uint8_t)note;
                rAUD2HIGH = (uint8_t)(((note >> 8) & 0x07u) | AUDHIGH_RESTART | AUDHIGH_LENGTH_OFF);
            }
            if ((step & 1u) == 0u) {
                bnote = title_bass[(step >> 1) & 7u];
                if (bnote != 0u) {
                    rAUD3LEVEL = (uint8_t)(2u << 5);
                    rAUD3LOW = (uint8_t)bnote;
                    rAUD3HIGH = (uint8_t)(((bnote >> 8) & 0x07u) | AUDHIGH_RESTART | AUDHIGH_LENGTH_OFF);
                } else {
                    rAUD3LEVEL = 0u;
                }
            }
            step++;
            return;
        }
        index = (uint8_t)(step & 7u);
        __critical {
            SWITCH_ROM(3u);
            note = music_notes[(uint8_t)(track - 1u)][index];
            SWITCH_ROM(1u);
        }
        if (note != 0u) {
            uint8_t env;
            if (track >= 8u) env = (uint8_t)AUDENV_VOL(3);
            else env = (uint8_t)AUDENV_VOL(2);
            rAUD2LEN = (uint8_t)(AUDLEN_DUTY_50 | AUDLEN_LENGTH(0));
            rAUD2ENV = env;
            rAUD2LOW = (uint8_t)note;
            rAUD2HIGH = (uint8_t)(((note >> 8) & 0x07u) | AUDHIGH_RESTART | AUDHIGH_LENGTH_OFF);
        }
        step++;
    }
}

static void read_input(BWInput *input) {
    uint8_t joy;
    joy = joypad();
    input->up = (uint8_t)((joy & J_UP) != 0u);
    input->down = (uint8_t)((joy & J_DOWN) != 0u);
    input->left = (uint8_t)((joy & J_LEFT) != 0u);
    input->right = (uint8_t)((joy & J_RIGHT) != 0u);
    input->a = (uint8_t)((joy & J_A) != 0u);
    input->b = (uint8_t)((joy & J_B) != 0u);
    input->start = (uint8_t)((joy & J_START) != 0u);
    input->select = (uint8_t)((joy & J_SELECT) != 0u);
}

void main(void) {
    BWInput input;
    DISPLAY_OFF;
    load_initial_tiles();
    SPRITES_8x8;
    SHOW_BKG;
    SHOW_SPRITES;
    WX_REG = 7u;
    init_sound();
    bw_init();
    bw_game.scene = BW_SCENE_SPLASH;
    bw_game.splash_timer = 180u;
    install_hud_window();
    render_frame();
    DISPLAY_ON;
    while (1) {
        read_input(&input);
        bw_update(&input);
        vsync();
        render_frame();
        play_sfx(bw_consume_sfx());
        update_music();
    }
}
