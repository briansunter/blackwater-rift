#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "game-logic.h"
#include "game-logic-internal.h"
#include "game-logic-test.h"

#define EXPORT_FRAME_W BW_SCREEN_TILES_W
#define EXPORT_FRAME_H BW_SCREEN_TILES_H
#define EXPORT_NORMAL_STAGE_END 1220u
#define EXPORT_MID_STAGE_CHECKPOINT 610u
#define EXPORT_BOSS_SCROLL_Y (BW_STAGE_SCROLL_START - 1129u)

static void tick_empty(void) {
    BWInput input;
    memset(&input, 0, sizeof(input));
    bw_update(&input);
}

static void setup_play(uint8_t stage, uint16_t scroll_y) {
    bw_init();
    bw_game.lives = 3u;
    bw_game.weapon_power = 1u;
    bw_game.speed_level = 1u;
    bw_game.bombs = 3u;
    bw_game.scene = bw_start_stage(stage);
    bw_game.scene = BW_SCENE_PLAY;
    bw_game.scroll_y = scroll_y;
    bw_game.invuln_timer = 0u;
}

static void setup_opening(uint8_t stage) {
    setup_play(stage, BW_STAGE_SCROLL_START);
    bw_game.stage_timer = 17u;
    bw_game.next_wave = 18u;
    bw_game.invuln_timer = 255u;
    tick_empty();
    tick_empty();
    bw_game.invuln_timer = 0u;
}

static void setup_midstage(uint8_t stage) {
    setup_play(stage, (uint16_t)(BW_STAGE_SCROLL_START - EXPORT_MID_STAGE_CHECKPOINT));
    bw_game.stage_timer = (uint16_t)(EXPORT_MID_STAGE_CHECKPOINT - 1u);
    bw_game.next_wave = 2000u;
    bw_game.invuln_timer = 255u;
    tick_empty();
    tick_empty();
    bw_game.invuln_timer = 0u;
}

static void setup_boss(uint8_t stage) {
    setup_play(stage, EXPORT_BOSS_SCROLL_Y);
    bw_game.stage_timer = (uint16_t)(EXPORT_NORMAL_STAGE_END - 1u);
    bw_game.next_wave = 2000u;
    bw_game.midboss_spawned = 1u;
    bw_game.invuln_timer = 255u;
    tick_empty();
    tick_empty();
    bw_game.invuln_timer = 0u;
}

static void print_u8_array(const uint8_t *values, uint16_t count) {
    uint16_t i;
    putchar('[');
    for (i = 0u; i < count; i++) {
        if (i) putchar(',');
        printf("%u", values[i]);
    }
    putchar(']');
}

static void print_sprites(const BWSpriteEntry *sprites, uint8_t count) {
    uint8_t i;
    putchar('[');
    for (i = 0u; i < count; i++) {
        if (i) putchar(',');
        printf("{\"tile\":%u,\"x\":%u,\"y\":%u,\"flags\":%u}",
            sprites[i].tile,
            sprites[i].x,
            sprites[i].y,
            sprites[i].flags);
    }
    putchar(']');
}

static void build_hud_detail(char *line) {
    uint8_t i;
    uint8_t cursor;
    memset(line, ' ', 20u);
    line[20] = 0;

    if (bw_game.boss_spawned && !bw_game.boss_defeated) {
        uint8_t segs;
        line[0] = 'B'; line[1] = 'O'; line[2] = 'S'; line[3] = 'S';
        segs = bw_boss_health_segments();
        for (i = 0u; i < 8u; i++) line[5u + i] = (i < segs) ? 'X' : '-';
        line[15] = 'S';
        line[16] = (char)('1' + bw_game.stage);
        return;
    }

    line[0] = 'S';
    line[1] = (char)('1' + bw_game.stage);
    line[2] = ' ';
    cursor = 3u;
    for (i = 0u; bw_stage_name(bw_game.stage)[i] && cursor < 20u; i++) {
        line[cursor++] = bw_stage_name(bw_game.stage)[i];
    }
}

static void print_json_string(const char *value) {
    putchar('"');
    while (*value) {
        if (*value == '"' || *value == '\\') putchar('\\');
        putchar(*value);
        value++;
    }
    putchar('"');
}

static void print_frame(uint8_t stage, const char *view) {
    uint8_t map[EXPORT_FRAME_W * EXPORT_FRAME_H];
    BWSpriteEntry sprites[BW_MAX_RENDER_SPRITES];
    uint8_t sprite_count;
    char hud[21];
    char hud_detail[21];

    bw_build_bg(map);
    sprite_count = bw_collect_sprites(sprites, BW_MAX_RENDER_SPRITES);
    bw_format_hud(hud);
    hud[20] = 0;
    build_hud_detail(hud_detail);

    printf("{\"stage\":%u,\"stageName\":\"%s\",\"view\":\"%s\",",
        stage,
        bw_stage_name(stage),
        view);
    printf("\"scrollY\":%u,\"boss\":%u,\"bossPhase\":%u,",
        bw_game.scroll_y,
        (uint8_t)(bw_game.boss_spawned && !bw_game.boss_defeated),
        bw_game.boss_phase);
    printf("\"activeVent\":%u,", (unsigned)(stage == BW_BOSS_CINDER_TREAD && (bw_game.stage_timer & 32u)));
    printf("\"hud\":");
    print_json_string(hud);
    printf(",\"hudDetail\":");
    print_json_string(hud_detail);
    putchar(',');
    printf("\"map\":");
    print_u8_array(map, (uint16_t)(EXPORT_FRAME_W * EXPORT_FRAME_H));
    printf(",\"sprites\":");
    print_sprites(sprites, sprite_count);
    putchar('}');
}

int main(void) {
    uint8_t stage;
    uint8_t first = 1u;
    printf("{\"width\":%u,\"height\":%u,\"tileSize\":8,\"frames\":[",
        EXPORT_FRAME_W,
        EXPORT_FRAME_H);

    for (stage = 0u; stage < BW_STAGE_COUNT; stage++) {
        setup_opening(stage);
        if (!first) putchar(',');
        print_frame(stage, "opening");
        first = 0u;

        setup_midstage(stage);
        putchar(',');
        print_frame(stage, "midstage");

        setup_boss(stage);
        putchar(',');
        print_frame(stage, "boss");
    }

    printf("]}\n");
    return 0;
}
