#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "game-logic.h"

static void tick_empty(void) {
    BWInput input;
    memset(&input, 0, sizeof(input));
    bw_update(&input);
}

static void enter_play(void) {
    uint8_t i;
    for (i = 0; i < 90u && bw_game.scene == BW_SCENE_STAGE_INTRO; i++) tick_empty();
    assert(bw_game.scene == BW_SCENE_PLAY);
}

static void run_frames(uint16_t frames) {
    uint16_t i;
    for (i = 0; i < frames; i++) tick_empty();
}

static void run_safe_frames(uint16_t frames) {
    uint16_t i;
    for (i = 0; i < frames; i++) {
        bw_game.invuln_timer = 255u;
        tick_empty();
    }
}

static void release_all(void) {
    tick_empty();
}

static void press_start(void) {
    BWInput input;
    memset(&input, 0, sizeof(input));
    input.start = 1u;
    bw_update(&input);
}

static void press_select(void) {
    BWInput input;
    memset(&input, 0, sizeof(input));
    input.select = 1u;
    bw_update(&input);
}

static void press_start_select(void) {
    BWInput input;
    memset(&input, 0, sizeof(input));
    input.start = 1u;
    input.select = 1u;
    bw_update(&input);
}

static void press_right(void) {
    BWInput input;
    memset(&input, 0, sizeof(input));
    input.right = 1u;
    bw_update(&input);
}

static void press_left(void) {
    BWInput input;
    memset(&input, 0, sizeof(input));
    input.left = 1u;
    bw_update(&input);
}

static void press_up(void) {
    BWInput input;
    memset(&input, 0, sizeof(input));
    input.up = 1u;
    bw_update(&input);
}

static void press_b(void) {
    BWInput input;
    memset(&input, 0, sizeof(input));
    input.b = 1u;
    bw_update(&input);
}

static void press_a(void) {
    BWInput input;
    memset(&input, 0, sizeof(input));
    input.a = 1u;
    bw_update(&input);
}

static uint8_t min_sprite_y(uint8_t tile_lo, uint8_t tile_hi) {
    BWSpriteEntry sprites[BW_MAX_RENDER_SPRITES];
    uint8_t count;
    uint8_t i;
    uint8_t min_y;
    count = bw_collect_sprites(sprites, BW_MAX_RENDER_SPRITES);
    min_y = 255u;
    for (i = 0u; i < count; i++) {
        if (sprites[i].tile >= tile_lo && sprites[i].tile < tile_hi && sprites[i].y < min_y) {
            min_y = sprites[i].y;
        }
    }
    return min_y;
}

static uint8_t sprite_has_tile(uint8_t tile) {
    BWSpriteEntry sprites[BW_MAX_RENDER_SPRITES];
    uint8_t count;
    uint8_t i;
    count = bw_collect_sprites(sprites, BW_MAX_RENDER_SPRITES);
    for (i = 0u; i < count; i++) {
        if (sprites[i].tile == tile) return 1u;
    }
    return 0u;
}

static uint8_t sprite_x_of_tile(uint8_t tile) {
    BWSpriteEntry sprites[BW_MAX_RENDER_SPRITES];
    uint8_t count;
    uint8_t i;
    count = bw_collect_sprites(sprites, BW_MAX_RENDER_SPRITES);
    for (i = 0u; i < count; i++) {
        if (sprites[i].tile == tile) return sprites[i].x;
    }
    return 255u;
}

static uint8_t sprite_y_of_tile(uint8_t tile) {
    BWSpriteEntry sprites[BW_MAX_RENDER_SPRITES];
    uint8_t count;
    uint8_t i;
    count = bw_collect_sprites(sprites, BW_MAX_RENDER_SPRITES);
    for (i = 0u; i < count; i++) {
        if (sprites[i].tile == tile) return sprites[i].y;
    }
    return 255u;
}

static uint8_t sprite_flags_of_tile(uint8_t tile) {
    BWSpriteEntry sprites[BW_MAX_RENDER_SPRITES];
    uint8_t count;
    uint8_t i;
    count = bw_collect_sprites(sprites, BW_MAX_RENDER_SPRITES);
    for (i = 0u; i < count; i++) {
        if (sprites[i].tile == tile) return sprites[i].flags;
    }
    return 255u;
}

static uint8_t count_sprite_tiles(uint8_t tile_lo, uint8_t tile_hi) {
    BWSpriteEntry sprites[BW_MAX_RENDER_SPRITES];
    uint8_t count;
    uint8_t found;
    uint8_t i;
    count = bw_collect_sprites(sprites, BW_MAX_RENDER_SPRITES);
    found = 0u;
    for (i = 0u; i < count; i++) {
        if (sprites[i].tile >= tile_lo && sprites[i].tile < tile_hi) found++;
    }
    return found;
}

static void test_stage_motion_direction(void) {
    uint8_t before[BW_SCREEN_TILES_W * BW_SCREEN_TILES_H];
    uint8_t after[BW_SCREEN_TILES_W * BW_SCREEN_TILES_H];
    uint8_t x;
    uint8_t y;
    uint8_t enemy_before;
    uint8_t enemy_after;
    uint16_t scroll0;
    uint16_t scroll1;
    uint16_t scroll2;
    uint16_t scroll3;

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.scroll_y = 400u;
    bw_build_bg(before);
    bw_game.scroll_y = 392u;
    bw_build_bg(after);
    for (y = (uint8_t)(BW_HUD_TILES_H + 1u); y < BW_SCREEN_TILES_H; y++) {
        for (x = 1u; x + 1u < BW_SCREEN_TILES_W; x++) {
            assert(after[(uint16_t)y * BW_SCREEN_TILES_W + x] == before[(uint16_t)(y - 1u) * BW_SCREEN_TILES_W + x]);
        }
    }

    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    scroll0 = bw_game.scroll_y;
    tick_empty();
    scroll1 = bw_game.scroll_y;
    tick_empty();
    scroll2 = bw_game.scroll_y;
    tick_empty();
    scroll3 = bw_game.scroll_y;
    assert((uint16_t)(scroll1 + 1u) == scroll0);
    assert((uint16_t)(scroll2 + 1u) == scroll1);
    assert((uint16_t)(scroll3 + 1u) == scroll2);

    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    run_frames(19u);
    enemy_before = min_sprite_y(40u, (uint8_t)(40u + BW_ENEMY_TYPE_COUNT));
    assert(enemy_before != 255u);
    run_frames(2u);
    enemy_after = min_sprite_y(40u, (uint8_t)(40u + BW_ENEMY_TYPE_COUNT));
    assert(enemy_after > enemy_before);

    puts("PASS stage motion direction");
}

static void assert_shot_opens_terrain(uint8_t stage, uint16_t scroll_y, uint8_t screen_y, uint8_t expected, uint8_t floor) {
    uint8_t map[BW_SCREEN_TILES_W * BW_SCREEN_TILES_H];
    uint16_t index;
    bw_start_stage(stage);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.scroll_y = scroll_y;
    index = (uint16_t)(screen_y >> 3) * BW_SCREEN_TILES_W + 10u;
    bw_build_bg(map);
    assert(map[index] == expected);
    press_b();
    release_all();
    run_frames(12u);
    bw_build_bg(map);
    assert(map[index] == floor);
}

static void test_player_shots_open_terrain(void) {
    uint8_t map[BW_SCREEN_TILES_W * BW_SCREEN_TILES_H];
    uint8_t x;
    uint8_t y;
    uint8_t found;
    bw_init();
    assert_shot_opens_terrain(2u, 48u, 80u, BW_TILE_GATE, BW_TILE_WATER);
    assert_shot_opens_terrain(5u, 112u, 80u, BW_TILE_DESTRUCTIBLE, BW_TILE_GROUND);

    bw_start_stage(1u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.scroll_y = 0u;
    bw_build_bg(map);
    found = 0u;
    for (y = 3u; y < 16u && !found; y++) {
        for (x = 1u; x + 1u < BW_SCREEN_TILES_W && !found; x++) {
            if (map[(uint16_t)y * BW_SCREEN_TILES_W + x] == BW_TILE_CRYSTAL) found = 1u;
        }
    }
    assert(found);
    x--;
    y--;
    bw_test_spawn_player_shot((int16_t)((x << 3u) + 4u), (int16_t)((y << 3u) + 4u), 1u);
    tick_empty();
    assert(bw_count_objects(BW_OBJ_PLAYER_SHOT) == 0u);
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) > 0u);
    puts("PASS terrain shots");
}

static void test_ash_flats_tank_wrecks_scroll_downward(void) {
    uint8_t before[BW_SCREEN_TILES_W * BW_SCREEN_TILES_H];
    uint8_t after[BW_SCREEN_TILES_W * BW_SCREEN_TILES_H];

    bw_init();
    bw_start_stage(3u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.scroll_y = 0u;
    bw_build_bg(before);
    assert(before[(uint16_t)11u * BW_SCREEN_TILES_W + 6u] == BW_TILE_WALL);
    assert(before[(uint16_t)11u * BW_SCREEN_TILES_W + 13u] == BW_TILE_WALL);

    bw_game.scroll_y = 8u;
    bw_build_bg(after);
    assert(after[(uint16_t)10u * BW_SCREEN_TILES_W + 6u] == BW_TILE_WALL);
    assert(after[(uint16_t)10u * BW_SCREEN_TILES_W + 13u] == BW_TILE_WALL);
    puts("PASS ash flats tank wrecks");
}

static void test_hidden_terrain_pickups(void) {
    uint8_t pickup_count_before;
    bw_init();
    bw_start_stage(5u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.scroll_y = 112u;
    pickup_count_before = bw_count_objects(BW_OBJ_PICKUP);
    press_b();
    release_all();
    run_frames(12u);
    assert(bw_count_objects(BW_OBJ_PICKUP) > pickup_count_before);
    puts("PASS hidden terrain pickups");
}

static void test_pickups_drift_and_bounce(void) {
    uint8_t x0;
    uint8_t x1;
    uint8_t prev;
    uint8_t x;
    uint8_t bounced;
    uint8_t i;
    uint8_t moving_left;

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 94u;
    bw_game.next_wave = 95u;
    tick_empty();
    bw_game.boss_spawned = 1u;

    x0 = sprite_x_of_tile((uint8_t)(24u + BW_PICKUP_POWER));
    assert(x0 != 255u);
    run_safe_frames(8u);
    x1 = sprite_x_of_tile((uint8_t)(24u + BW_PICKUP_POWER));
    assert(x1 != x0);
    moving_left = (uint8_t)(x1 < x0);

    bounced = 0u;
    prev = x1;
    for (i = 0u; i < 210u && !bounced; i++) {
        run_safe_frames(1u);
        x = sprite_x_of_tile((uint8_t)(24u + BW_PICKUP_POWER));
        if (x != 255u && ((moving_left && x > prev) || (!moving_left && x < prev))) bounced = 1u;
        if (x != 255u) prev = x;
    }
    assert(bounced);
    puts("PASS pickup drift bounce");
}

static void test_important_pickups_blink_before_despawn(void) {
    uint8_t tile;
    uint8_t y;
    uint8_t i;

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.midboss_spawned = 1u;
    bw_game.stage_timer = 1044u;
    bw_game.next_wave = 1045u;
    tick_empty();
    bw_game.boss_spawned = 1u;

    tile = (uint8_t)(24u + BW_PICKUP_1UP);
    assert(sprite_has_tile(tile));
    for (i = 0u; i < 240u; i++) {
        y = sprite_y_of_tile(tile);
        if (y != 255u && y > 124u) break;
        run_safe_frames(1u);
    }
    y = sprite_y_of_tile(tile);
    assert(y != 255u);
    assert(y > 124u);
    bw_game.frame = 0u;
    assert(sprite_has_tile(tile));
    bw_game.frame = 8u;
    assert(!sprite_has_tile(tile));
    puts("PASS important pickup blink");
}

static void test_rare_one_up_pickup_spawns(void) {
    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    run_safe_frames(1080u);
    assert(bw_count_objects_of(BW_OBJ_PICKUP, BW_PICKUP_1UP) > 0u);
    puts("PASS one up pickup");
}

static void test_pickup_scoring_and_power_caps(void) {
    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    bw_game.score = 0u;
    bw_game.weapon = BW_WEAPON_NEEDLE;
    bw_game.weapon_power = 2u;
    bw_test_collect_pickup(BW_PICKUP_POWER);
    assert(bw_game.weapon_power == 3u);
    assert(bw_game.score == 0u);

    bw_test_collect_pickup(BW_PICKUP_POWER);
    assert(bw_game.weapon_power == 3u);
    assert(bw_game.score == 1000u);

    bw_test_collect_pickup(BW_PICKUP_WEAPON_F);
    assert(bw_game.weapon == BW_WEAPON_FAN);
    assert(bw_game.weapon_power == 3u);
    assert(bw_game.score == 2000u);
    assert(bw_game.last_sfx == BW_SFX_PICKUP);
    puts("PASS pickup scoring power caps");
}

static void test_side_enemy_entry_cue(void) {
    bw_init();
    bw_start_stage(4u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 17u;
    bw_game.next_wave = 18u;
    bw_game.last_sfx = BW_SFX_NONE;
    tick_empty();
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_SIGNAL_WASP) >= 2u);
    assert(bw_game.last_sfx == BW_SFX_WARNING);
    puts("PASS side enemy cue");
}

static uint8_t enemy_bullet_two_frame_step(uint8_t difficulty) {
    uint8_t y0;
    uint8_t y1;
    uint8_t i;

    bw_init();
    bw_start_main(difficulty);
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);

    for (i = 0u; i < 80u && bw_count_objects(BW_OBJ_ENEMY_SHOT) == 0u; i++) run_safe_frames(1u);
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) > 0u);
    y0 = sprite_y_of_tile(18u);
    assert(y0 != 255u);
    run_safe_frames(2u);
    y1 = sprite_y_of_tile(18u);
    assert(y1 != 255u);
    assert(y1 > y0);
    return (uint8_t)(y1 - y0);
}

static void test_difficulty_bullet_speeds(void) {
    uint8_t cadet;
    uint8_t pilot;
    uint8_t ace;

    cadet = enemy_bullet_two_frame_step(BW_DIFFICULTY_CADET);
    pilot = enemy_bullet_two_frame_step(BW_DIFFICULTY_PILOT);
    ace = enemy_bullet_two_frame_step(BW_DIFFICULTY_ACE);
    assert(cadet < pilot);
    assert(pilot < ace);
    puts("PASS difficulty bullet speeds");
}

static void test_static_content(void) {
    bw_init();
    assert(strcmp(bw_stage_name(0), "SUNKEN DOCKS") == 0);
    assert(strcmp(bw_stage_name(5), "RIFT HEART") == 0);
    assert(strcmp(bw_boss_name(BW_BOSS_DOCKMAW), "DOCKMAW BARGE") == 0);
    assert(strcmp(bw_boss_name(BW_BOSS_BLACKWATER_CORE), "BLACKWATER CORE") == 0);
    assert(strcmp(bw_weapon_name(BW_WEAPON_NEEDLE), "NEEDLE") == 0);
    assert(strcmp(bw_weapon_name(BW_WEAPON_SPARK), "SPARK") == 0);
    assert(strcmp(bw_difficulty_name(BW_DIFFICULTY_CADET), "CADET") == 0);
    assert(strcmp(bw_pod_upgrade_name(BW_POD_CORE_CHAIN), "CHAIN CORE") == 0);
    puts("PASS static content");
}

static void test_start_modes_and_terrain(void) {
    uint8_t stage;
    uint8_t map[BW_SCREEN_TILES_W * BW_SCREEN_TILES_H];

    bw_init();
    bw_start_main(BW_DIFFICULTY_CADET);
    assert(bw_game.run_mode == BW_MODE_MAIN_MISSION);
    assert(bw_game.lives == 5u);
    assert(bw_game.continues_left == 5u);
    assert(bw_live_objects() >= 2u);
    enter_play();

    for (stage = 0; stage < BW_STAGE_COUNT; stage++) {
        uint8_t sample;
        uint16_t i;
        uint8_t solid = 0u;
        uint8_t hazard = 0u;
        uint8_t special = 0u;
        bw_start_stage(stage);
        for (sample = 0; sample < 4u; sample++) {
            bw_game.scroll_y = (uint16_t)(sample * 96u);
            bw_build_bg(map);
            for (i = 0; i < (uint16_t)(BW_SCREEN_TILES_W * BW_SCREEN_TILES_H); i++) {
                if (map[i] == BW_TILE_WALL || map[i] == BW_TILE_CRYSTAL || map[i] == BW_TILE_DESTRUCTIBLE || map[i] == BW_TILE_GATE) solid++;
                if (map[i] == BW_TILE_HAZARD || map[i] == BW_TILE_BLACK_POOL || map[i] == BW_TILE_VENT_WARN) hazard++;
                if (map[i] == BW_TILE_TURRET_MOUNT || map[i] == BW_TILE_BOSS_BODY || map[i] == BW_TILE_BLACK_POOL || map[i] == BW_TILE_CRYSTAL) special++;
            }
        }
        assert(solid > 0u);
        assert(stage == 0u || hazard > 0u || special > 0u);
    }

    bw_start_practice(2u);
    assert(bw_game.run_mode == BW_MODE_PRACTICE);
    assert(bw_game.stage == 2u);

    bw_start_boss_trial(BW_DIFFICULTY_ACE);
    assert(bw_game.run_mode == BW_MODE_BOSS_TRIAL);
    assert(bw_game.difficulty == BW_DIFFICULTY_ACE);
    assert(bw_game.lives == 2u);
    puts("PASS modes and terrain");
}

static void test_enemy_roster_and_bosses(void) {
    uint8_t seen[BW_ENEMY_TYPE_COUNT];
    uint8_t stage;
    uint8_t enemy;
    memset(seen, 0, sizeof(seen));

    for (stage = 0; stage < BW_STAGE_COUNT; stage++) {
        bw_start_stage(stage);
        bw_game.scene = BW_SCENE_PLAY;
        bw_game.invuln_timer = 255u;
        run_frames(25u);
        for (enemy = 0; enemy < BW_ENEMY_TYPE_COUNT; enemy++) {
            if (bw_count_objects_of(BW_OBJ_ENEMY, enemy)) seen[enemy] = 1u;
        }
        run_frames(96u);
        for (enemy = 0; enemy < BW_ENEMY_TYPE_COUNT; enemy++) {
            if (bw_count_objects_of(BW_OBJ_ENEMY, enemy)) seen[enemy] = 1u;
        }
        run_frames(96u);
        for (enemy = 0; enemy < BW_ENEMY_TYPE_COUNT; enemy++) {
            if (bw_count_objects_of(BW_OBJ_ENEMY, enemy)) seen[enemy] = 1u;
        }

        bw_start_stage(stage);
        bw_game.scene = BW_SCENE_PLAY;
        bw_game.invuln_timer = 255u;
        bw_game.stage_timer = 1219u;
        tick_empty();
        assert(bw_game.boss_spawned);
        assert(bw_count_objects(BW_OBJ_BOSS_PART) == 1u);
        assert(bw_boss_health_segments() == 8u);
        bw_game.frame = 0u;
        assert(sprite_flags_of_tile((uint8_t)(63u + stage)) == 0u);
        bw_game.frame = 32u;
        assert(sprite_flags_of_tile((uint8_t)(63u + stage)) == 0x20u);
    }

    for (enemy = 0; enemy < BW_ENEMY_TYPE_COUNT; enemy++) {
        assert(seen[enemy] == 1u);
    }
    puts("PASS enemy roster and bosses");
}

static void test_end_stage_boss_time_bonus(void) {
    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    bw_game.score = 0u;
    bw_game.lives = 3u;
    bw_game.shield = 1u;
    bw_game.boss_timer = 0u;
    bw_game.boss_hp = 0u;
    tick_empty();
    assert(bw_game.boss_defeated);
    assert(bw_game.score == 38000u);

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    bw_game.score = 0u;
    bw_game.lives = 3u;
    bw_game.shield = 0u;
    bw_game.medals = 1u;
    bw_game.boss_timer = 600u;
    bw_game.boss_hp = 0u;
    tick_empty();
    assert(bw_game.boss_defeated);
    assert(bw_game.score == 30000u);
    puts("PASS end stage boss time bonus");
}

static void test_main_mission_completion_unlocks_extras(void) {
    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    bw_start_stage((uint8_t)(BW_STAGE_COUNT - 1u));
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    assert(bw_game.boss_trial_unlocked == 0u);
    assert(bw_game.sound_test_unlocked == 0u);
    tick_empty();
    assert(bw_game.boss_spawned);

    bw_game.boss_hp = 0u;
    tick_empty();
    assert(bw_game.boss_defeated);
    bw_game.clear_timer = 1u;
    tick_empty();
    assert(bw_game.scene == BW_SCENE_ENDING);
    assert(bw_game.highest_stage == (uint8_t)(BW_STAGE_COUNT - 1u));
    assert(bw_game.boss_trial_unlocked == 1u);
    assert(bw_game.sound_test_unlocked == 1u);
    assert(bw_current_music_track() == 10u);
    puts("PASS main mission completion unlocks extras");
}

static void test_controls_weapons_pod_and_hud(void) {
    BWInput input;
    BWSpriteEntry sprites[BW_MAX_RENDER_SPRITES];
    char hud[21];
    char score[7];
    uint16_t scroll_before;
    uint8_t player_y_before;
    uint8_t player_y_after;
    uint8_t shot_count_before;
    uint8_t i;

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    scroll_before = bw_game.scroll_y;
    tick_empty();
    assert(bw_game.scroll_y < scroll_before);
    assert(bw_game.weapon == BW_WEAPON_NEEDLE);
    assert(bw_game.weapon_power == 1u);
    assert(bw_game.pod_state == BW_POD_ATTACHED_FRONT);
    bw_game.invuln_timer = 0u;
    bw_game.frame = 0u;
    assert(sprite_has_tile(1u));
    assert(!sprite_has_tile(5u));
    bw_game.frame = 4u;
    assert(sprite_has_tile(5u));
    assert(sprite_has_tile(8u));
    bw_game.pod_upgrade = BW_POD_CORE_SPIKE;
    assert(sprite_has_tile(21u));
    bw_game.pod_upgrade = BW_POD_CORE_NONE;
    bw_game.pod_state = BW_POD_LAUNCHED;
    bw_game.frame = 8u;
    assert(sprite_has_tile(7u));
    bw_game.pod_state = BW_POD_DISABLED;
    assert(sprite_has_tile(16u));
    bw_game.pod_state = BW_POD_ATTACHED_FRONT;
    bw_game.charge_frames = BW_CHARGE_FULL;
    bw_game.frame = 0u;
    assert(sprite_has_tile(17u));
    bw_game.frame = 8u;
    assert(!sprite_has_tile(17u));
    bw_game.charge_frames = 0u;
    bw_game.invuln_timer = 0u;
    bw_game.shield = 1u;
    bw_game.frame = 0u;
    assert(sprite_has_tile(21u));
    bw_game.frame = 8u;
    assert(!sprite_has_tile(21u));
    bw_game.shield = 0u;

    player_y_before = bw_player_y_px();
    memset(&input, 0, sizeof(input));
    input.up = 1u;
    bw_update(&input);
    player_y_after = bw_player_y_px();
    assert(player_y_after < player_y_before);
    memset(&input, 0, sizeof(input));
    bw_update(&input);

    memset(&input, 0, sizeof(input));
    input.a = 1u;
    bw_update(&input);
    assert(bw_game.pod_state == BW_POD_LAUNCHED);
    memset(&input, 0, sizeof(input));
    bw_update(&input);
    input.a = 1u;
    bw_update(&input);
    assert(bw_game.pod_state == BW_POD_RETURNING);
    assert(bw_game.last_sfx == BW_SFX_POD_RECALL);
    memset(&input, 0, sizeof(input));
    bw_update(&input);

    bw_game.pod_state = BW_POD_ATTACHED_FRONT;
    memset(&input, 0, sizeof(input));
    input.select = 1u;
    bw_update(&input);
    assert(bw_game.pod_state == BW_POD_ATTACHED_REAR);
    memset(&input, 0, sizeof(input));
    bw_update(&input);
    shot_count_before = bw_count_objects(BW_OBJ_PLAYER_SHOT);
    for (i = 0u; i < 40u && bw_count_objects(BW_OBJ_PLAYER_SHOT) <= shot_count_before; i++) tick_empty();
    assert(bw_count_objects(BW_OBJ_PLAYER_SHOT) > shot_count_before);

    memset(&input, 0, sizeof(input));
    input.b = 1u;
    bw_update(&input);
    assert(bw_count_objects(BW_OBJ_PLAYER_SHOT) > 0u);
    assert(bw_game.last_sfx == BW_SFX_PLAYER_SHOT);
    bw_update(&input);
    assert(bw_game.last_sfx == BW_SFX_CHARGE_START);
    run_frames(95u);
    assert(bw_game.charge_frames >= BW_CHARGE_FULL || bw_game.last_input_mask == 0u);

    bw_format_hud(hud);
    hud[20] = 0;
    assert(strstr(hud, "LX3") != 0);
    assert(strstr(hud, "P1") != 0);
    bw_game.score = 38000u;
    bw_format_score_6(score, bw_game.score);
    score[6] = 0;
    assert(strcmp(score, "038000") == 0);
    bw_format_hud(hud);
    hud[20] = 0;
    assert(strstr(hud, "038000") != 0);
    bw_format_score_6(score, 1000000u);
    score[6] = 0;
    assert(strcmp(score, "999999") == 0);
    assert(bw_collect_sprites(sprites, BW_MAX_RENDER_SPRITES) > 0u);
    puts("PASS controls weapons pod hud");
}

static void test_pause_quit_to_title(void) {
    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    press_start();
    assert(bw_game.scene == BW_SCENE_PAUSE);
    release_all();
    press_start_select();
    assert(bw_game.scene == BW_SCENE_TITLE);
    puts("PASS pause quit");
}

static void test_player_forward_movement_is_smoothed(void) {
    BWInput input;
    uint8_t y0;
    uint8_t y1;
    uint8_t y2;
    uint8_t y3;
    uint8_t y4;
    uint8_t y5;
    uint8_t y6;
    int16_t vy1;
    int16_t vy2;
    int16_t vy3;
    int16_t vy6;
    uint8_t previous_y;
    uint8_t current_y;
    uint8_t i;

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 0u;

    memset(&input, 0, sizeof(input));
    input.up = 1u;
    y0 = sprite_y_of_tile(1u);
    bw_update(&input);
    y1 = sprite_y_of_tile(1u);
    vy1 = bw_test_player_vy();
    bw_update(&input);
    y2 = sprite_y_of_tile(1u);
    vy2 = bw_test_player_vy();
    bw_update(&input);
    y3 = sprite_y_of_tile(1u);
    vy3 = bw_test_player_vy();
    bw_update(&input);
    y4 = sprite_y_of_tile(1u);
    bw_update(&input);
    y5 = sprite_y_of_tile(1u);

    memset(&input, 0, sizeof(input));
    bw_update(&input);
    y6 = sprite_y_of_tile(1u);
    vy6 = bw_test_player_vy();

    assert(y0 != 255u && y1 != 255u && y2 != 255u && y3 != 255u && y4 != 255u && y5 != 255u && y6 != 255u);
    assert(vy1 == (int16_t)-(BW_FIX(1) / 2));
    assert(vy2 == (int16_t)-BW_FIX(1));
    assert(vy3 == (int16_t)-BW_FIX(1));
    assert(vy6 > vy3);
    assert(vy6 < 0);
    assert(y1 <= y0);
    assert(y2 <= y1);
    assert(y3 <= y2);
    assert(y4 <= y3);
    assert(y5 <= y4);
    assert((uint8_t)(y0 - y1) <= 1u);
    assert((uint8_t)(y1 - y2) == 1u);
    assert((uint8_t)(y2 - y3) == 1u);
    assert((uint8_t)(y3 - y4) == 1u);
    assert((uint8_t)(y4 - y5) == 1u);
    assert((uint8_t)(y5 - y6) <= 1u);
    assert(y5 < y0);
    assert(y6 <= y5);

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 0u;
    bw_game.speed_level = 3u;
    memset(&input, 0, sizeof(input));
    input.up = 1u;
    previous_y = sprite_y_of_tile(1u);
    assert(previous_y != 255u);
    for (i = 0u; i < 24u; i++) {
        bw_update(&input);
        current_y = sprite_y_of_tile(1u);
        assert(current_y != 255u);
        assert(current_y <= previous_y);
        assert((uint8_t)(previous_y - current_y) <= 1u);
        previous_y = current_y;
    }
    puts("PASS player forward smoothing");
}

static void test_player_death_spawns_explosion_and_respawns(void) {
    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();

    bw_game.invuln_timer = 0u;
    bw_game.scroll_y = 39u;
    bw_game.weapon_power = 3u;
    bw_game.speed_level = 2u;
    bw_test_spawn_enemy_shot(32, 32, 0u);
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) > 0u);
    tick_empty();

    assert(bw_game.player_dead == 1u);
    assert(bw_game.lives == 2u);
    assert(bw_game.weapon_power == 2u);
    assert(bw_game.speed_level == 1u);
    assert(bw_game.respawn_timer > 0u);
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) == 0u);
    assert(bw_count_objects(BW_OBJ_EXPLOSION) > 0u);
    assert(sprite_has_tile(22u));

    run_safe_frames(6u);
    assert(sprite_has_tile(19u) || sprite_has_tile(18u));

    run_safe_frames(80u);
    assert(bw_game.player_dead == 0u);
    assert(bw_player_x_px() == 80u);
    assert(bw_player_y_px() == 122u);
    assert(bw_game.invuln_timer > 0u);
    puts("PASS player death explosion respawn");
}

static void test_shield_cell_absorbs_one_hit(void) {
    uint8_t lives_before;
    uint8_t power_before;
    uint8_t speed_before;

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 0u;
    bw_game.shield = 1u;
    bw_game.weapon_power = 3u;
    bw_game.speed_level = 2u;
    lives_before = bw_game.lives;
    power_before = bw_game.weapon_power;
    speed_before = bw_game.speed_level;

    bw_start_stage(3u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 0u;
    bw_game.shield = 1u;
    bw_game.weapon_power = power_before;
    bw_game.speed_level = speed_before;
    bw_game.lives = lives_before;
    bw_game.boss_spawned = 1u;
    bw_game.scroll_y = 70u;
    bw_game.stage_timer = 55u;
    bw_test_spawn_enemy_shot(32, 32, 0u);
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) > 0u);
    tick_empty();
    assert(!bw_game.player_dead);
    assert(bw_game.shield == 0u);
    assert(bw_game.lives == lives_before);
    assert(bw_game.weapon_power == power_before);
    assert(bw_game.speed_level == speed_before);
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) == 0u);

    bw_game.invuln_timer = 0u;
    tick_empty();
    assert(bw_game.player_dead);
    assert(bw_game.lives == (uint8_t)(lives_before - 1u));
    puts("PASS shield cell absorbs hit");
}

static void test_stage_four_vents_are_timed(void) {
    bw_init();
    bw_start_stage(3u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.boss_spawned = 1u;
    bw_game.invuln_timer = 0u;
    bw_game.scroll_y = 70u;
    bw_game.stage_timer = 0u;
    tick_empty();
    assert(!bw_game.player_dead);

    bw_game.invuln_timer = 0u;
    bw_game.stage_timer = 55u;
    tick_empty();
    assert(bw_game.player_dead);
    puts("PASS timed vents");
}

static void test_chain_core_pod_shots(void) {
    uint8_t shot_count_before;

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_DETACHED;
    bw_game.pod_upgrade = BW_POD_CORE_CHAIN;
    bw_game.frame = 31u;

    shot_count_before = bw_count_objects(BW_OBJ_PLAYER_SHOT);
    tick_empty();
    assert(bw_count_objects(BW_OBJ_PLAYER_SHOT) >= (uint8_t)(shot_count_before + 3u));

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_DETACHED;
    bw_game.pod_upgrade = BW_POD_CORE_CHAIN;
    bw_test_set_object_position(BW_OBJ_POD, 0u, 80, 80);
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 74, 67);
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 80, 67);
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 86, 67);
    bw_game.frame = 31u;
    tick_empty();
    run_safe_frames(3u);
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_SKIM_DART) == 0u);

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_DETACHED;
    bw_game.pod_upgrade = BW_POD_CORE_CHAIN;
    bw_test_set_object_position(BW_OBJ_POD, 0u, 80, 80);
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 80, 67);
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 94, 67);
    bw_game.frame = 31u;
    tick_empty();
    run_safe_frames(1u);
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_SKIM_DART) == 0u);
    puts("PASS chain core pod shots");
}

static void test_pulse_core_detached_pod_emits_shockwave(void) {
    uint8_t shot_count_before;

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_DETACHED;
    bw_game.pod_upgrade = BW_POD_CORE_PULSE;
    bw_test_set_object_position(BW_OBJ_POD, 0u, 80, 80);
    bw_game.frame = 63u;

    shot_count_before = bw_count_objects(BW_OBJ_PLAYER_SHOT);
    tick_empty();
    assert(bw_count_objects(BW_OBJ_PLAYER_SHOT) >= (uint8_t)(shot_count_before + 2u));
    assert(sprite_has_tile(15u));
    puts("PASS pulse core pod shockwave");
}

static void test_lens_core_front_pod_boosts_shot(void) {
    BWInput input;

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_test_set_object_position(BW_OBJ_PLAYER, 0u, 80, 122);
    bw_test_spawn_enemy(BW_ENEMY_MUD_CRAWLER, 80, 96);
    memset(&input, 0, sizeof(input));
    input.b = 1u;
    bw_update(&input);
    run_safe_frames(4u);
    assert(bw_test_enemy_hp(BW_ENEMY_MUD_CRAWLER) == 1);

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_upgrade = BW_POD_CORE_LENS;
    bw_test_set_object_position(BW_OBJ_PLAYER, 0u, 80, 122);
    bw_test_spawn_enemy(BW_ENEMY_MUD_CRAWLER, 80, 96);
    memset(&input, 0, sizeof(input));
    input.b = 1u;
    bw_update(&input);
    run_safe_frames(4u);
    assert(bw_test_enemy_hp(BW_ENEMY_MUD_CRAWLER) < 0);
    puts("PASS lens core pod shot boost");
}

static void test_spark_net_level_three_chains_to_nearby_enemy(void) {
    BWInput input;

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.weapon = BW_WEAPON_SPARK;
    bw_game.weapon_power = 2u;
    bw_test_set_object_position(BW_OBJ_PLAYER, 0u, 80, 122);
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 80, 115);
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 94, 115);
    memset(&input, 0, sizeof(input));
    input.b = 1u;
    bw_update(&input);
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_SKIM_DART) == 1u);

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.weapon = BW_WEAPON_SPARK;
    bw_game.weapon_power = 3u;
    bw_test_set_object_position(BW_OBJ_PLAYER, 0u, 80, 122);
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 80, 115);
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 94, 115);
    memset(&input, 0, sizeof(input));
    input.b = 1u;
    bw_update(&input);
    run_safe_frames(1u);
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_SKIM_DART) == 0u);
    puts("PASS spark net chain");
}

static void test_spark_net_detached_pod_source(void) {
    uint8_t shot_count_before;

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.weapon = BW_WEAPON_SPARK;
    bw_game.weapon_power = 2u;
    bw_game.pod_state = BW_POD_DETACHED;
    bw_test_set_object_position(BW_OBJ_POD, 0u, 80, 80);
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 80, 69);
    bw_game.frame = 31u;

    shot_count_before = bw_count_objects(BW_OBJ_PLAYER_SHOT);
    tick_empty();
    assert(bw_count_objects(BW_OBJ_PLAYER_SHOT) > shot_count_before);
    assert(sprite_has_tile(15u));
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_SKIM_DART) == 0u);
    puts("PASS spark net pod source");
}

static void test_spark_net_charge_creates_player_ring(void) {
    BWInput input;
    BWSpriteEntry sprites[BW_MAX_RENDER_SPRITES];
    uint8_t count;
    uint8_t i;
    uint8_t spark_tiles;
    uint8_t left_arc;
    uint8_t right_arc;
    uint8_t top_arc;

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.weapon = BW_WEAPON_SPARK;
    bw_game.weapon_power = 3u;
    bw_test_set_object_position(BW_OBJ_PLAYER, 0u, 80, 122);
    bw_game.charge_frames = BW_CHARGE_FULL;
    bw_game.last_input_mask = 0x20u;

    memset(&input, 0, sizeof(input));
    bw_update(&input);

    count = bw_collect_sprites(sprites, BW_MAX_RENDER_SPRITES);
    spark_tiles = 0u;
    left_arc = 0u;
    right_arc = 0u;
    top_arc = 0u;
    for (i = 0u; i < count; i++) {
        if (sprites[i].tile == 15u) {
            spark_tiles++;
            if (sprites[i].x < 72u && sprites[i].y >= 116u) left_arc = 1u;
            if (sprites[i].x > 82u && sprites[i].y >= 116u) right_arc = 1u;
            if (sprites[i].x >= 72u && sprites[i].x <= 82u && sprites[i].y < 112u) top_arc = 1u;
        }
    }
    assert(spark_tiles >= 3u);
    assert(left_arc && right_arc && top_arc);
    puts("PASS spark net charge ring");
}

static void test_mine_wake_charge_explodes_in_cross(void) {
    BWInput input;
    uint8_t i;

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.weapon = BW_WEAPON_MINE;
    bw_game.weapon_power = 3u;
    bw_test_set_object_position(BW_OBJ_PLAYER, 0u, 80, 100);
    bw_game.charge_frames = BW_CHARGE_FULL;
    bw_game.last_input_mask = 0x20u;

    memset(&input, 0, sizeof(input));
    bw_update(&input);
    assert(count_sprite_tiles(14u, 15u) == 1u);

    for (i = 0u; i < 70u && count_sprite_tiles(14u, 15u) < 4u; i++) run_safe_frames(1u);
    assert(count_sprite_tiles(14u, 15u) >= 4u);
    puts("PASS mine wake charge cross");
}

static void test_mine_wake_level_two_drifts_upward(void) {
    BWInput input;
    uint8_t y0;
    uint8_t y1;

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.weapon = BW_WEAPON_MINE;
    bw_game.weapon_power = 2u;
    bw_test_set_object_position(BW_OBJ_PLAYER, 0u, 80, 100);

    memset(&input, 0, sizeof(input));
    input.b = 1u;
    bw_update(&input);
    y0 = sprite_y_of_tile(14u);
    assert(y0 != 255u);
    run_safe_frames(4u);
    y1 = sprite_y_of_tile(14u);
    assert(y1 != 255u);
    assert(y1 < y0);
    puts("PASS mine wake level two drift");
}

static void test_rear_pod_launches_mines_backward(void) {
    BWInput input;
    uint8_t y0;
    uint8_t y1;

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.weapon = BW_WEAPON_MINE;
    bw_game.weapon_power = 2u;
    bw_game.pod_state = BW_POD_ATTACHED_REAR;
    bw_game.pod_mount = 1u;
    bw_game.frame = 31u;

    memset(&input, 0, sizeof(input));
    bw_update(&input);
    y0 = sprite_y_of_tile(14u);
    assert(y0 != 255u);
    run_safe_frames(1u);
    y1 = sprite_y_of_tile(14u);
    assert(y1 != 255u);
    assert(y1 > y0);
    puts("PASS rear pod mine wake");
}

static void test_pod_blocks_enemy_shots(void) {
    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_ATTACHED_FRONT;
    bw_test_spawn_enemy_shot(80, 110, 0u);
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) == 1u);
    tick_empty();
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) == 0u);
    assert(bw_game.last_sfx == BW_SFX_ENEMY_HIT);

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_DETACHED;
    bw_test_set_object_position(BW_OBJ_POD, 0u, 80, 80);
    bw_test_spawn_enemy_shot(80, 80, 0u);
    tick_empty();
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) == 0u);

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_ATTACHED_FRONT;
    bw_test_spawn_enemy_shot(80, 110, 1u);
    tick_empty();
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) == 1u);

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    enter_play();
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_ATTACHED_FRONT;
    bw_game.pod_upgrade = BW_POD_CORE_GUARD;
    bw_test_spawn_enemy_shot(80, 110, 1u);
    tick_empty();
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) == 0u);
    puts("PASS pod blocks enemy shots");
}

static void test_launched_pod_returns_from_walls(void) {
    uint8_t map[BW_SCREEN_TILES_W * BW_SCREEN_TILES_H];
    uint8_t x;
    uint8_t y;
    uint8_t found;

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.scroll_y = 400u;
    bw_build_bg(map);

    found = 0u;
    for (y = 5u; y < 16u && !found; y++) {
        for (x = 1u; x + 1u < BW_SCREEN_TILES_W && !found; x++) {
            uint8_t tile = map[(uint16_t)y * BW_SCREEN_TILES_W + x];
            if (tile == BW_TILE_WALL || tile == BW_TILE_DESTRUCTIBLE || tile == BW_TILE_GATE || tile == BW_TILE_CRYSTAL) {
                found = 1u;
            }
        }
    }
    assert(found);
    x--;
    y--;

    bw_game.pod_state = BW_POD_LAUNCHED;
    bw_test_set_object_position(BW_OBJ_POD, 0u, (int16_t)((x << 3u) + 4u), (int16_t)((y << 3u) + 4u));
    tick_empty();
    assert(bw_game.pod_state == BW_POD_RETURNING);
    puts("PASS pod wall return");
}

static void test_launched_pod_returns_from_large_enemy(void) {
    bw_init();
    bw_start_stage(1u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_LAUNCHED;
    bw_test_set_object_position(BW_OBJ_POD, 0u, 80, 72);
    bw_test_spawn_enemy(BW_ENEMY_SHELLBACK, 80, 72);
    tick_empty();
    assert(bw_game.pod_state == BW_POD_RETURNING);
    puts("PASS pod large enemy return");
}

static void test_shellback_front_armor(void) {
    int16_t hp;

    bw_init();
    bw_start_stage(1u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_test_spawn_enemy(BW_ENEMY_SHELLBACK, 80, 72);
    hp = bw_test_enemy_hp(BW_ENEMY_SHELLBACK);
    assert(hp == 4);
    bw_test_spawn_player_shot(80, 76, 1u);
    tick_empty();
    assert(bw_count_objects(BW_OBJ_PLAYER_SHOT) == 0u);
    assert(bw_test_enemy_hp(BW_ENEMY_SHELLBACK) == hp);

    bw_init();
    bw_start_stage(1u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_test_spawn_enemy(BW_ENEMY_SHELLBACK, 80, 72);
    hp = bw_test_enemy_hp(BW_ENEMY_SHELLBACK);
    bw_test_spawn_player_shot(80, 68, 1u);
    tick_empty();
    assert(bw_test_enemy_hp(BW_ENEMY_SHELLBACK) == (int16_t)(hp - 1));
    puts("PASS shellback front armor");
}

static void test_enemy_variants(void) {
    uint8_t y_basic;
    uint8_t y_ash;
    int16_t hp;

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.next_wave = 2000u;
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 80, 24);
    run_safe_frames(2u);
    y_basic = sprite_y_of_tile((uint8_t)(40u + BW_ENEMY_SKIM_DART));

    bw_init();
    bw_start_stage(3u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.next_wave = 2000u;
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 80, 24);
    run_safe_frames(2u);
    y_ash = sprite_y_of_tile((uint8_t)(40u + BW_ENEMY_SKIM_DART));
    assert(y_basic != 255u && y_ash != 255u);
    assert(y_ash > y_basic);

    bw_init();
    bw_start_stage(3u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.next_wave = 2000u;
    bw_test_spawn_enemy(BW_ENEMY_REEF_TURRET, 80, 24);
    run_safe_frames(55u);
    assert(bw_count_objects_of(BW_OBJ_ENEMY_SHOT, 1u) > 0u);

    bw_init();
    bw_start_stage(5u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.next_wave = 2000u;
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 80, 78);
    bw_test_spawn_player_shot(80, 78, 1u);
    tick_empty();
    assert(bw_count_objects_of(BW_OBJ_ENEMY_SHOT, 0u) > 0u);

    bw_init();
    bw_start_stage(5u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.next_wave = 2000u;
    bw_test_spawn_enemy(BW_ENEMY_SHELLBACK, 80, 72);
    hp = bw_test_enemy_hp(BW_ENEMY_SHELLBACK);
    bw_test_spawn_player_shot(80, 76, 1u);
    tick_empty();
    assert(bw_test_enemy_hp(BW_ENEMY_SHELLBACK) == hp);
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) >= 2u);

    bw_init();
    bw_start_stage(5u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.next_wave = 2000u;
    bw_test_spawn_enemy(BW_ENEMY_SHELLBACK, 80, 72);
    bw_test_spawn_player_shot(80, 68, 4u);
    tick_empty();
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_SHELLBACK) == 0u);
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_RIFT_LARVA) > 0u);
    puts("PASS enemy variants");
}

static void test_signal_wasp_fires_diagonal_shot(void) {
    uint8_t x0;
    uint8_t y0;
    uint8_t x1;
    uint8_t y1;
    uint8_t i;

    bw_init();
    bw_start_stage(4u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_test_spawn_enemy(BW_ENEMY_SIGNAL_WASP, 80, 40);
    for (i = 0u; i < 8u && bw_count_objects(BW_OBJ_ENEMY_SHOT) == 0u; i++) tick_empty();
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) > 0u);
    x0 = sprite_x_of_tile(18u);
    y0 = sprite_y_of_tile(18u);
    tick_empty();
    x1 = sprite_x_of_tile(18u);
    y1 = sprite_y_of_tile(18u);
    assert(x0 != 255u && y0 != 255u && x1 != 255u && y1 != 255u);
    assert(x1 != x0);
    assert(y1 > y0);
    puts("PASS signal wasp diagonal shot");
}

static void test_split_gull_fires_one_bullet(void) {
    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_test_spawn_enemy(BW_ENEMY_SPLIT_GULL, 80, 24);
    run_frames(36u);
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) == 1u);
    puts("PASS split gull bullet");
}

static void test_reef_turret_aims_at_player(void) {
    uint8_t x0;
    uint8_t y0;
    uint8_t x1;
    uint8_t y1;

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_test_set_object_position(BW_OBJ_PLAYER, 0u, 120, 122);
    bw_test_spawn_enemy(BW_ENEMY_REEF_TURRET, 80, 24);
    run_frames(50u);
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) == 1u);
    x0 = sprite_x_of_tile(18u);
    y0 = sprite_y_of_tile(18u);
    tick_empty();
    x1 = sprite_x_of_tile(18u);
    y1 = sprite_y_of_tile(18u);
    assert(x0 != 255u && y0 != 255u && x1 != 255u && y1 != 255u);
    assert(x1 > x0);
    assert(y1 > y0);
    puts("PASS reef turret aims");
}

static void test_returning_pod_damages_enemies(void) {
    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_RETURNING;
    bw_test_set_object_position(BW_OBJ_POD, 0u, 80, 72);
    bw_test_spawn_enemy(BW_ENEMY_SKIM_DART, 80, 78);
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_SKIM_DART) == 1u);
    tick_empty();
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_SKIM_DART) == 0u);
    puts("PASS returning pod damages enemies");
}

static void test_spike_core_increases_pod_contact_damage(void) {
    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_RETURNING;
    bw_test_set_object_position(BW_OBJ_POD, 0u, 80, 72);
    bw_test_spawn_enemy(BW_ENEMY_MUD_CRAWLER, 80, 78);
    tick_empty();
    assert(bw_test_enemy_hp(BW_ENEMY_MUD_CRAWLER) == 1);

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_RETURNING;
    bw_game.pod_upgrade = BW_POD_CORE_SPIKE;
    bw_test_set_object_position(BW_OBJ_POD, 0u, 80, 72);
    bw_test_spawn_enemy(BW_ENEMY_MUD_CRAWLER, 80, 78);
    tick_empty();
    assert(bw_test_enemy_hp(BW_ENEMY_MUD_CRAWLER) < 0);
    puts("PASS spike core contact damage");
}

static void test_pod_core_restores_disabled_pod(void) {
    BWInput input;
    uint16_t i;

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.midboss_spawned = 1u;
    bw_game.stage_timer = 664u;
    bw_game.next_wave = 665u;
    tick_empty();
    assert(bw_count_objects_of(BW_OBJ_PICKUP, BW_PICKUP_POD_CORE) > 0u);

    bw_game.boss_spawned = 1u;
    bw_game.pod_state = BW_POD_DISABLED;
    bw_game.pod_disabled_timer = 255u;
    bw_game.pod_upgrade = BW_POD_CORE_NONE;
    memset(&input, 0, sizeof(input));
    input.right = 1u;
    for (i = 0u; i < 20u; i++) {
        bw_game.invuln_timer = 255u;
        bw_update(&input);
    }
    memset(&input, 0, sizeof(input));
    for (i = 0u; i < 215u && bw_game.pod_upgrade == BW_POD_CORE_NONE; i++) {
        bw_game.invuln_timer = 255u;
        bw_update(&input);
    }
    assert(bw_game.pod_upgrade == BW_POD_CORE_SPIKE);
    assert(bw_game.pod_disabled_timer == 0u);
    tick_empty();
    assert(bw_game.pod_state == BW_POD_ATTACHED_FRONT);
    puts("PASS pod core restores pod");
}

static void test_pod_contact_damages_boss(void) {
    BWInput input;
    uint16_t hp_before;
    uint8_t i;

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.boss_spawned = 1u;
    memset(&input, 0, sizeof(input));
    input.right = 1u;
    for (i = 0u; i < 22u; i++) bw_update(&input);
    release_all();

    bw_game.boss_spawned = 0u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    hp_before = bw_game.boss_hp;

    press_a();
    release_all();
    run_safe_frames(34u);
    assert(bw_game.boss_hp < hp_before);
    assert(bw_game.pod_state == BW_POD_RETURNING || bw_game.pod_state == BW_POD_ATTACHED_FRONT);

    bw_init();
    bw_start_stage(BW_BOSS_CINDER_TREAD);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    bw_game.boss_hp = (uint16_t)(bw_game.boss_max_hp / 4u);
    tick_empty();
    assert(bw_game.boss_phase == 2u);
    hp_before = bw_game.boss_hp;
    bw_game.pod_state = BW_POD_LAUNCHED;
    bw_test_set_object_position(BW_OBJ_BOSS_PART, BW_BOSS_CINDER_TREAD, 80, 80);
    bw_test_set_object_position(BW_OBJ_POD, 0u, 80, 80);
    tick_empty();
    assert(bw_game.boss_hp <= (uint16_t)(hp_before - 3u));
    puts("PASS pod boss contact");
}

static void test_music_track_routing(void) {
    uint8_t stage;

    bw_init();
    assert(bw_current_music_track() == 1u);

    for (stage = 0u; stage < BW_STAGE_COUNT; stage++) {
        bw_start_stage(stage);
        bw_game.scene = BW_SCENE_PLAY;
        assert(bw_current_music_track() == (uint8_t)(2u + stage));
    }

    bw_game.boss_spawned = 1u;
    bw_game.stage = 0u;
    bw_game.boss_phase = 0u;
    assert(bw_current_music_track() == 8u);

    bw_game.stage = BW_BOSS_BLACKWATER_CORE;
    bw_game.boss_phase = 2u;
    assert(bw_current_music_track() == 9u);

    bw_game.boss_spawned = 0u;
    bw_game.scene = BW_SCENE_ENDING;
    assert(bw_current_music_track() == 10u);

    bw_game.scene = BW_SCENE_GAME_OVER;
    assert(bw_current_music_track() == 11u);

    bw_game.scene = BW_SCENE_OPTIONS;
    bw_game.option_choice = 2u;
    bw_game.sound_test_unlocked = 1u;
    bw_game.last_input_mask = 0u;
    press_right();
    assert(bw_game.last_sfx == BW_SFX_PLAYER_SHOT);
    puts("PASS music track routing");
}

static void test_password_roundtrip(void) {
    char password[BW_PASSWORD_LEN + 1u];
    uint8_t i;
    bw_init();
    bw_start_main(BW_DIFFICULTY_CADET);
    bw_game.highest_stage = 4u;
    bw_game.stage = 3u;
    bw_game.lives = 5u;
    bw_game.weapon = BW_WEAPON_SPARK;
    bw_game.weapon_power = 3u;
    bw_game.speed_level = 2u;
    bw_game.medals = 0x2du;
    bw_make_password(password);
    assert(strlen(password) == BW_PASSWORD_LEN);
    assert(password[0] == 'W' && password[4] == '-' && password[8] == '-');
    for (i = 0u; i < BW_PASSWORD_LEN; i++) {
        assert(!(password[i] >= 'a' && password[i] <= 'z'));
    }

    bw_init();
    assert(bw_load_password(password) == 1u);
    assert(bw_game.highest_stage == 4u);
    assert(bw_game.difficulty == BW_DIFFICULTY_CADET);
    assert(bw_game.lives == 5u);
    assert(bw_game.weapon == BW_WEAPON_SPARK);
    assert(bw_game.weapon_power == 3u);
    assert(bw_game.speed_level == 2u);
    assert(bw_game.medals == 0x2du);

    password[11] = (password[11] == '0') ? '1' : '0';
    assert(bw_load_password(password) == 0u);
    puts("PASS password");
}

static void test_password_entry_flow(void) {
    char password[BW_PASSWORD_LEN + 1u];
    char old_char;

    bw_init();
    bw_start_main(BW_DIFFICULTY_CADET);
    bw_game.highest_stage = 3u;
    bw_game.stage = 3u;
    bw_game.lives = 4u;
    bw_game.weapon = BW_WEAPON_DRILL;
    bw_game.weapon_power = 2u;
    bw_game.speed_level = 2u;
    bw_game.medals = 0x15u;
    bw_make_password(password);

    bw_init();
    bw_game.title_choice = 1u;
    press_start();
    assert(bw_game.scene == BW_SCENE_PASSWORD);
    assert(bw_game.password_mode == 1u);
    assert(bw_game.password_cursor == 5u);
    release_all();

    strcpy(bw_game.password, password);
    press_start();
    assert(bw_game.scene == BW_SCENE_STAGE_INTRO);
    assert(bw_game.run_mode == BW_MODE_MAIN_MISSION);
    assert(bw_game.stage == 3u);
    assert(bw_game.highest_stage == 3u);
    assert(bw_game.difficulty == BW_DIFFICULTY_CADET);
    assert(bw_game.lives == 4u);
    assert(bw_game.weapon == BW_WEAPON_DRILL);
    assert(bw_game.weapon_power == 2u);
    assert(bw_game.speed_level == 2u);
    assert(bw_game.medals == 0x15u);

    bw_init();
    bw_game.scene = BW_SCENE_PASSWORD;
    bw_game.password_mode = 1u;
    bw_game.password_cursor = 5u;
    strcpy(bw_game.password, password);
    bw_game.password[11] = (bw_game.password[11] == '0') ? '1' : '0';
    press_start();
    assert(bw_game.scene == BW_SCENE_PASSWORD);
    assert(bw_game.password_error_timer > 0u);
    assert(bw_game.last_sfx == BW_SFX_WARNING);
    release_all();

    press_right();
    assert(bw_game.password_cursor == 6u);
    release_all();
    old_char = bw_game.password[6];
    press_up();
    assert(bw_game.password[6] != old_char);
    release_all();
    press_select();
    assert(bw_game.scene == BW_SCENE_TITLE);
    puts("PASS password entry");
}

static void test_password_cadence_after_stage_clear(void) {
    bw_init();
    bw_start_main(BW_DIFFICULTY_CADET);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.boss_defeated = 1u;
    bw_game.clear_timer = 1u;
    tick_empty();
    assert(bw_game.scene == BW_SCENE_PASSWORD);

    bw_init();
    bw_start_main(BW_DIFFICULTY_PILOT);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.boss_defeated = 1u;
    bw_game.clear_timer = 1u;
    tick_empty();
    assert(bw_game.scene == BW_SCENE_STAGE_CLEAR);

    bw_start_stage(1u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.boss_defeated = 1u;
    bw_game.clear_timer = 1u;
    tick_empty();
    assert(bw_game.scene == BW_SCENE_PASSWORD);

    bw_init();
    bw_start_main(BW_DIFFICULTY_ACE);
    bw_start_stage(1u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.boss_defeated = 1u;
    bw_game.clear_timer = 1u;
    tick_empty();
    assert(bw_game.scene == BW_SCENE_STAGE_CLEAR);
    puts("PASS password cadence");
}

static void test_practice_stage_select(void) {
    bw_init();
    bw_game.practice_unlocked = 1u;
    bw_game.highest_stage = 3u;
    bw_game.title_choice = 1u;
    press_start();
    assert(bw_game.scene == BW_SCENE_STAGE_SELECT);
    assert(bw_game.selected_stage == 3u);
    release_all();

    press_left();
    assert(bw_game.selected_stage == 2u);
    release_all();
    press_right();
    assert(bw_game.selected_stage == 3u);
    release_all();
    press_right();
    assert(bw_game.selected_stage == 0u);
    release_all();
    press_select();
    assert(bw_game.scene == BW_SCENE_TITLE);
    release_all();

    bw_game.title_choice = 1u;
    press_start();
    release_all();
    press_left();
    release_all();
    press_start();
    assert(bw_game.run_mode == BW_MODE_PRACTICE);
    assert(bw_game.stage == 2u);
    assert(bw_game.scene == BW_SCENE_STAGE_INTRO);
    assert(bw_game.lives == 3u);
    assert(bw_game.continues_left == 0u);
    assert(bw_game.weapon == BW_WEAPON_NEEDLE);
    assert(bw_game.weapon_power == 1u);
    assert(bw_game.speed_level == 1u);
    assert(bw_game.shield == 0u);
    puts("PASS practice stage select");
}

static void test_checkpoints_and_continues(void) {
    bw_init();
    bw_start_main(BW_DIFFICULTY_CADET);
    enter_play();
    run_safe_frames(620u);
    assert(bw_game.checkpoint == 1u);

    bw_game.scene = BW_SCENE_GAME_OVER;
    bw_game.title_choice = 0u;
    bw_game.continues_left = 2u;
    bw_game.last_input_mask = 0u;
    press_start();
    assert(bw_game.continues_left == 1u);
    assert(bw_game.stage == 0u);
    assert(bw_game.checkpoint == 1u);
    assert(bw_game.stage_timer > 500u);
    assert(bw_game.stage_timer < 700u);
    assert(!bw_game.boss_spawned);
    release_all();

    bw_start_main(BW_DIFFICULTY_PILOT);
    bw_start_stage(3u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    assert(bw_game.checkpoint == 2u);
    bw_game.scene = BW_SCENE_GAME_OVER;
    bw_game.title_choice = 0u;
    bw_game.continues_left = 1u;
    bw_game.last_input_mask = 0u;
    press_start();
    assert(bw_game.continues_left == 0u);
    assert(bw_game.stage == 3u);
    assert(bw_game.checkpoint == 2u);
    assert(bw_game.stage_timer > 1000u);
    assert(bw_game.boss_spawned);
    release_all();

    bw_start_main(BW_DIFFICULTY_ACE);
    bw_start_stage(4u);
    bw_game.scene = BW_SCENE_GAME_OVER;
    bw_game.checkpoint = 2u;
    bw_game.boss_spawned = 1u;
    bw_game.title_choice = 0u;
    bw_game.continues_left = 1u;
    bw_game.last_input_mask = 0u;
    press_start();
    assert(bw_game.stage == 4u);
    assert(bw_game.checkpoint == 0u);
    assert(bw_game.stage_timer == 0u);
    assert(!bw_game.boss_spawned);
    puts("PASS checkpoints and continues");
}

static void test_mid_stage_minibosses(void) {
    uint8_t stage;
    uint8_t before;

    for (stage = 0u; stage < BW_STAGE_COUNT; stage++) {
        bw_init();
        bw_start_stage(stage);
        bw_game.scene = BW_SCENE_PLAY;
        bw_game.invuln_timer = 255u;
        bw_game.stage_timer = 609u;
        bw_game.next_wave = 2000u;
        bw_game.midboss_spawned = 0u;
        before = bw_count_objects(BW_OBJ_ENEMY);
        tick_empty();
        assert(bw_game.checkpoint == 1u);
        assert(bw_game.midboss_spawned == 1u);
        assert(bw_count_objects(BW_OBJ_ENEMY) > before);
        assert(bw_game.last_sfx == BW_SFX_WARNING);
    }

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 609u;
    bw_game.next_wave = 2000u;
    tick_empty();
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_REEF_TURRET) == 1u);
    before = sprite_x_of_tile((uint8_t)(40u + BW_ENEMY_REEF_TURRET));
    run_safe_frames(12u);
    assert(sprite_x_of_tile((uint8_t)(40u + BW_ENEMY_REEF_TURRET)) > before);
    bw_test_spawn_player_shot((int16_t)(sprite_x_of_tile((uint8_t)(40u + BW_ENEMY_REEF_TURRET)) + 4u), (int16_t)(sprite_y_of_tile((uint8_t)(40u + BW_ENEMY_REEF_TURRET)) + 4u), 12u);
    tick_empty();
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_REEF_TURRET) == 0u);

    bw_init();
    bw_start_stage(2u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 609u;
    bw_game.next_wave = 2000u;
    tick_empty();
    run_safe_frames(32u);
    assert(bw_count_objects_of(BW_OBJ_ENEMY_SHOT, 1u) > 0u);

    bw_init();
    bw_start_stage(4u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 609u;
    bw_game.next_wave = 2000u;
    tick_empty();
    run_safe_frames(24u);
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_SIGNAL_WASP) >= 2u);

    bw_init();
    bw_start_stage(5u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 609u;
    bw_game.next_wave = 2000u;
    tick_empty();
    run_safe_frames(32u);
    assert(bw_count_objects_of(BW_OBJ_HAZARD, 1u) > 0u);
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_CORE_EYE) == 1u);
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_RIFT_LARVA) >= 2u);

    bw_init();
    bw_start_main(BW_DIFFICULTY_CADET);
    bw_start_stage(2u);
    bw_game.scene = BW_SCENE_GAME_OVER;
    bw_game.checkpoint = 1u;
    bw_game.continues_left = 1u;
    bw_game.title_choice = 0u;
    bw_game.last_input_mask = 0u;
    press_start();
    assert(bw_game.midboss_spawned == 1u);
    assert(bw_game.stage_timer == 610u);
    enter_play();
    tick_empty();
    assert(bw_count_objects(BW_OBJ_ENEMY) == 0u);
    puts("PASS mid-stage minibosses");
}

static void test_boss_trial_chains_bosses(void) {
    uint8_t stage;

    bw_init();
    bw_start_boss_trial(BW_DIFFICULTY_PILOT);
    assert(bw_game.run_mode == BW_MODE_BOSS_TRIAL);
    assert(bw_game.stage == 0u);
    assert(bw_game.boss_trial_stage == 0u);
    assert(bw_game.stage_timer > 1000u);
    assert(bw_game.scroll_y > 300u);
    assert(bw_game.scroll_y < 600u);

    for (stage = 0u; stage < BW_STAGE_COUNT; stage++) {
        enter_play();
        tick_empty();
        assert(bw_game.stage == stage);
        assert(bw_game.boss_trial_stage == stage);
        assert(bw_game.boss_spawned);
        assert(bw_game.checkpoint == 2u);

        bw_game.invuln_timer = 255u;
        bw_game.boss_defeated = 1u;
        bw_game.clear_timer = 1u;
        tick_empty();
        if (stage + 1u < BW_STAGE_COUNT) {
            assert(bw_game.stage == (uint8_t)(stage + 1u));
            assert(bw_game.boss_trial_stage == (uint8_t)(stage + 1u));
            assert(bw_game.scene == BW_SCENE_STAGE_INTRO);
            assert(bw_game.stage_timer > 1000u);
            assert(bw_game.scroll_y > 300u);
            assert(bw_game.scroll_y < 600u);
            assert(!bw_game.boss_spawned);
        }
    }

    assert(bw_game.scene == BW_SCENE_ENDING);
    assert(bw_game.boss_trial_unlocked == 1u);
    assert(bw_game.sound_test_unlocked == 1u);
    puts("PASS boss trial chains bosses");
}

static void test_boss_damage_feedback(void) {
    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    assert(bw_count_objects(BW_OBJ_EXPLOSION) == 0u);
    bw_game.last_sfx = BW_SFX_NONE;
    bw_test_spawn_player_shot(80, 35, 6u);
    tick_empty();
    assert(bw_count_objects(BW_OBJ_EXPLOSION) > 0u);
    assert(bw_game.last_sfx == BW_SFX_BOSS_DAMAGE);
    assert(bw_boss_health_segments() < 8u);
    puts("PASS boss damage feedback");
}

static uint16_t setup_mirror_manta_reflection(uint8_t weapon) {
    bw_init();
    bw_start_stage(1u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.midboss_spawned = 1u;
    bw_game.next_wave = 1300u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    bw_game.boss_hp = (uint16_t)((bw_game.boss_max_hp * 2u) / 3u - 1u);
    tick_empty();
    assert(bw_game.boss_phase == 1u);
    bw_test_set_object_position(BW_OBJ_BOSS_PART, BW_BOSS_MIRROR_MANTA, 80, 88);
    bw_game.weapon = weapon;
    bw_game.fire_cooldown = 0u;
    return bw_game.boss_hp;
}

static void test_mirror_manta_reflects_non_drill_shots(void) {
    uint16_t hp_before;
    uint8_t enemy_shots_before;
    uint8_t reflected;
    uint8_t i;

    hp_before = setup_mirror_manta_reflection(BW_WEAPON_NEEDLE);
    enemy_shots_before = bw_count_objects(BW_OBJ_ENEMY_SHOT);
    press_b();
    reflected = 0u;
    for (i = 0u; i < 6u && !reflected; i++) {
        run_safe_frames(1u);
        reflected = (uint8_t)(bw_count_objects(BW_OBJ_ENEMY_SHOT) > enemy_shots_before);
    }
    assert(reflected);
    assert(sprite_has_tile(18u));
    assert(bw_game.boss_hp == hp_before);

    hp_before = setup_mirror_manta_reflection(BW_WEAPON_DRILL);
    press_b();
    for (i = 0u; i < 6u && bw_game.boss_hp == hp_before; i++) run_safe_frames(1u);
    assert(bw_game.boss_hp < hp_before);
    puts("PASS mirror manta reflection");
}

static void test_blackwater_core_escape_scrolls_downward(void) {
    uint8_t map[BW_SCREEN_TILES_W * BW_SCREEN_TILES_H];
    uint16_t scroll_before;
    uint8_t x_before;
    uint8_t x_after;

    bw_init();
    bw_start_stage(BW_BOSS_BLACKWATER_CORE);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    assert(count_sprite_tiles(65u, 69u) == 4u);
    run_safe_frames(16u);
    assert(bw_count_objects_of(BW_OBJ_HAZARD, 1u) > 0u);
    run_safe_frames(16u);
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_RIFT_LARVA) > 0u);
    bw_game.scroll_y = 0u;
    scroll_before = bw_game.scroll_y;
    bw_game.boss_hp = (uint16_t)(bw_game.boss_max_hp / 3u - 1u);
    tick_empty();
    assert(bw_game.boss_phase == 2u);
    assert(bw_current_music_track() == 9u);
    assert(bw_game.scroll_y > scroll_before);
    assert(count_sprite_tiles(65u, 69u) == 1u);
    x_before = sprite_x_of_tile(68u);
    run_safe_frames(1u);
    x_after = sprite_x_of_tile(68u);
    assert(x_after > (uint8_t)(x_before + 1u) || x_after < (uint8_t)(x_before - 1u));
    bw_build_bg(map);
    assert(map[(uint16_t)6u * BW_SCREEN_TILES_W + 3u] == BW_TILE_WALL);
    assert(map[(uint16_t)6u * BW_SCREEN_TILES_W + 16u] == BW_TILE_WALL);
    puts("PASS blackwater core escape scroll");
}

static void test_blackwater_core_shell_nodes_gate_brain(void) {
    uint16_t hp_before;
    uint8_t i;

    bw_init();
    bw_start_stage(BW_BOSS_BLACKWATER_CORE);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    assert(bw_game.boss_phase == 0u);
    hp_before = bw_game.boss_hp;

    for (i = 0u; i < 3u; i++) {
        bw_test_set_object_position(BW_OBJ_BOSS_PART, BW_BOSS_BLACKWATER_CORE, 80, 35);
        bw_test_spawn_player_shot(80, 35, 1u);
        tick_empty();
    }
    tick_empty();
    assert(bw_game.boss_hp == (uint16_t)(hp_before - 36u));
    assert(bw_game.boss_phase == 0u);

    bw_test_set_object_position(BW_OBJ_BOSS_PART, BW_BOSS_BLACKWATER_CORE, 80, 35);
    bw_test_spawn_player_shot(80, 35, 1u);
    tick_empty();
    tick_empty();
    assert(bw_game.boss_hp == (uint16_t)(hp_before - 48u));
    assert(bw_game.boss_phase == 1u);
    puts("PASS blackwater core shell nodes");
}

static void test_blackwater_core_brain_shields_rotate(void) {
    uint16_t hp_before;
    uint8_t x0;
    uint8_t x1;
    uint8_t shot_x0;
    uint8_t shot_x1;

    bw_init();
    bw_start_stage(BW_BOSS_BLACKWATER_CORE);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    bw_game.boss_hp = (uint16_t)((bw_game.boss_max_hp * 2u) / 3u - 1u);
    tick_empty();
    assert(bw_game.boss_phase == 1u);
    bw_game.frame = 0u;
    assert(count_sprite_tiles(21u, 22u) == 2u);
    x0 = sprite_x_of_tile(21u);
    bw_game.frame = 32u;
    x1 = sprite_x_of_tile(21u);
    assert(x0 != 255u && x1 != 255u);
    assert(x0 != x1);
    hp_before = bw_game.boss_hp;
    bw_game.frame = 31u;
    bw_test_spawn_player_shot(80, 35, 6u);
    tick_empty();
    assert(bw_game.boss_hp == hp_before);
    bw_game.frame = 63u;
    bw_test_spawn_player_shot(80, 35, 6u);
    tick_empty();
    assert(bw_game.boss_hp < hp_before);

    bw_init();
    bw_start_stage(BW_BOSS_BLACKWATER_CORE);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    bw_game.boss_hp = (uint16_t)((bw_game.boss_max_hp * 2u) / 3u - 1u);
    tick_empty();
    run_safe_frames(15u);
    assert(bw_count_objects_of(BW_OBJ_ENEMY_SHOT, 0u) == 2u);

    bw_init();
    bw_start_stage(BW_BOSS_BLACKWATER_CORE);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    bw_game.boss_hp = (uint16_t)((bw_game.boss_max_hp * 2u) / 3u - 1u);
    tick_empty();
    run_safe_frames(63u);
    assert(bw_count_objects_of(BW_OBJ_HAZARD, 1u) == 3u);

    bw_init();
    bw_start_stage(BW_BOSS_BLACKWATER_CORE);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    bw_test_set_object_position(BW_OBJ_PLAYER, 0u, 32, 122);
    bw_game.boss_hp = (uint16_t)((bw_game.boss_max_hp * 2u) / 3u - 1u);
    tick_empty();
    run_safe_frames(30u);
    bw_game.last_input_mask = 0x08u;
    tick_empty();
    assert(bw_count_objects_of(BW_OBJ_ENEMY_SHOT, 1u) == 1u);
    shot_x0 = sprite_x_of_tile(19u);
    run_safe_frames(1u);
    shot_x1 = sprite_x_of_tile(19u);
    assert(shot_x1 < shot_x0);

    bw_init();
    bw_start_stage(BW_BOSS_BLACKWATER_CORE);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    bw_test_set_object_position(BW_OBJ_PLAYER, 0u, 128, 122);
    bw_game.boss_hp = (uint16_t)((bw_game.boss_max_hp * 2u) / 3u - 1u);
    tick_empty();
    run_safe_frames(30u);
    bw_game.last_input_mask = 0x04u;
    tick_empty();
    assert(bw_count_objects_of(BW_OBJ_ENEMY_SHOT, 1u) == 1u);
    shot_x0 = sprite_x_of_tile(19u);
    run_safe_frames(1u);
    shot_x1 = sprite_x_of_tile(19u);
    assert(shot_x1 > shot_x0);
    puts("PASS blackwater core brain shields");
}

static void test_laser_warnings_and_boss_mechanics(void) {
    uint8_t y_before;
    uint8_t boss_x;
    uint8_t lockjaw_x;
    uint8_t lockjaw_shot_x;
    uint8_t enemy_count;
    uint8_t i;
    uint16_t scroll_before;
    uint16_t hp_before;

    bw_init();
    bw_start_stage(2u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 189u;
    bw_game.next_wave = 190u;
    tick_empty();
    assert(bw_count_objects_of(BW_OBJ_ENEMY, BW_ENEMY_CORE_EYE) >= 2u);
    run_frames(34u);
    assert(bw_count_objects(BW_OBJ_HAZARD) > 0u);

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1130u;
    bw_game.last_sfx = BW_SFX_NONE;
    scroll_before = bw_game.scroll_y;
    tick_empty();
    assert(bw_game.scroll_y == scroll_before);
    assert(bw_game.last_sfx == BW_SFX_WARNING);

    bw_init();
    bw_start_stage(0u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    bw_game.boss_hp = (uint16_t)((bw_game.boss_max_hp * 2u) / 3u - 1u);
    run_safe_frames(32u);
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) > 0u);
    boss_x = sprite_x_of_tile(63u);
    assert((uint8_t)(sprite_x_of_tile(18u) + 10u) < boss_x || sprite_x_of_tile(18u) > (uint8_t)(boss_x + 10u));

    bw_init();
    bw_start_stage(2u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    run_safe_frames(8u);
    assert(bw_game.boss_phase == 0u);
    assert(bw_count_objects_of(BW_OBJ_HAZARD, 1u) > 0u);

    bw_init();
    bw_start_stage(2u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    bw_test_set_object_position(BW_OBJ_PLAYER, 0u, 32, 122);
    bw_game.boss_hp = (uint16_t)(bw_game.boss_max_hp / 2u);
    run_safe_frames(32u);
    assert(bw_game.boss_phase == 1u);
    assert(bw_count_objects(BW_OBJ_ENEMY_SHOT) > 0u);
    lockjaw_x = sprite_x_of_tile(63u);
    lockjaw_shot_x = sprite_x_of_tile(18u);
    assert(lockjaw_x != 255u && lockjaw_shot_x != 255u);
    assert((uint8_t)(lockjaw_shot_x + 10u) < lockjaw_x || lockjaw_shot_x > (uint8_t)(lockjaw_x + 10u));

    bw_init();
    bw_start_stage(2u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    bw_game.boss_hp = (uint16_t)(bw_game.boss_max_hp / 4u);
    y_before = bw_player_y_px();
    run_frames(6u);
    assert(bw_player_y_px() < y_before);

    bw_init();
    bw_start_stage(3u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    bw_game.boss_hp = (uint16_t)((bw_game.boss_max_hp * 2u) / 3u - 1u);
    enemy_count = bw_count_objects(BW_OBJ_ENEMY);
    tick_empty();
    assert(bw_game.boss_guard == 4u);
    assert(bw_count_objects(BW_OBJ_ENEMY) >= (uint8_t)(enemy_count + 4u));
    bw_test_set_object_position(BW_OBJ_BOSS_PART, BW_BOSS_CINDER_TREAD, 80, 80);
    hp_before = bw_game.boss_hp;
    bw_test_spawn_player_shot(80, 80, 10u);
    tick_empty();
    assert(bw_game.boss_hp == hp_before);
    run_safe_frames(340u);
    assert(bw_game.boss_guard == 0u);
    bw_test_set_object_position(BW_OBJ_BOSS_PART, BW_BOSS_CINDER_TREAD, 80, 80);
    hp_before = bw_game.boss_hp;
    bw_test_spawn_player_shot(80, 80, 10u);
    tick_empty();
    assert(bw_game.boss_hp < hp_before);
    bw_game.boss_hp = (uint16_t)(bw_game.boss_max_hp / 4u);
    for (i = 0u; i < 96u && bw_count_objects(BW_OBJ_HAZARD) == 0u; i++) run_safe_frames(1u);
    assert(bw_game.boss_phase == 2u);
    assert(bw_count_objects(BW_OBJ_HAZARD) > 0u);

    bw_init();
    bw_start_stage(4u);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.invuln_timer = 255u;
    bw_game.stage_timer = 1219u;
    tick_empty();
    assert(bw_game.boss_spawned);
    bw_game.boss_hp = (uint16_t)((bw_game.boss_max_hp * 2u) / 3u - 1u);
    tick_empty();
    assert(bw_game.boss_phase == 1u);
    assert(bw_count_objects(BW_OBJ_BOSS_PART) == 1u);
    assert(bw_count_objects_of(BW_OBJ_HAZARD, 0u) >= 2u);
    bw_game.boss_hp = (uint16_t)(bw_game.boss_max_hp / 4u);
    run_frames(64u);
    assert(bw_game.boss_phase == 2u);
    assert(bw_count_objects_of(BW_OBJ_HAZARD, 1u) > 0u);
    puts("PASS laser warnings and boss mechanics");
}

int main(void) {
    test_static_content();
    test_start_modes_and_terrain();
    test_stage_motion_direction();
    test_player_shots_open_terrain();
    test_ash_flats_tank_wrecks_scroll_downward();
    test_hidden_terrain_pickups();
    test_pickups_drift_and_bounce();
    test_important_pickups_blink_before_despawn();
    test_rare_one_up_pickup_spawns();
    test_pickup_scoring_and_power_caps();
    test_side_enemy_entry_cue();
    test_difficulty_bullet_speeds();
    test_enemy_roster_and_bosses();
    test_end_stage_boss_time_bonus();
    test_main_mission_completion_unlocks_extras();
    test_controls_weapons_pod_and_hud();
    test_pause_quit_to_title();
    test_player_forward_movement_is_smoothed();
    test_player_death_spawns_explosion_and_respawns();
    test_shield_cell_absorbs_one_hit();
    test_stage_four_vents_are_timed();
    test_chain_core_pod_shots();
    test_pulse_core_detached_pod_emits_shockwave();
    test_lens_core_front_pod_boosts_shot();
    test_spark_net_level_three_chains_to_nearby_enemy();
    test_spark_net_detached_pod_source();
    test_spark_net_charge_creates_player_ring();
    test_mine_wake_charge_explodes_in_cross();
    test_mine_wake_level_two_drifts_upward();
    test_rear_pod_launches_mines_backward();
    test_pod_blocks_enemy_shots();
    test_launched_pod_returns_from_walls();
    test_launched_pod_returns_from_large_enemy();
    test_shellback_front_armor();
    test_enemy_variants();
    test_signal_wasp_fires_diagonal_shot();
    test_split_gull_fires_one_bullet();
    test_reef_turret_aims_at_player();
    test_returning_pod_damages_enemies();
    test_spike_core_increases_pod_contact_damage();
    test_pod_core_restores_disabled_pod();
    test_pod_contact_damages_boss();
    test_music_track_routing();
    test_password_roundtrip();
    test_password_entry_flow();
    test_password_cadence_after_stage_clear();
    test_practice_stage_select();
    test_checkpoints_and_continues();
    test_mid_stage_minibosses();
    test_boss_trial_chains_bosses();
    test_boss_damage_feedback();
    test_mirror_manta_reflects_non_drill_shots();
    test_blackwater_core_escape_scrolls_downward();
    test_blackwater_core_shell_nodes_gate_brain();
    test_blackwater_core_brain_shields_rotate();
    test_laser_warnings_and_boss_mechanics();
    puts("All C tests passed.");
    return 0;
}
