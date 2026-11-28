#include <stdint.h>
#include <string.h>

#include "game-logic.h"
#include "game-logic-internal.h"

#ifndef __SDCC
#include "game-logic-test.h"
#endif

#define BW_TILE_PX 8u
#define BW_PLAY_TOP 16u
#define BW_PLAYER_MIN_X 8
#define BW_PLAYER_MAX_X 144
#define BW_PLAYER_MAX_Y 132
#define BW_NORMAL_STAGE_END 1220u
#define BW_MID_STAGE_CHECKPOINT 610u
#define BW_BOSS_WARNING_FRAMES 90u
#define BW_CHAIN_TIME 90u
#define BW_PLAYER_BASE_SPEED ((BW_FIX(1) * 5) / 2)
#define BW_PLAYER_SPEED_STEP ((BW_FIX(1) * 1) / 2)
#define BW_PLAYER_ACCEL ((BW_FIX(1) * 3) / 2)
#define BW_TERRAIN_OPEN_MAX 12u
#define BW_HAZARD_WARNING 0u
#define BW_HAZARD_ACTIVE 1u

typedef struct BWCollider {
    int8_t ox;
    int8_t oy;
    uint8_t w;
    uint8_t h;
} BWCollider;

typedef struct BWRender {
    uint8_t tile;
    uint8_t flags;
} BWRender;

BWGame bw_game;

#define BW_POOL_CAP 64u

typedef struct BWPoolRow {
    BWPosition pos;
    BWVelocity vel;
    BWCollider col;
    BWObject   obj;
    BWRender   ren;
} BWPoolRow;

static BWPoolRow bw_pool[BW_POOL_CAP];
static uint8_t   bw_pool_alive[BW_POOL_CAP];
static uint8_t   bw_pool_gen[BW_POOL_CAP];
static uint8_t   bw_pool_free[BW_POOL_CAP];
static uint8_t   bw_pool_free_top;
/* Exclusive upper bound on live slots. Preserve slot order during mutation. */
static uint8_t   bw_pool_end;

static uint8_t terrain_open_count;
static uint8_t terrain_open_stage[BW_TERRAIN_OPEN_MAX];
static uint8_t terrain_open_x[BW_TERRAIN_OPEN_MAX];
static uint16_t terrain_open_row[BW_TERRAIN_OPEN_MAX];

#ifndef __SDCC
static const char *const stage_names[BW_STAGE_COUNT] = {
    "SUNKEN DOCKS",
    "GLASS REEF",
    "BONE CANAL",
    "ASH FLATS",
    "NIGHT RELAY",
    "RIFT HEART"
};

static const char *const difficulty_names[3] = {
    "CADET",
    "PILOT",
    "ACE"
};

static const char *const boss_names[BW_BOSS_COUNT] = {
    "DOCKMAW BARGE",
    "MIRROR MANTA",
    "LOCKJAW ENGINE",
    "CINDER TREAD",
    "STORM WRAITH",
    "BLACKWATER CORE"
};

static const char *const weapon_names[BW_WEAPON_COUNT] = {
    "NEEDLE",
    "FAN",
    "DRILL",
    "MINE",
    "SPARK"
};

#endif

static const uint8_t enemy_hp[BW_ENEMY_TYPE_COUNT] = {
    1u, 1u, 2u, 3u, 2u, 4u, 2u, 1u, 1u, 8u, 2u, 5u
};

static const uint8_t brain_shield_x[4] = { 232u, 252u, 20u, 252u };

static const uint16_t enemy_score[BW_ENEMY_TYPE_COUNT] = {
    100u, 150u, 200u, 500u, 250u, 400u, 300u, 200u, 250u, 800u, 300u, 700u
};

static const uint16_t score_places[5] = {
    10000u, 1000u, 100u, 10u, 1u
};

static uint8_t enter_password_scene(uint8_t entry_mode);
static uint8_t enter_practice_select(void);
static uint8_t update_stage_select(uint8_t mask);
static uint8_t update_password(uint8_t mask);
static void set_sfx(uint8_t sfx);
static void spawn_pickup(uint8_t pickup, int16_t x, int16_t y);
static uint8_t start_boss_trial_stage(uint8_t stage);
static void detonate_bomb(void);

static uint8_t edge_pressed(uint8_t mask, uint8_t bit) {
    return (uint8_t)(((mask & bit) != 0u) && ((bw_game.last_input_mask & bit) == 0u));
}

static uint8_t input_mask(const BWInput *input) {
    uint8_t mask;
    mask = 0u;
    if (input == 0) return 0u;
    if (input->up) mask |= 0x01u;
    if (input->down) mask |= 0x02u;
    if (input->left) mask |= 0x04u;
    if (input->right) mask |= 0x08u;
    if (input->a) mask |= 0x10u;
    if (input->b) mask |= 0x20u;
    if (input->start) mask |= 0x40u;
    if (input->select) mask |= 0x80u;
    return mask;
}

static uint8_t fire_bit(void) {
    return (bw_game.button_layout == BW_LAYOUT_ALTERNATE) ? 0x20u : 0x10u;
}

static uint8_t bomb_bit(void) {
    return (bw_game.button_layout == BW_LAYOUT_ALTERNATE) ? 0x10u : 0x20u;
}

static int32_t clamp_fix_i32(int32_t value, uint8_t lo, uint8_t hi) {
    int32_t min_value;
    int32_t max_value;
    min_value = BW_FIX(lo);
    max_value = BW_FIX(hi);
    if (value < min_value) return min_value;
    if (value > max_value) return max_value;
    return value;
}

static int16_t fix_to_render_px(int32_t value) {
    return (int16_t)((value + (BW_FIX(1) / 2)) >> BW_FP_SHIFT);
}

/* World objects advance on the original 30 Hz logical tick. On the render
 * frame between logical ticks, show the midpoint without changing gameplay
 * speed, timers, collisions, or spawn timing. */
static int16_t half_velocity_for_render(int16_t velocity) {
    int32_t magnitude = velocity;
    if (magnitude < 0) magnitude = -magnitude;
    magnitude = (magnitude + 1) / 2;
    return (int16_t)(velocity < 0 ? -magnitude : magnitude);
}

static int16_t approach_i16(int16_t current, int16_t target, int16_t step) {
    if (current < target) {
        current = (int16_t)(current + step);
        if (current > target) current = target;
    } else if (current > target) {
        current = (int16_t)(current - step);
        if (current < target) current = target;
    }
    return current;
}

static int16_t player_move_speed(void) {
    return (int16_t)(BW_PLAYER_BASE_SPEED + (int16_t)(bw_game.speed_level * BW_PLAYER_SPEED_STEP));
}

uint8_t difficulty_lives(uint8_t difficulty) {
    if (difficulty == BW_DIFFICULTY_CADET) return 5u;
    if (difficulty == BW_DIFFICULTY_ACE) return 2u;
    return 3u;
}

static uint8_t difficulty_continues(uint8_t difficulty) {
    if (difficulty == BW_DIFFICULTY_ACE) return 1u;
    return difficulty_lives(difficulty);
}

int16_t difficulty_bullet_speed(void) {
    if (bw_game.difficulty == BW_DIFFICULTY_CADET) return BW_FIX(1);
    if (bw_game.difficulty == BW_DIFFICULTY_ACE) return (int16_t)(BW_FIX(2) + BW_FIX(1) / 2);
    return BW_FIX(2);
}

static uint8_t tile_solid(uint8_t tile) {
    return (uint8_t)(
        tile == BW_TILE_WALL ||
        tile == BW_TILE_DESTRUCTIBLE ||
        tile == BW_TILE_TURRET_MOUNT ||
        tile == BW_TILE_GATE ||
        tile == BW_TILE_CRYSTAL ||
        tile == BW_TILE_BOSS_BODY);
}

static uint8_t tile_hazard(uint8_t tile) {
    if (tile == BW_TILE_VENT_WARN) return (uint8_t)(bw_game.stage_timer & 32u);
    return (uint8_t)(
        tile == BW_TILE_HAZARD ||
        tile == BW_TILE_BLACK_POOL);
}

void move_downscreen_object(BWPosition *p, BWVelocity *v) {
    p->x += v->x;
    p->y += v->y;
}

static void advance_stage_scroll(void) {
    if (bw_game.scroll_y >= 1u) bw_game.scroll_y -= 1u;
    else bw_game.scroll_y = 0u;
}

static uint16_t scroll_for_stage_timer(uint16_t timer) {
    if (timer >= (uint16_t)(BW_NORMAL_STAGE_END - BW_BOSS_WARNING_FRAMES)) {
        timer = (uint16_t)(BW_NORMAL_STAGE_END - BW_BOSS_WARNING_FRAMES - 1u);
    }
    return (uint16_t)(BW_STAGE_SCROLL_START - timer);
}

static uint16_t next_wave_after_timer(uint16_t timer) {
    return (uint16_t)(((timer / 95u) + 1u) * 95u);
}

static uint8_t stage_floor_tile(uint8_t stage) {
    return (stage == 0u || stage == 2u) ? BW_TILE_WATER : BW_TILE_GROUND;
}

static uint8_t terrain_open_at(uint8_t stage, uint8_t x, uint16_t row) {
    uint8_t i;
    for (i = 0u; i < terrain_open_count; i++) {
        if (terrain_open_stage[i] == stage && terrain_open_x[i] == x && terrain_open_row[i] == row) return 1u;
    }
    return 0u;
}

/* The renderer patches opened tiles in place. Map rows follow the render
 * convention: a world row `r` is drawn at BG map row (r + 2) mod 32. */
static void record_terrain_patch(uint8_t x, uint16_t world_row) {
    uint8_t slot;
    if (bw_game.terrain_patch_count >= BW_TERRAIN_PATCH_MAX) {
        bw_game.terrain_patch_full = 1u;
        return;
    }
    slot = bw_game.terrain_patch_count;
    bw_game.terrain_patch_x[slot] = x;
    bw_game.terrain_patch_row[slot] = (uint8_t)((world_row + 2u) & 31u);
    bw_game.terrain_patch_count = (uint8_t)(slot + 1u);
}

uint8_t bw_take_terrain_patches(uint8_t *out_x, uint8_t *out_row, uint8_t max_count) BW_BANKED {
    uint8_t count;
    uint8_t i;
    count = bw_game.terrain_patch_count;
    if (bw_game.terrain_patch_full) {
        bw_game.terrain_patch_count = 0u;
        bw_game.terrain_patch_full = 0u;
        return BW_TERRAIN_PATCH_FULL;
    }
    if (count > max_count) count = max_count;
    for (i = 0u; i < count; i++) {
        out_x[i] = bw_game.terrain_patch_x[i];
        out_row[i] = bw_game.terrain_patch_row[i];
    }
    bw_game.terrain_patch_count = 0u;
    return count;
}

static void open_terrain(uint8_t stage, uint8_t x, uint16_t row) {
    uint8_t slot;
    if (terrain_open_at(stage, x, row)) return;
    slot = terrain_open_count;
    if (slot < BW_TERRAIN_OPEN_MAX) terrain_open_count++;
    else {
        slot = (uint8_t)(bw_game.frame % BW_TERRAIN_OPEN_MAX);
        /* The evicted tile reverts to its solid form; patch that cell too. */
        record_terrain_patch(terrain_open_x[slot], terrain_open_row[slot]);
    }
    terrain_open_stage[slot] = stage;
    terrain_open_x[slot] = x;
    terrain_open_row[slot] = row;
    record_terrain_patch(x, row);
}

static uint8_t stage_0_tile_at(uint8_t x, uint16_t row) {
    uint8_t band = (uint8_t)(row & 31u);
    if ((x < 4u || x > 15u) && band < 24u) return BW_TILE_WALL;
    if ((x == 5u || x == 14u) && (band == 10u || band == 11u)) return BW_TILE_TURRET_MOUNT;
    if ((x == 9u || x == 10u) && band == 18u) return BW_TILE_HAZARD;
    if ((x == 7u || x == 12u) && band == 26u) return BW_TILE_DESTRUCTIBLE;
    if ((band == 2u || band == 3u) && x > 4u && x < 15u) return BW_TILE_LOW_OBSTACLE;
    if ((((row + (uint16_t)(x * 7u)) & 31u) == 4u) && x > 4u && x < 15u) return BW_TILE_LOW_OBSTACLE;
    return BW_TILE_WATER;
}

static uint8_t stage_1_tile_at(uint8_t x, uint16_t row) {
    uint8_t band = (uint8_t)(row & 31u);
    uint8_t drift = (uint8_t)((row + (uint16_t)(x * 5u)) & 31u);
    if ((x == 6u || x == 13u) && band == 22u) return BW_TILE_DESTRUCTIBLE;
    if ((x == 8u || x == 11u) && (band == 6u || band == 7u)) return BW_TILE_HAZARD;
    if ((x == 3u || x == 16u) && band > 6u && band < 28u) return BW_TILE_CRYSTAL;
    if ((x == 5u || x == 14u) && band >= 12u && band <= 14u) return BW_TILE_CRYSTAL;
    if ((drift == 2u || drift == 3u) && x > 2u && x < 17u) return BW_TILE_LOW_OBSTACLE;
    if ((((row + (uint16_t)(x * 3u)) & 15u) == 0u) && x > 4u && x < 15u) return BW_TILE_LOW_OBSTACLE;
    return BW_TILE_GROUND;
}

static uint8_t stage_2_tile_at(uint8_t x, uint16_t row) {
    uint8_t band = (uint8_t)(row & 31u);
    if ((x < 3u || x > 16u) || ((row / 12u) & 1u && (x == 8u || x == 11u))) return BW_TILE_WALL;
    if ((x == 9u || x == 10u) && band == 14u) return BW_TILE_GATE;
    if ((x == 6u || x == 13u) && band == 24u) return BW_TILE_DESTRUCTIBLE;
    if ((x == 4u || x == 15u) && (band == 20u || band == 21u)) return BW_TILE_TURRET_MOUNT;
    if ((band & 7u) == 3u && x > 3u && x < 16u) return BW_TILE_LOW_OBSTACLE;
    return BW_TILE_WATER;
}

static uint8_t stage_3_tile_at(uint8_t x, uint16_t row) {
    uint8_t band = (uint8_t)(row & 31u);
    if ((x < 2u || x > 17u) && band < 25u) return BW_TILE_WALL;
    if ((x == 6u || x == 13u) && band == 9u) return BW_TILE_WALL;
    if (((row + x) & 15u) == 0u) return BW_TILE_VENT_WARN;
    if ((((row + (uint16_t)(x * 3u)) & 31u) == 12u) && x > 2u && x < 17u) return BW_TILE_LOW_OBSTACLE;
    return BW_TILE_GROUND;
}

static uint8_t stage_4_tile_at(uint8_t x, uint16_t row) {
    uint8_t band = (uint8_t)(row & 31u);
    if ((x == 2u || x == 17u) && band < 28u) return BW_TILE_WALL;
    if (((row + (uint16_t)(x * 5u)) & 31u) == 8u) return BW_TILE_BLACK_POOL;
    if ((x == 8u || x == 11u) && band == 25u) return BW_TILE_DESTRUCTIBLE;
    if ((x == 5u || x == 14u) && band == 17u) return BW_TILE_TURRET_MOUNT;
    if ((band == 4u || band == 5u) && x > 3u && x < 16u) return BW_TILE_LOW_OBSTACLE;
    return BW_TILE_GROUND;
}

static uint8_t stage_5_tile_at(uint8_t x, uint16_t row) {
    uint8_t band = (uint8_t)(row & 31u);
    if (((row / 10u) & 1u) && (x < 5u || x > 14u)) return BW_TILE_WALL;
    if (!((row / 10u) & 1u) && (x == 8u || x == 11u) && band < 12u) return BW_TILE_WALL;
    if ((x == 9u || x == 10u) && band == 22u) return BW_TILE_DESTRUCTIBLE;
    if (((row + x) & 23u) == 3u) return BW_TILE_BLACK_POOL;
    if ((band == 6u || band == 7u) && (x == 4u || x == 15u)) return BW_TILE_LOW_OBSTACLE;
    if ((((row + (uint16_t)(x * 7u)) & 31u) == 16u) && x > 3u && x < 16u) return BW_TILE_LOW_OBSTACLE;
    return BW_TILE_GROUND;
}

static uint8_t stage_base_tile_at(uint8_t stage, uint8_t x, uint16_t row) {
    if (x == 0u || x == 19u) return BW_TILE_WALL;
    switch (stage) {
        case 0: return stage_0_tile_at(x, row);
        case 1: return stage_1_tile_at(x, row);
        case 2: return stage_2_tile_at(x, row);
        case 3: return stage_3_tile_at(x, row);
        case 4: return stage_4_tile_at(x, row);
        default: return stage_5_tile_at(x, row);
    }
}

static uint8_t stage_tile_at(uint8_t stage, uint8_t x, uint16_t row) {
    uint8_t tile;
    if (stage == BW_BOSS_BLACKWATER_CORE && bw_game.boss_phase == 2u && (x < 4u || x > 15u)) return BW_TILE_WALL;
    tile = stage_base_tile_at(stage, x, row);
    if ((tile == BW_TILE_DESTRUCTIBLE || tile == BW_TILE_GATE) && terrain_open_at(stage, x, row)) return stage_floor_tile(stage);
    return tile;
}

static uint8_t tile_at_screen(uint8_t x_px, uint8_t y_px) {
    uint16_t row;
    uint8_t tx;
    if (y_px < BW_PLAY_TOP) return BW_TILE_EMPTY;
    tx = (uint8_t)(x_px >> 3);
    row = (uint16_t)((bw_game.scroll_y + (uint16_t)(y_px - BW_PLAY_TOP)) >> 3);
    return stage_tile_at(bw_game.stage, tx, row);
}

static uint8_t player_overlaps_tile_kind(BWPosition *p, uint8_t hazard) {
    int16_t x;
    int16_t y;
    uint8_t left;
    uint8_t right;
    uint8_t top;
    uint8_t bottom;
    uint8_t tile;

    x = (int16_t)(p->x >> BW_FP_SHIFT);
    y = (int16_t)(p->y >> BW_FP_SHIFT);
    left = (uint8_t)(x - 4);
    right = (uint8_t)(x + 3);
    top = (uint8_t)(y - 4);
    bottom = (uint8_t)(y + 3);
    tile = tile_at_screen(left, top);
    if (hazard ? tile_hazard(tile) : tile_solid(tile)) return 1u;
    tile = tile_at_screen(right, top);
    if (hazard ? tile_hazard(tile) : tile_solid(tile)) return 1u;
    tile = tile_at_screen(left, bottom);
    if (hazard ? tile_hazard(tile) : tile_solid(tile)) return 1u;
    tile = tile_at_screen(right, bottom);
    return (uint8_t)(hazard ? tile_hazard(tile) : tile_solid(tile));
}

static uint8_t shot_open_terrain(int16_t x_px, int16_t y_px, uint8_t w, uint8_t h) {
    uint16_t row;
    uint8_t tx;
    uint8_t ty;
    uint8_t tile;
    if (x_px < 0 || y_px < (int16_t)BW_PLAY_TOP) return 0u;
    tx = (uint8_t)((uint16_t)(x_px + (int16_t)(w >> 1u)) >> 3);
    ty = (uint8_t)(y_px + (int16_t)(h >> 1u));
    if (tx >= BW_SCREEN_TILES_W || ty >= BW_SCREEN_H) return 0u;
    row = (uint16_t)((bw_game.scroll_y + (uint16_t)(ty - BW_PLAY_TOP)) >> 3);
    tile = stage_tile_at(bw_game.stage, tx, row);
    if (tile == BW_TILE_CRYSTAL) {
        fire_enemy_shot(x_px, y_px, 0, difficulty_bullet_speed(), 0u);
        return 1u;
    }
    if (tile != BW_TILE_DESTRUCTIBLE && tile != BW_TILE_GATE) return 0u;
    open_terrain(bw_game.stage, tx, row);
    if (tile == BW_TILE_DESTRUCTIBLE) {
        uint8_t pickup;
        pickup = (uint8_t)(BW_PICKUP_POWER + ((bw_game.stage + tx + (uint8_t)row) & 3u));
        if (!bw_game.medal_spawned && (((uint8_t)row + tx + bw_game.stage) & 1u) == 0u) {
            pickup = BW_PICKUP_RIFT_MEDAL;
            bw_game.medal_spawned = 1u;
        }
        spawn_pickup(pickup, (int16_t)((uint16_t)tx * 8u + 4u), (int16_t)ty);
    }
    set_sfx(BW_SFX_ENEMY_HIT);
    return 1u;
}

static void bw_pool_init(void) {
    uint8_t i;
    for (i = 0u; i < BW_POOL_CAP; i++) {
        bw_pool_alive[i] = 0u;
        bw_pool_gen[i] = 1u;
        bw_pool_free[i] = (uint8_t)(BW_POOL_CAP - 1u - i);
    }
    bw_pool_end = 0u;
    bw_pool_free_top = BW_POOL_CAP;
}

static BWHandle bw_pool_spawn(void) {
    uint8_t slot;
    if (bw_pool_free_top == 0u) return BW_HANDLE_NULL;
    bw_pool_free_top--;
    slot = bw_pool_free[bw_pool_free_top];
    bw_pool_alive[slot] = 1u;
    if (slot >= bw_pool_end) bw_pool_end = (uint8_t)(slot + 1u);
    return BW_MAKE_HANDLE(slot, bw_pool_gen[slot]);
}

void bw_pool_despawn(BWHandle h) {
    uint8_t slot;
    if (BW_HANDLE_IS_NULL(h)) return;
    slot = BW_HANDLE_SLOT(h);
    if (slot >= BW_POOL_CAP) return;
    if (!bw_pool_alive[slot]) return;
    if (bw_pool_gen[slot] != BW_HANDLE_GEN(h)) return;
    bw_pool_alive[slot] = 0u;
    bw_pool_gen[slot]++;
    if (bw_pool_gen[slot] == 0u) bw_pool_gen[slot] = 1u;
    bw_pool_free[bw_pool_free_top++] = slot;
    while (bw_pool_end && !bw_pool_alive[bw_pool_end - 1u]) bw_pool_end--;
}

static uint8_t bw_handle_live(BWHandle h) {
    uint8_t slot;
    if (BW_HANDLE_IS_NULL(h)) return 0u;
    slot = BW_HANDLE_SLOT(h);
    if (slot >= BW_POOL_CAP) return 0u;
    if (!bw_pool_alive[slot]) return 0u;
    return (uint8_t)(bw_pool_gen[slot] == BW_HANDLE_GEN(h));
}

BWPosition *pos_of(BWHandle h) {
    if (!bw_handle_live(h)) return 0;
    return &bw_pool[BW_HANDLE_SLOT(h)].pos;
}

static BWVelocity *vel_of(BWHandle h) {
    if (!bw_handle_live(h)) return 0;
    return &bw_pool[BW_HANDLE_SLOT(h)].vel;
}

static BWObject *obj_of(BWHandle h) {
    if (!bw_handle_live(h)) return 0;
    return &bw_pool[BW_HANDLE_SLOT(h)].obj;
}

void mark_boss_guard(BWHandle h) {
    BWObject *o = obj_of(h);
    if (o != 0) o->flags |= BW_FLAG_BOSS_GUARD;
}

static BWCollider *col_of(BWHandle h) {
    if (!bw_handle_live(h)) return 0;
    return &bw_pool[BW_HANDLE_SLOT(h)].col;
}

static BWHandle spawn_object(
    uint8_t type,
    uint8_t subtype,
    int16_t x,
    int16_t y,
    int16_t vx,
    int16_t vy,
    int16_t hp,
    uint8_t tile,
    uint8_t w,
    uint8_t h) {
    BWHandle entity;
    uint8_t slot;
    BWPoolRow *row;

    entity = bw_pool_spawn();
    if (BW_HANDLE_IS_NULL(entity)) return entity;
    slot = BW_HANDLE_SLOT(entity);
    row = &bw_pool[slot];

    row->pos.x = BW_FIX(x);
    row->pos.y = BW_FIX(y);
    row->vel.x = vx;
    row->vel.y = vy;
    row->col.ox = (int8_t)(-((int8_t)w / 2));
    row->col.oy = (int8_t)(-((int8_t)h / 2));
    row->col.w = w;
    row->col.h = h;
    row->obj.type = type;
    row->obj.subtype = subtype;
    row->obj.state = 0u;
    row->obj.flags = 0u;
    row->obj.hp = hp;
    row->obj.timer = 0u;
    row->obj.cooldown = 0u;
    row->ren.tile = tile;
    row->ren.flags = 0u;

    return entity;
}

static uint8_t rect_hit(
    int16_t ax,
    int16_t ay,
    uint8_t aw,
    uint8_t ah,
    int16_t bx,
    int16_t by,
    uint8_t bw,
    uint8_t bh) {
    return (uint8_t)(
        ax < (int16_t)(bx + (int16_t)bw) &&
        (int16_t)(ax + (int16_t)aw) > bx &&
        ay < (int16_t)(by + (int16_t)bh) &&
        (int16_t)(ay + (int16_t)ah) > by);
}

static uint8_t entity_rect(BWHandle entity, int16_t *x, int16_t *y, uint8_t *w, uint8_t *h) {
    BWPosition *p;
    BWCollider *c;
    p = pos_of(entity);
    c = col_of(entity);
    if (p == 0 || c == 0) return 0u;
    *x = (int16_t)(p->x >> BW_FP_SHIFT) + c->ox;
    *y = (int16_t)(p->y >> BW_FP_SHIFT) + c->oy;
    *w = c->w;
    *h = c->h;
    return 1u;
}

static void set_sfx(uint8_t sfx) {
    if (sfx > bw_game.last_sfx) bw_game.last_sfx = sfx;
}

void spawn_explosion(int16_t x, int16_t y) {
    BWHandle e;
    e = spawn_object(BW_OBJ_EXPLOSION, 0u, x, y, 0, 0, 1, 22u, 8u, 8u);
    if (!BW_HANDLE_IS_NULL(e)) {
        BWObject *o = obj_of(e);
        o->timer = 18u;
    }
}

static void award_score(uint16_t points) {
    uint8_t chain;
    uint8_t mult;
    chain = bw_game.chain_count < 99u ? (uint8_t)(bw_game.chain_count + 1u) : bw_game.chain_count;
    mult = 1u;
    if (chain >= 10u) mult = 4u;
    else if (chain >= 6u) mult = 3u;
    else if (chain >= 3u) mult = 2u;
    bw_game.score += (uint32_t)points * (uint32_t)mult;
    bw_game.chain_count = chain;
    bw_game.chain_timer = BW_CHAIN_TIME;
}

uint16_t boss_time_bonus(void) {
    if (bw_game.boss_timer >= 600u) return 0u;
    return (uint16_t)(10000u - (uint16_t)(bw_game.boss_timer / 6u) * 100u);
}

static void clear_enemy_bullets(void) {
    uint8_t i;
    for (i = 0u; i < bw_pool_end; i++) {
        if (!bw_pool_alive[i]) continue;
        if (bw_pool[i].obj.type == BW_OBJ_ENEMY_SHOT) {
            bw_pool_despawn(BW_MAKE_HANDLE(i, bw_pool_gen[i]));
        }
    }

}

void bw_clear_enemy_bullets(void) {
    clear_enemy_bullets();
}

void bw_push_player(int16_t dx, int16_t dy) {
    BWPosition *p = pos_of(bw_game.player);
    int32_t saved_x;
    int32_t saved_y;
    if (p == 0 || bw_game.player_dead) return;
    saved_x = p->x;
    saved_y = p->y;
    p->x += dx;
    p->y += dy;
    /* A boss shove that plants the Wisp in a wall or a spike is a soft-lock
     * wearing a death animation. Refuse the step instead. */
    if (player_overlaps_tile_kind(p, 0u) || player_overlaps_tile_kind(p, 1u)) {
        p->x = saved_x;
        p->y = saved_y;
    }
}

void bw_rescue_player(void) {
    BWPosition *p = pos_of(bw_game.player);
    BWVelocity *v;
    uint8_t tries;
    if (p == 0) return;
    if (!player_overlaps_tile_kind(p, 0u) && !player_overlaps_tile_kind(p, 1u)) return;
    v = vel_of(bw_game.player);
    if (v != 0) {
        v->x = 0;
        v->y = 0;
    }
    for (tries = 0u; tries < 8u; tries++) {
        int16_t x = (int16_t)(48 + (tries & 3u) * 24);
        int16_t y = (int16_t)(72 + (tries >> 2) * 40);
        p->x = BW_FIX(x);
        p->y = BW_FIX(y);
        if (!player_overlaps_tile_kind(p, 0u) && !player_overlaps_tile_kind(p, 1u)) return;
    }
    p->x = BW_FIX(80);
    p->y = BW_FIX(100);
}

static void respawn_player(void) {
    BWPosition *p;
    BWVelocity *v;
    p = pos_of(bw_game.player);
    v = vel_of(bw_game.player);
    if (p != 0) {
        p->x = BW_FIX(80);
        p->y = BW_FIX(122);
    }
    if (v != 0) {
        v->x = 0;
        v->y = 0;
    }
    bw_game.invuln_timer = 120u;
    bw_game.player_dead = 0u;
    bw_game.respawn_timer = 0u;
    clear_enemy_bullets();
    bw_rescue_player();
}

static void note_hit(uint8_t cause) {
    bw_game.hit_cause = cause;
    bw_game.hit_timer = 36u;
    bw_game.palette_flash = 8u;
}

static void player_hit(uint8_t cause) {
    BWPosition *p;
    if (bw_game.invuln_timer || bw_game.player_dead) return;
    /* The stage is won once the boss falls; leftover fire must not turn the
     * victory window into a game over. */
    if (bw_game.boss_defeated) return;
    if (bw_game.shield) {
        bw_game.shield = 0u;
        bw_game.invuln_timer = 90u;
        note_hit(BW_HIT_BLOCKED);
        set_sfx(BW_SFX_PLAYER_DEATH);
        clear_enemy_bullets();
        return;
    }
    if (bw_game.lives) bw_game.lives--;
    if (bw_game.weapon_power > 1u) bw_game.weapon_power--;
    if (bw_game.speed_level) bw_game.speed_level--;
    p = pos_of(bw_game.player);
    if (p != 0) spawn_explosion((int16_t)(p->x >> BW_FP_SHIFT), (int16_t)(p->y >> BW_FP_SHIFT));
    bw_game.player_dead = 1u;
    bw_game.charge_frames = 0u;
    bw_game.charge_pinged = 0u;
    bw_game.respawn_timer = 72u;
    note_hit(cause);
    set_sfx(BW_SFX_PLAYER_DEATH);
    clear_enemy_bullets();
    if (bw_game.lives == 0u) {
        bw_game.pending_scene = BW_SCENE_GAME_OVER;
        bw_game.title_choice = 0u;
    }
}

static void spawn_pickup(uint8_t pickup, int16_t x, int16_t y) {
    spawn_object(BW_OBJ_PICKUP, pickup, x, y, BW_FIX(1) / 2, BW_FIX(1) / 2, 1, (uint8_t)(24u + pickup), 8u, 8u);
}

void cinder_tread_removed(BWObject *enemy) {
    if (bw_game.stage != BW_BOSS_CINDER_TREAD || enemy->subtype != BW_ENEMY_GATE_WALKER || !(enemy->flags & BW_FLAG_BOSS_GUARD)) return;
    if (bw_game.boss_guard) bw_game.boss_guard--;
}

static void enemy_destroyed(BWObject *enemy, int16_t x, int16_t y) {
    uint16_t score;
    cinder_tread_removed(enemy);
    score = (enemy->flags & BW_FLAG_MINIBOSS) ? 2000u : enemy_score[enemy->subtype % BW_ENEMY_TYPE_COUNT];
    award_score(score);
    spawn_explosion(x, y);
    set_sfx(BW_SFX_ENEMY_DESTROYED);
    if (enemy->subtype == BW_ENEMY_SPORE_POD) {
        int16_t speed = difficulty_bullet_speed();
        spawn_object(BW_OBJ_ENEMY_SHOT, 0u, x, y, speed, speed, 1, 18u, 4u, 4u);
        spawn_object(BW_OBJ_ENEMY_SHOT, 0u, x, y, (int16_t)-speed, speed, 1, 18u, 4u, 4u);
        spawn_object(BW_OBJ_ENEMY_SHOT, 0u, x, y, 0, speed, 1, 18u, 4u, 4u);
    } else if (enemy->subtype == BW_ENEMY_CHAIN_MINE) {
        fire_enemy_shot(x, y, BW_FIX(1), BW_FIX(1), 1u);
        fire_enemy_shot(x, y, (int16_t)-BW_FIX(1), BW_FIX(1), 1u);
    } else if (enemy->subtype == BW_ENEMY_SKIM_DART && bw_game.stage == 5u) {
        fire_enemy_shot(x, y, 0, difficulty_bullet_speed(), 0u);
    } else if (enemy->subtype == BW_ENEMY_SHELLBACK && bw_game.stage == 5u) {
        spawn_enemy(BW_ENEMY_RIFT_LARVA, x, y, 0);
    }
    if (((bw_game.stage_timer + (uint16_t)x + (uint16_t)y) & 31u) == 0u) {
        spawn_pickup(BW_PICKUP_SCORE, x, y);
    }
}

static void damage_entity(BWHandle entity, int16_t damage) {
    BWObject *o;
    BWPosition *p;
    o = obj_of(entity);
    p = pos_of(entity);
    if (o == 0) return;
    if (o->type == BW_OBJ_BOSS_PART && bw_game.stage == BW_BOSS_BLACKWATER_CORE) {
        if (bw_game.boss_phase == 1u && (bw_game.frame & 32u)) return;
        if (bw_game.boss_phase == 0u) damage = 12;
    }
    if (o->type == BW_OBJ_BOSS_PART &&
        bw_game.stage == BW_BOSS_CINDER_TREAD &&
        bw_game.boss_phase == 1u &&
        bw_game.boss_guard) return;
    o->hp = (int16_t)(o->hp - damage);
    if (o->type == BW_OBJ_BOSS_PART) {
        if (bw_game.boss_hp > (uint16_t)damage) bw_game.boss_hp = (uint16_t)(bw_game.boss_hp - (uint16_t)damage);
        else bw_game.boss_hp = 0u;
        if (p != 0) spawn_explosion((int16_t)(p->x >> BW_FP_SHIFT), (int16_t)(p->y >> BW_FP_SHIFT));
        set_sfx(BW_SFX_BOSS_DAMAGE);
        return;
    }
    set_sfx(BW_SFX_ENEMY_HIT);
    if (o->hp <= 0) {
        int16_t x = p ? (int16_t)(p->x >> BW_FP_SHIFT) : 80;
        int16_t y = p ? (int16_t)(p->y >> BW_FP_SHIFT) : 72;
        if (o->type == BW_OBJ_ENEMY) enemy_destroyed(o, x, y);
        bw_pool_despawn(entity);
    }
}

static void detonate_bomb(void) {
    uint8_t i;
    if (bw_game.bombs == 0u) return;
    bw_game.bombs--;
    for (i = 0u; i < bw_pool_end; i++) {
        if (!bw_pool_alive[i]) continue;
        {
            BWObject *o = &bw_pool[i].obj;
            BWHandle h = BW_MAKE_HANDLE(i, bw_pool_gen[i]);
            if (o->type == BW_OBJ_ENEMY_SHOT) {
                bw_pool_despawn(h);
            } else if (o->type == BW_OBJ_ENEMY || o->type == BW_OBJ_BOSS_PART) {
                damage_entity(h, 4);
            }
        }
    }
    {
        BWPosition *pp = pos_of(bw_game.player);
        if (pp != 0) {
            int16_t cx = (int16_t)(pp->x >> BW_FP_SHIFT);
            int16_t cy = (int16_t)(pp->y >> BW_FP_SHIFT);
            spawn_explosion(cx, cy);
            spawn_explosion((int16_t)(cx - 16), cy);
            spawn_explosion((int16_t)(cx + 16), cy);
            spawn_explosion(cx, (int16_t)(cy - 16));
            spawn_explosion(cx, (int16_t)(cy + 16));
        }
    }
    if (bw_game.invuln_timer < 60u) bw_game.invuln_timer = 60u;
    bw_game.palette_flash = 6u;
    set_sfx(BW_SFX_BOSS_DAMAGE);
}

static void spawn_player_shot(int16_t x, int16_t y, int16_t vx, int16_t vy, uint8_t power, uint8_t flags, uint8_t tile) {
    BWHandle e;
    e = spawn_object(BW_OBJ_PLAYER_SHOT, bw_game.weapon, x, y, vx, vy, power, tile, 5u, 5u);
    if (!BW_HANDLE_IS_NULL(e)) {
        BWObject *o = obj_of(e);
        o->flags = flags;
        o->timer = (flags & BW_FLAG_MINE) ? 61u : 90u;
    }
}

static void fire_weapon(uint8_t charged) {
    BWPosition *p;
    int16_t x;
    int16_t y;
    uint8_t pow;
    p = pos_of(bw_game.player);
    if (p == 0) return;
    x = (int16_t)(p->x >> BW_FP_SHIFT);
    y = (int16_t)(p->y >> BW_FP_SHIFT);
    pow = bw_game.weapon_power;
    if (charged) {
        if (bw_game.charge_frames >= BW_CHARGE_FULL) pow += 2u;
        if (bw_game.weapon == BW_WEAPON_FAN) {
            spawn_player_shot(x, (int16_t)(y - 9), (int16_t)-BW_FIX(1), (int16_t)-BW_FIX(5), (uint8_t)(3u + pow), 0u, 13u);
            spawn_player_shot(x, (int16_t)(y - 9), 0, (int16_t)-BW_FIX(6), (uint8_t)(3u + pow), 0u, 13u);
            spawn_player_shot(x, (int16_t)(y - 9), BW_FIX(1), (int16_t)-BW_FIX(5), (uint8_t)(3u + pow), 0u, 13u);
        } else if (bw_game.weapon == BW_WEAPON_MINE) {
            spawn_player_shot(x, (int16_t)(y + 8), 0, 0, (uint8_t)(5u + pow), (uint8_t)(BW_FLAG_MINE | BW_FLAG_PIERCING), 14u);
        } else if (bw_game.weapon == BW_WEAPON_SPARK) {
            spawn_player_shot(x, (int16_t)(y - 10), 0, 0, (uint8_t)(4u + pow), BW_FLAG_PIERCING, 15u);
            spawn_player_shot((int16_t)(x - 10), y, 0, 0, (uint8_t)(3u + pow), BW_FLAG_PIERCING, 15u);
            spawn_player_shot((int16_t)(x + 10), y, 0, 0, (uint8_t)(3u + pow), BW_FLAG_PIERCING, 15u);
        } else {
            spawn_player_shot(x, (int16_t)(y - 10), 0, (int16_t)-BW_FIX(7), (uint8_t)(5u + pow), BW_FLAG_PIERCING, 12u);
        }
        set_sfx(BW_SFX_PLAYER_SHOT);
        return;
    }

    if (bw_game.weapon == BW_WEAPON_NEEDLE) {
        if (pow == 1u) {
            spawn_player_shot(x, (int16_t)(y - 9), 0, (int16_t)-BW_FIX(6), 1u, 0u, 10u);
        } else {
            spawn_player_shot((int16_t)(x - 4), (int16_t)(y - 9), 0, (int16_t)-BW_FIX(6), 1u, 0u, 10u);
            spawn_player_shot((int16_t)(x + 4), (int16_t)(y - 9), 0, (int16_t)-BW_FIX(6), 1u, 0u, 10u);
            if (pow >= 3u) spawn_player_shot(x, (int16_t)(y - 13), 0, (int16_t)-BW_FIX(7), 1u, 0u, 10u);
        }
    } else if (bw_game.weapon == BW_WEAPON_FAN) {
        spawn_player_shot((int16_t)(x - 3), (int16_t)(y - 8), (int16_t)-BW_FIX(1), (int16_t)-BW_FIX(4), 1u, 0u, 10u);
        spawn_player_shot((int16_t)(x + 3), (int16_t)(y - 8), BW_FIX(1), (int16_t)-BW_FIX(4), 1u, 0u, 10u);
        if (pow >= 2u) spawn_player_shot(x, (int16_t)(y - 9), 0, (int16_t)-BW_FIX(6), 1u, 0u, 10u);
        if (pow >= 3u) {
            spawn_player_shot((int16_t)(x - 7), (int16_t)(y - 6), (int16_t)-BW_FIX(2), (int16_t)-BW_FIX(4), 1u, 0u, 10u);
            spawn_player_shot((int16_t)(x + 7), (int16_t)(y - 6), BW_FIX(2), (int16_t)-BW_FIX(4), 1u, 0u, 10u);
        }
    } else if (bw_game.weapon == BW_WEAPON_DRILL) {
        spawn_player_shot(x, (int16_t)(y - 9), 0, (int16_t)-BW_FIX(7), (uint8_t)(2u + pow), BW_FLAG_PIERCING, 12u);
    } else if (bw_game.weapon == BW_WEAPON_MINE) {
        spawn_player_shot(x, (int16_t)(y + 8), 0, (pow >= 2u) ? (int16_t)-BW_FIX(1) : BW_FIX(1) / 2, (uint8_t)(2u + pow), BW_FLAG_MINE, 14u);
    } else {
        spawn_player_shot(x, (int16_t)(y - 4), 0, (int16_t)-BW_FIX(3), (uint8_t)(1u + pow), (uint8_t)(BW_FLAG_PIERCING | (pow >= 3u ? BW_FLAG_LASER : 0u)), 15u);
    }
    set_sfx(BW_SFX_PLAYER_SHOT);
}

void fire_enemy_shot(int16_t x, int16_t y, int16_t vx, int16_t vy, uint8_t heavy) {
    BWHandle e;
    uint8_t telegraph;
    e = spawn_object(BW_OBJ_ENEMY_SHOT, heavy ? 1u : 0u, x, y, vx, vy, 1, heavy ? 19u : 18u, heavy ? 6u : 4u, heavy ? 6u : 4u);
    if (!BW_HANDLE_IS_NULL(e)) {
        BWObject *o = obj_of(e);
        o->flags = heavy ? BW_FLAG_HEAVY : BW_FLAG_BLOCKABLE;
        /* A hollow ring rides the shot until this expires. Touching it early
         * is safe; the solid diamond is what kills. Ace warns briefly. */
        telegraph = 6u;
        if (bw_game.difficulty == BW_DIFFICULTY_CADET) telegraph = 10u;
        else if (bw_game.difficulty == BW_DIFFICULTY_ACE) telegraph = 3u;
        o->timer = telegraph;
    }
}

void spawn_laser_column(int16_t x, int16_t y_top, uint8_t active) {
    uint8_t i;
    uint8_t limit;
    limit = active == 2u ? 3u : 7u;
    for (i = 0u; i < limit; i++) {
        int16_t y = (int16_t)(y_top + (int16_t)(i * 16u));
        BWHandle e;
        if (y > 148) break;
        e = spawn_object(BW_OBJ_HAZARD, active ? BW_HAZARD_ACTIVE : BW_HAZARD_WARNING, x, y, 0, 0, 1, active ? 20u : 16u, 5u, 16u);
        if (!BW_HANDLE_IS_NULL(e)) {
            BWObject *o = obj_of(e);
            o->timer = 14u;
        }
    }
}

BWHandle spawn_enemy(uint8_t type, int16_t x, int16_t y, int8_t pattern) {
    BWHandle e;
    uint8_t hp;
    hp = enemy_hp[type % BW_ENEMY_TYPE_COUNT];
    if (bw_game.difficulty == BW_DIFFICULTY_ACE && hp < 9u) hp++;
    e = spawn_object(BW_OBJ_ENEMY, type, x, y, 0, BW_FIX(1), hp, (uint8_t)(40u + type), (type == BW_ENEMY_GATE_WALKER) ? 14u : 8u, (type == BW_ENEMY_GATE_WALKER) ? 14u : 8u);
    if (!BW_HANDLE_IS_NULL(e)) {
        BWObject *o = obj_of(e);
        BWVelocity *v = vel_of(e);
        o->state = (uint8_t)pattern;
        /* One pixel per logical tick is the forced-scroll baseline. Enemies
         * below it appear to decelerate as later, denser waves arrive. */
        if (type == BW_ENEMY_SKIM_DART) v->y = (int16_t)(BW_FIX(2) + (bw_game.stage > 2u ? BW_FIX(1) / 2 : 0));
        else if (type == BW_ENEMY_SPLIT_GULL) { v->x = (pattern < 0) ? (int16_t)-BW_FIX(1) : BW_FIX(1); v->y = BW_FIX(1); }
        else if (type == BW_ENEMY_MUD_CRAWLER) { v->x = (pattern < 0) ? (int16_t)-BW_FIX(1) : BW_FIX(1); v->y = BW_FIX(1); }
        else if (type == BW_ENEMY_REEF_TURRET || type == BW_ENEMY_CORE_EYE) { v->y = BW_FIX(1); o->cooldown = 50u; }
        else if (type == BW_ENEMY_IRON_LEECH) { v->y = BW_FIX(1); }
        else if (type == BW_ENEMY_SIGNAL_WASP) { v->x = (pattern < 0) ? BW_FIX(2) : (int16_t)-BW_FIX(2); v->y = BW_FIX(1); }
        else if (type == BW_ENEMY_GATE_WALKER) { v->y = BW_FIX(1); o->cooldown = 40u; }
        else if (type == BW_ENEMY_CHAIN_MINE) { v->y = BW_FIX(1); o->flags = BW_FLAG_MINE; }
    }
    return e;
}

static uint8_t spawn_midboss(void) {
    static const uint8_t midboss_types[BW_STAGE_COUNT] = {
        BW_ENEMY_REEF_TURRET,
        BW_ENEMY_CHAIN_MINE,
        BW_ENEMY_GATE_WALKER,
        BW_ENEMY_GATE_WALKER,
        BW_ENEMY_CORE_EYE,
        BW_ENEMY_CORE_EYE
    };
    BWHandle e;
    e = spawn_enemy(midboss_types[bw_game.stage], 80, 8, 0);
    if (!BW_HANDLE_IS_NULL(e)) {
        BWObject *o = obj_of(e);
        BWVelocity *v = vel_of(e);
        o->flags |= BW_FLAG_MINIBOSS;
        o->hp = (int16_t)(10u + bw_game.stage * 2u);
        o->cooldown = 24u;
        if (v != 0) {
            v->y = BW_FIX(1);
            if (bw_game.stage == 0u) v->x = BW_FIX(1);
        }
    }
    set_sfx(BW_SFX_WARNING);
    return (uint8_t)!BW_HANDLE_IS_NULL(e);
}

static uint8_t boss_sprite_base(uint8_t boss) {
    return (uint8_t)(60u + (uint8_t)(boss * 4u));
}

static uint8_t spawn_boss(void) {
    BWHandle e;
    uint8_t boss;
    uint16_t max_hp;
    boss = bw_game.stage;
    max_hp = (uint16_t)(46u + (uint16_t)boss * 20u);
    if (boss == BW_BOSS_BLACKWATER_CORE) max_hp = 132u;
    e = spawn_object(BW_OBJ_BOSS_PART, boss, 80, 35, BW_FIX(1), 0, (int16_t)max_hp, boss_sprite_base(boss), 28u, 18u);
    if (BW_HANDLE_IS_NULL(e)) return 0u;
    bw_game.checkpoint = 2u;
    bw_game.boss_spawned = 1u;
    bw_game.boss_phase = 0u;
    bw_game.boss_timer = 0u;
    bw_game.boss_max_hp = max_hp;
    bw_game.boss_hp = max_hp;
    bw_game.boss = e;
    set_sfx(BW_SFX_WARNING);
    return 1u;
}

/* Each opening is a sequence of enemy and pickup placements in wave order. */
typedef struct WaveSpawn {
    uint8_t wave, kind, x, y;
    int8_t pattern;
} WaveSpawn;

#define ENEMY(wave, name, x, y, dir) { wave, BW_ENEMY_##name, x, y, dir }
#define PICKUP(wave, name, x, y) { wave, BW_ENEMY_TYPE_COUNT + BW_PICKUP_##name, x, y, 0 }
#define END_OPENING { 0xffu, 0, 0, 0, 0 }
static const WaveSpawn docks_opening[] = {
    ENEMY(0, SKIM_DART, 60, 12, 0),
    ENEMY(0, SKIM_DART, 100, 8, 0),
    ENEMY(1, SKIM_DART, 40, 8, 0),
    ENEMY(1, SKIM_DART, 72, 0, 0),
    ENEMY(1, SKIM_DART, 104, 8, 0),
    ENEMY(1, SKIM_DART, 136, 0, 0),
    PICKUP(1, POWER, 80, 24),
    ENEMY(2, REEF_TURRET, 32, 24, 0),
    ENEMY(2, SPLIT_GULL, 44, 0, -1),
    ENEMY(2, SPLIT_GULL, 116, 0, 1),
    PICKUP(3, WEAPON_F, 80, 20),
    ENEMY(3, MUD_CRAWLER, 24, 20, 1),
    ENEMY(3, MUD_CRAWLER, 136, 16, -1),
    END_OPENING
};
static const WaveSpawn reef_opening[] = {
    ENEMY(0, IRON_LEECH, 40, 8, 0),
    ENEMY(0, IRON_LEECH, 120, 8, 0),
    ENEMY(1, SHELLBACK, 80, 8, 0),
    PICKUP(1, WEAPON_D, 70, 24),
    ENEMY(2, CHAIN_MINE, 64, 28, 0),
    ENEMY(2, CHAIN_MINE, 96, 28, 0),
    ENEMY(2, SIGNAL_WASP, 150, 40, 1),
    END_OPENING
};
static const WaveSpawn canal_opening[] = {
    ENEMY(0, MUD_CRAWLER, 40, 8, 1),
    ENEMY(0, SPORE_POD, 110, 12, 0),
    ENEMY(1, GATE_WALKER, 80, 8, 0),
    PICKUP(1, SPEED, 60, 24),
    ENEMY(2, CORE_EYE, 40, 18, 0),
    ENEMY(2, CORE_EYE, 120, 18, 0),
    END_OPENING
};
static const WaveSpawn flats_opening[] = {
    ENEMY(0, GATE_WALKER, 68, 8, 0),
    ENEMY(0, SHELLBACK, 112, 8, 0),
    ENEMY(0, SKIM_DART, 84, 4, 0),
    ENEMY(1, REEF_TURRET, 40, 18, 0),
    ENEMY(1, REEF_TURRET, 120, 18, 0),
    PICKUP(1, WEAPON_M, 80, 24),
    ENEMY(2, SIGNAL_WASP, 150, 36, 1),
    ENEMY(2, SIGNAL_WASP, 10, 54, -1),
    END_OPENING
};
static const WaveSpawn relay_opening[] = {
    ENEMY(0, SIGNAL_WASP, 150, 40, 1),
    ENEMY(0, SIGNAL_WASP, 10, 24, -1),
    ENEMY(1, CORE_EYE, 80, 18, 0),
    PICKUP(1, WEAPON_S, 80, 30),
    ENEMY(2, RIFT_LARVA, 48, 8, 0),
    ENEMY(2, RIFT_LARVA, 112, 8, 0),
    ENEMY(2, SPORE_POD, 80, 12, 0),
    END_OPENING
};
static const WaveSpawn rift_opening[] = {
    ENEMY(0, RIFT_LARVA, 44, 8, 0),
    ENEMY(0, RIFT_LARVA, 116, 8, 0),
    ENEMY(0, SKIM_DART, 80, 4, 0),
    ENEMY(1, CORE_EYE, 44, 18, 0),
    ENEMY(1, SHELLBACK, 96, 8, 0),
    ENEMY(2, GATE_WALKER, 80, 8, 0),
    ENEMY(2, SPORE_POD, 120, 16, 0),
    END_OPENING
};
#undef ENEMY
#undef PICKUP
#undef END_OPENING

static void stage_wave(uint8_t stage, uint8_t wave) {
    static const WaveSpawn *const openings[BW_STAGE_COUNT] = {
        docks_opening, reef_opening, canal_opening, flats_opening, relay_opening, rift_opening
    };
    if (wave < (stage == 0u ? 4u : 3u)) {
        const WaveSpawn *spawn = openings[stage];
        while (spawn->wave < wave) spawn++;
        while (spawn->wave == wave) {
            if (spawn->kind < BW_ENEMY_TYPE_COUNT) spawn_enemy(spawn->kind, spawn->x, spawn->y, spawn->pattern);
            else spawn_pickup((uint8_t)(spawn->kind - BW_ENEMY_TYPE_COUNT), spawn->x, spawn->y);
            spawn++;
        }
        if (stage == 4u && wave == 0u) set_sfx(BW_SFX_WARNING);
    } else if (wave == 4u || wave == 8u) {
        /* A staggered pair leaves a center lane. The return pass swaps
         * which flank arrives first after the mid-stage checkpoint. */
        static const uint8_t escorts[BW_STAGE_COUNT] = {
            BW_ENEMY_SPLIT_GULL, BW_ENEMY_IRON_LEECH, BW_ENEMY_MUD_CRAWLER,
            BW_ENEMY_SKIM_DART, BW_ENEMY_SIGNAL_WASP, BW_ENEMY_RIFT_LARVA
        };
        spawn_enemy(escorts[stage], 44, wave == 4u ? 22 : 8, 1);
        spawn_enemy(escorts[stage], 116, wave == 4u ? 8 : 22, -1);
    } else {
        switch (stage) {
            case 0u:
                spawn_enemy((wave & 1u) ? BW_ENEMY_SPLIT_GULL : BW_ENEMY_REEF_TURRET, (int16_t)(32u + (wave * 17u) % 96u), 8, (wave & 1u) ? -1 : 1);
                break;
            case 1u:
                spawn_enemy((wave & 1u) ? BW_ENEMY_SHELLBACK : BW_ENEMY_SIGNAL_WASP, (wave & 1u) ? 80 : 10, 12, (wave & 1u) ? 0 : -1);
                break;
            case 2u:
                spawn_enemy((wave & 1u) ? BW_ENEMY_GATE_WALKER : BW_ENEMY_SPORE_POD, (int16_t)(48u + (wave * 13u) % 64u), 8, 0);
                break;
            case 3u:
                spawn_enemy((wave & 1u) ? BW_ENEMY_GATE_WALKER : BW_ENEMY_SHELLBACK, (int16_t)(44u + (wave * 19u) % 72u), 8, 0);
                break;
            case 4u:
                spawn_enemy((wave & 1u) ? BW_ENEMY_CORE_EYE : BW_ENEMY_RIFT_LARVA, (int16_t)(30u + (wave * 23u) % 100u), 8, 0);
                break;
            default:
                spawn_enemy((wave & 1u) ? BW_ENEMY_GATE_WALKER : BW_ENEMY_RIFT_LARVA, (int16_t)(42u + (wave * 11u) % 76u), 8, 0);
                break;
        }
    }
    if (wave == 5u && !bw_game.medal_spawned) {
        spawn_pickup(BW_PICKUP_RIFT_MEDAL, 80, 20);
        bw_game.medal_spawned = 1u;
    } else if ((wave & 3u) == 3u) {
        spawn_pickup((uint8_t)(BW_PICKUP_SHIELD + ((wave >> 2u) & 3u)), (int16_t)(32u + (wave * 9u) % 96u), 16);
    }
}

static void collect_pickup(uint8_t type) {
    if (type <= BW_PICKUP_WEAPON_S) {
        bw_game.weapon = type;
        if (bw_game.weapon_power < 3u) bw_game.score += 100u;
        else bw_game.score += 1000u;
    } else if (type == BW_PICKUP_POWER) {
        if (bw_game.weapon_power < 3u) bw_game.weapon_power++;
        else bw_game.score += 1000u;
    } else if (type == BW_PICKUP_SPEED) {
        if (bw_game.speed_level < 3u) bw_game.speed_level++;
    } else if (type == BW_PICKUP_SCORE) {
        bw_game.score += 500u;
    } else if (type == BW_PICKUP_SHIELD) {
        bw_game.shield = 1u;
    } else if (type == BW_PICKUP_BOMB) {
        if (bw_game.bombs < 9u) bw_game.bombs++;
    } else if (type == BW_PICKUP_1UP) {
        if (bw_game.lives < BW_MAX_LIVES) bw_game.lives++;
    } else if (type == BW_PICKUP_RIFT_MEDAL) {
        uint8_t medal_bit = (uint8_t)(1u << bw_game.stage);
        if (!(bw_game.medals & medal_bit)) {
            bw_game.medals |= medal_bit;
            bw_game.score += 5000u;
        }
    }
    set_sfx(BW_SFX_PICKUP);
}

#ifndef __SDCC
void bw_test_collect_pickup(uint8_t pickup) {
    collect_pickup(pickup);
}

void bw_test_award_score(uint16_t points) {
    award_score(points);
}

void bw_test_spawn_enemy_shot(int16_t x, int16_t y, uint8_t heavy) {
    fire_enemy_shot(x, y, 0, BW_FIX(1), heavy);
}

void bw_test_spawn_enemy(uint8_t type, int16_t x, int16_t y) {
    spawn_enemy(type, x, y, 0);
}

void bw_test_spawn_player_shot(int16_t x, int16_t y, uint8_t power) {
    spawn_player_shot(x, y, 0, 0, power, 0u, 10u);
}

int16_t bw_test_enemy_hp(uint8_t type) {
    uint8_t i;
    for (i = 0u; i < bw_pool_end; i++) {
        if (!bw_pool_alive[i]) continue;
        {
            BWObject *o = &bw_pool[i].obj;
            if (o->type == BW_OBJ_ENEMY && o->subtype == type) return o->hp;
        }
    }
    return -1;
}

void bw_test_set_object_position(uint8_t type, uint8_t subtype, int16_t x, int16_t y) {
    uint8_t i;
    for (i = 0u; i < bw_pool_end; i++) {
        if (!bw_pool_alive[i]) continue;
        {
            BWObject *o = &bw_pool[i].obj;
            if (o->type == type && o->subtype == subtype) {
                bw_pool[i].pos.x = BW_FIX(x);
                bw_pool[i].pos.y = BW_FIX(y);
                return;
            }
        }
    }
}
#endif

static void update_player(uint8_t mask) {
    BWPosition *p;
    BWVelocity *v;
    int16_t speed;
    int16_t target_x;
    int16_t target_y;
    int32_t old_x;
    int32_t old_y;
    uint8_t was_stuck;
    uint8_t fbit;
    uint8_t bbit;
    uint8_t fire_down;
    uint8_t fire_pressed;
    uint8_t fire_released;

    p = pos_of(bw_game.player);
    v = vel_of(bw_game.player);
    if (p == 0 || v == 0 || bw_game.player_dead) return;

    speed = player_move_speed();
    target_x = 0;
    target_y = 0;
    if ((mask & 0x04u) && !(mask & 0x08u)) target_x = (int16_t)-speed;
    if ((mask & 0x08u) && !(mask & 0x04u)) target_x = speed;
    if ((mask & 0x01u) && !(mask & 0x02u)) target_y = (int16_t)-speed;
    if ((mask & 0x02u) && !(mask & 0x01u)) target_y = speed;

    /* Terrain can close around the Wisp (Rift Heart escape walls, destructible
     * ring eviction). If it is already inside a solid tile, let it move out
     * instead of rejecting every step, which would trap it forever. */
    was_stuck = player_overlaps_tile_kind(p, 0u);

    v->x = approach_i16(v->x, target_x, BW_PLAYER_ACCEL);
    v->y = approach_i16(v->y, target_y, BW_PLAYER_ACCEL);
    old_x = p->x;
    p->x += v->x;
    p->x = clamp_fix_i32(p->x, BW_PLAYER_MIN_X, BW_PLAYER_MAX_X);
    if (v->x && !was_stuck && player_overlaps_tile_kind(p, 0u)) {
        p->x = old_x;
        v->x = 0;
    }

    old_y = p->y;
    p->y += v->y;
    p->y = clamp_fix_i32(p->y, BW_PLAYER_MIN_Y, BW_PLAYER_MAX_Y);
    if (v->y && !was_stuck && player_overlaps_tile_kind(p, 0u)) {
        p->y = old_y;
        v->y = 0;
    }
    if (was_stuck && player_overlaps_tile_kind(p, 0u)) {
        /* Closing terrain (escape walls, a respawn in a brick) must not pin
         * the Wisp. Drift toward the channel, but never into a hazard. */
        int32_t saved_x = p->x;
        int16_t px = (int16_t)(p->x >> BW_FP_SHIFT);
        if (px < 80) p->x += BW_FIX(1);
        else if (px > 80) p->x -= BW_FIX(1);
        if (player_overlaps_tile_kind(p, 1u)) p->x = saved_x;
    }
    if (player_overlaps_tile_kind(p, 1u)) player_hit(BW_HIT_HAZARD);

    fbit = fire_bit();
    bbit = bomb_bit();
    fire_down = (uint8_t)((mask & fbit) != 0u);
    fire_pressed = edge_pressed(mask, fbit);
    fire_released = (uint8_t)(((mask & fbit) == 0u) && ((bw_game.last_input_mask & fbit) != 0u));

    if (bw_game.fire_cooldown) bw_game.fire_cooldown--;
    if (fire_pressed && bw_game.fire_cooldown == 0u) {
        fire_weapon(0u);
        bw_game.fire_cooldown = (bw_game.weapon == BW_WEAPON_DRILL) ? 18u : ((bw_game.weapon == BW_WEAPON_FAN && bw_game.weapon_power >= 3u) ? 16u : 10u);
    }
    if (fire_down) {
        if (bw_game.charge_frames < 120u) bw_game.charge_frames++;
        if (bw_game.charge_frames == 2u) set_sfx(BW_SFX_CHARGE_START);
        if (bw_game.charge_frames >= BW_CHARGE_FULL && !bw_game.charge_pinged) {
            bw_game.charge_pinged = 1u;
            set_sfx(BW_SFX_CHARGE_FULL);
        }
    } else if (fire_released) {
        if (bw_game.charge_frames >= 45u) fire_weapon(1u);
        bw_game.charge_frames = 0u;
        bw_game.charge_pinged = 0u;
    } else {
        bw_game.charge_frames = 0u;
        bw_game.charge_pinged = 0u;
    }

    if (edge_pressed(mask, bbit) && bw_game.bombs > 0u) {
        detonate_bomb();
    }
}

static void update_objects(void) {
    uint8_t i;
    for (i = 0u; i < bw_pool_end; i++) {
        if (!bw_pool_alive[i]) continue;
        {
            BWObject *o = &bw_pool[i].obj;
            BWPosition *p = &bw_pool[i].pos;
            BWVelocity *v = &bw_pool[i].vel;
            BWHandle entity = BW_MAKE_HANDLE(i, bw_pool_gen[i]);
            int16_t x;
            int16_t y;
            if (o->type == BW_OBJ_PLAYER) continue;
            if (o->type == BW_OBJ_ENEMY) {
                update_enemy(entity, o, p, v);
                continue;
            }
            if (o->type == BW_OBJ_BOSS_PART) {
                update_boss(o, p, v);
                continue;
            }
            if (o->type == BW_OBJ_PLAYER_SHOT || o->type == BW_OBJ_ENEMY_SHOT || o->type == BW_OBJ_PICKUP) {
                if (o->type == BW_OBJ_PLAYER_SHOT && (o->flags & BW_FLAG_MINE)) {
                    move_downscreen_object(p, v);
                    if (o->timer) o->timer--;
                    if (o->timer == 0u) {
                        p->x -= BW_FIX(8);
                        spawn_player_shot((int16_t)((p->x >> BW_FP_SHIFT) + 16), (int16_t)(p->y >> BW_FP_SHIFT), BW_FIX(1), 0, (uint8_t)o->hp, BW_FLAG_PIERCING, 14u);
                        spawn_player_shot((int16_t)(p->x >> BW_FP_SHIFT), (int16_t)(p->y >> BW_FP_SHIFT), (int16_t)-BW_FIX(1), 0, (uint8_t)o->hp, BW_FLAG_PIERCING, 14u);
                        if (o->flags & BW_FLAG_PIERCING) {
                            spawn_player_shot((int16_t)((p->x >> BW_FP_SHIFT) + 8), (int16_t)((p->y >> BW_FP_SHIFT) - 8), 0, (int16_t)-BW_FIX(1), (uint8_t)o->hp, BW_FLAG_PIERCING, 14u);
                            spawn_player_shot((int16_t)((p->x >> BW_FP_SHIFT) + 8), (int16_t)((p->y >> BW_FP_SHIFT) + 8), 0, BW_FIX(1), (uint8_t)o->hp, BW_FLAG_PIERCING, 14u);
                        }
                        bw_pool_despawn(entity);
                        continue;
                    }
                } else {
                    if (o->type == BW_OBJ_ENEMY_SHOT || o->type == BW_OBJ_PICKUP) {
                        move_downscreen_object(p, v);
                        if (o->type == BW_OBJ_ENEMY_SHOT && o->timer) o->timer--;
                        if (o->type == BW_OBJ_PICKUP && (p->x < BW_FIX(8) || p->x > BW_FIX(152))) v->x = (int16_t)-v->x;
                    } else {
                        p->x += v->x;
                        p->y += v->y;
                    }
                }
                x = (int16_t)(p->x >> BW_FP_SHIFT);
                y = (int16_t)(p->y >> BW_FP_SHIFT);
                if (o->type == BW_OBJ_PLAYER_SHOT && o->timer) o->timer--;
                if (y < -16 || y > 160 ||
                    (o->type == BW_OBJ_ENEMY_SHOT && (x < -16 || x > 176)) ||
                    (o->type == BW_OBJ_PLAYER_SHOT && o->timer == 0u)) {
                    bw_pool_despawn(entity);
                }
            } else if (o->type == BW_OBJ_EXPLOSION) {
                if (o->timer) o->timer--;
                if (o->timer == 0u) bw_pool_despawn(entity);
            } else if (o->type == BW_OBJ_HAZARD) {
                if (o->timer) o->timer--;
                if (o->timer == 0u) bw_pool_despawn(entity);
            }
        }
    }
}

static uint8_t hostile_idx[BW_POOL_CAP];
static uint8_t shot_idx[BW_POOL_CAP];
static uint8_t target_idx[BW_POOL_CAP];
static uint8_t collision_gen[BW_POOL_CAP];
static int16_t collision_x[BW_POOL_CAP];
static int16_t collision_y[BW_POOL_CAP];
static uint8_t collision_w[BW_POOL_CAP];
static uint8_t collision_h[BW_POOL_CAP];

static void sort_collision_targets(uint8_t count) {
    uint8_t i;
    for (i = 1u; i < count; i++) {
        uint8_t sorted = target_idx[i];
        uint8_t j = i;
        while (j > 0u && collision_x[target_idx[j - 1u]] > collision_x[sorted]) {
            target_idx[j] = target_idx[j - 1u];
            j--;
        }
        target_idx[j] = sorted;
    }
}

static void resolve_collisions(void) {
    int16_t px;
    int16_t py;
    uint8_t pw;
    uint8_t ph;
    uint8_t i;
    uint8_t j;
    uint8_t k;
    uint8_t hostile_count = 0u;
    uint8_t shot_count = 0u;
    uint8_t target_count = 0u;

    for (i = 0u; i < bw_pool_end; i++) {
        BWObject *o;
        BWPosition *p;
        BWCollider *c;
        if (!bw_pool_alive[i]) continue;
        o = &bw_pool[i].obj;
        p = &bw_pool[i].pos;
        c = &bw_pool[i].col;
        collision_gen[i] = bw_pool_gen[i];
        collision_x[i] = (int16_t)(p->x >> BW_FP_SHIFT) + c->ox;
        collision_y[i] = (int16_t)(p->y >> BW_FP_SHIFT) + c->oy;
        collision_w[i] = c->w;
        collision_h[i] = c->h;
        switch (o->type) {
            case BW_OBJ_PLAYER_SHOT:
                shot_idx[shot_count++] = i;
                break;
            case BW_OBJ_ENEMY:
            case BW_OBJ_BOSS_PART:
                target_idx[target_count++] = i;
                hostile_idx[hostile_count++] = i;
                break;
            case BW_OBJ_ENEMY_SHOT:
            case BW_OBJ_PICKUP:
                hostile_idx[hostile_count++] = i;
                break;
            case BW_OBJ_HAZARD:
                if (o->subtype == BW_HAZARD_ACTIVE) hostile_idx[hostile_count++] = i;
                break;
            default:
                break;
        }
    }

    /* Player shots are narrow, so ordering targets from left to right lets the
     * collision loop skip nearly every impossible pair in crowded scenes. */
    sort_collision_targets(target_count);

    if (entity_rect(bw_game.player, &px, &py, &pw, &ph) && !bw_game.player_dead) {
        for (k = 0u; k < hostile_count; k++) {
            i = hostile_idx[k];
            /* Slots can be recycled mid-pass; a generation mismatch means the
             * cached rect belongs to a dead object. */
            if (!bw_pool_alive[i] || bw_pool_gen[i] != collision_gen[i]) continue;
            {
                BWObject *o = &bw_pool[i].obj;
                BWHandle eh = BW_MAKE_HANDLE(i, bw_pool_gen[i]);
                if (!rect_hit(px, py, pw, ph,
                              collision_x[i], collision_y[i],
                              collision_w[i], collision_h[i])) {
                    /* Enemy shots use state as a one-shot graze latch. */
                    if (o->type == BW_OBJ_ENEMY_SHOT && !o->timer && !o->state &&
                        !bw_game.invuln_timer && !bw_game.boss_defeated &&
                        rect_hit(px - 4, py - 4, pw + 8u, ph + 8u,
                                 collision_x[i], collision_y[i], collision_w[i], collision_h[i])) {
                        o->state = 1u;
                        bw_game.score += 50u;
                        if (bw_game.chain_count) bw_game.chain_timer = BW_CHAIN_TIME;
                        bw_game.graze_timer = 30u;
                    }
                    continue;
                }
                if (o->type == BW_OBJ_PICKUP) {
                    collect_pickup(o->subtype);
                    bw_pool_despawn(eh);
                } else if (o->type == BW_OBJ_ENEMY_SHOT && o->timer) {
                    /* Hollow ring: the shot is announcing itself, not armed. */
                } else {
                    uint8_t cause = BW_HIT_RAM;
                    if (o->type == BW_OBJ_ENEMY_SHOT) {
                        cause = BW_HIT_BULLET;
                        bw_pool_despawn(eh);
                    } else if (o->type == BW_OBJ_BOSS_PART) {
                        cause = BW_HIT_BOSS;
                    } else if (o->type == BW_OBJ_HAZARD) {
                        cause = BW_HIT_HAZARD;
                    }
                    player_hit(cause);
                }
            }
        }
    }

    for (k = 0u; k < shot_count; k++) {
        i = shot_idx[k];
        if (!bw_pool_alive[i] || bw_pool_gen[i] != collision_gen[i]) continue;
        {
            BWObject *shot = &bw_pool[i].obj;
            BWHandle sh_h = BW_MAKE_HANDLE(i, bw_pool_gen[i]);
            int16_t sx = collision_x[i];
            int16_t sy = collision_y[i];
            uint8_t sw = collision_w[i];
            uint8_t sh = collision_h[i];
            if (shot_open_terrain(sx, sy, sw, sh)) {
                if (!(shot->flags & BW_FLAG_PIERCING)) bw_pool_despawn(sh_h);
                continue;
            }
            for (j = 0u; j < target_count; j++) {
                uint8_t ti = target_idx[j];
                if (!bw_pool_alive[ti] || bw_pool_gen[ti] != collision_gen[ti]) continue;
                {
                    BWObject *target = &bw_pool[ti].obj;
                    BWHandle th = BW_MAKE_HANDLE(ti, bw_pool_gen[ti]);
                    int16_t tx = collision_x[ti];
                    int16_t ty = collision_y[ti];
                    uint8_t tw = collision_w[ti];
                    uint8_t theight = collision_h[ti];
                    if (tx >= (int16_t)(sx + sw)) break;
                    if ((int16_t)(tx + tw) <= sx) continue;
                    if (!rect_hit(sx, sy, sw, sh, tx, ty, tw, theight)) continue;
                    if (target->type == BW_OBJ_ENEMY &&
                        target->subtype == BW_ENEMY_SHELLBACK &&
                        (int16_t)(sy + (int16_t)(sh >> 1u)) >= (int16_t)(ty + (int16_t)(theight >> 1u))) {
                        if (bw_game.stage == 5u && shot->hp <= 1) fire_enemy_shot(sx, sy, 0, difficulty_bullet_speed(), 0u);
                        set_sfx(BW_SFX_ENEMY_HIT);
                        bw_pool_despawn(sh_h);
                        break;
                    }
                    if (target->type == BW_OBJ_BOSS_PART &&
                        bw_game.stage == BW_BOSS_MIRROR_MANTA &&
                        bw_game.boss_phase == 1u &&
                        shot->subtype != BW_WEAPON_DRILL) {
                        /* Wing crystals reflect, the center eye takes the hit.
                         * Without a center gap a pilot without the drill could
                         * never break through phase 1. */
                        int16_t core_x = (int16_t)(tx + (int16_t)(tw >> 1u));
                        int16_t shot_x = (int16_t)(sx + (int16_t)(sw >> 1u));
                        int16_t core_delta = (int16_t)(shot_x - core_x);
                        if (core_delta < 0) core_delta = (int16_t)-core_delta;
                        if (core_delta > 6) {
                            fire_enemy_shot(sx, sy, 0, difficulty_bullet_speed(), 0u);
                            bw_pool_despawn(sh_h);
                            break;
                        }
                    }
                    damage_entity(th, shot->hp);
                    if (shot->flags & BW_FLAG_LASER) {
                        shot->flags = 0u;
                        spawn_player_shot((int16_t)(tx + 16), (int16_t)(ty + 4), 0, 0, 1u, BW_FLAG_PIERCING, 15u);
                    }
                    if (!(shot->flags & BW_FLAG_PIERCING)) bw_pool_despawn(sh_h);
                    break;
                }
            }
        }
    }
}

static void update_stage_flow(void) {
    uint8_t wave;
    if (bw_game.boss_defeated) {
        if (bw_game.clear_timer) bw_game.clear_timer--;
        if (bw_game.clear_timer == 0u) {
            if (bw_game.run_mode == BW_MODE_BOSS_TRIAL) {
                if (bw_game.boss_trial_stage + 1u >= BW_STAGE_COUNT) {
                    bw_game.boss_trial_unlocked = 1u;
                    bw_game.sound_test_unlocked = 1u;
                    bw_game.pending_scene = BW_SCENE_ENDING;
                } else {
                    bw_game.boss_trial_stage++;
                    bw_game.pending_scene = start_boss_trial_stage(bw_game.boss_trial_stage);
                }
            } else if (bw_game.run_mode == BW_MODE_PRACTICE) {
                /* Practice is replay-only: do not advance campaign progress or
                 * create a password from a practice clear. */
                bw_game.pending_scene = BW_SCENE_TITLE;
            } else if (bw_game.stage + 1u >= BW_STAGE_COUNT) {
                bw_game.highest_stage = BW_STAGE_COUNT - 1u;
                bw_game.boss_trial_unlocked = 1u;
                bw_game.sound_test_unlocked = 1u;
                bw_game.pending_scene = BW_SCENE_ENDING;
            } else {
                if (bw_game.highest_stage < bw_game.stage + 1u) bw_game.highest_stage = (uint8_t)(bw_game.stage + 1u);
                if (bw_game.highest_stage >= 2u) bw_game.practice_unlocked = 1u;
                bw_make_password(bw_game.password);
                bw_game.password_mode = 0u;
                bw_game.password_cursor = 5u;
                bw_game.password_error_timer = 0u;
                if (bw_game.difficulty == BW_DIFFICULTY_CADET ||
                    (bw_game.difficulty == BW_DIFFICULTY_PILOT && ((bw_game.stage & 1u) == 1u))) {
                    bw_game.pending_scene = BW_SCENE_PASSWORD;
                } else {
                    bw_game.pending_scene = BW_SCENE_STAGE_CLEAR;
                    bw_game.clear_timer = 70u;
                }
            }
        }
        return;
    }

    if (!bw_game.boss_spawned) {
        /* The boss gets first claim on a freed pool slot at the stage boundary.
         * Retrying a failed midboss or wave spawn here could starve the boss
         * forever when the pool is full. */
        if (bw_game.stage_timer >= BW_NORMAL_STAGE_END) {
            spawn_boss();
            return;
        }
        if (bw_game.stage_timer >= BW_MID_STAGE_CHECKPOINT && bw_game.checkpoint < 1u) bw_game.checkpoint = 1u;
        if (!bw_game.midboss_spawned && bw_game.stage_timer >= BW_MID_STAGE_CHECKPOINT) {
            if (spawn_midboss()) bw_game.midboss_spawned = 1u;
        }
        if (bw_game.stage_timer >= bw_game.next_wave) {
            wave = (uint8_t)(bw_game.next_wave / 95u);
            stage_wave(bw_game.stage, wave);
            bw_game.next_wave = (uint16_t)(bw_game.next_wave + 95u);
        }
        if (bw_game.stage_timer >= (uint16_t)(BW_NORMAL_STAGE_END - BW_BOSS_WARNING_FRAMES) && !bw_game.boss_warning_played) {
            bw_game.boss_warning_played = 1u;
            set_sfx(BW_SFX_WARNING);
        }
    }
}

static uint8_t update_play(uint8_t mask) {
    bw_game.pending_scene = BW_SCENE_PLAY;
    bw_game.frame++;
    if (edge_pressed(mask, 0x40u)) return BW_SCENE_PAUSE;
    if (bw_game.invuln_timer) bw_game.invuln_timer--;
    if (bw_game.palette_flash) bw_game.palette_flash--;
    if (bw_game.hit_timer) bw_game.hit_timer--;
    if (bw_game.graze_timer) bw_game.graze_timer--;
    if (bw_game.respawn_timer) {
        bw_game.respawn_timer--;
        if (bw_game.respawn_timer == 0u && bw_game.lives) respawn_player();
    }
    if (bw_game.chain_timer) {
        bw_game.chain_timer--;
        if (bw_game.chain_timer == 0u) bw_game.chain_count = 0u;
    }
    update_player(mask);
    /* Keep logical world timing unchanged so movement speed, timers, and wave
     * timing stay compatible. bw_collect_sprites interpolates moving world
     * objects on the intervening render frame. */
    if ((bw_game.frame & 1u) == 0u) {
        bw_game.stage_timer++;
        if (!bw_game.boss_spawned && bw_game.stage_timer < (uint16_t)(BW_NORMAL_STAGE_END - BW_BOSS_WARNING_FRAMES)) advance_stage_scroll();
        update_objects();
        update_stage_flow();
    }
    resolve_collisions();
    return bw_game.pending_scene;
}

static void init_stage_common(uint8_t stage) {
    bw_pool_init();
    bw_game.stage = stage;
    bw_game.selected_stage = stage;
    bw_game.intro_timer = (uint8_t)((stage == 0u && bw_game.run_mode == BW_MODE_MAIN_MISSION) ? 240u : 90u);
    bw_game.stage_timer = 0u;
    bw_game.scroll_y = BW_STAGE_SCROLL_START;
    bw_game.next_wave = 18u;
    bw_game.checkpoint = 0u;
    bw_game.boss_spawned = 0u;
    bw_game.boss_defeated = 0u;
    bw_game.boss_phase = 0u;
    bw_game.boss_guard = 0u;
    bw_game.boss_hp = 0u;
    bw_game.boss_max_hp = 0u;
    bw_game.clear_timer = 0u;
    bw_game.boss_warning_played = 0u;
    bw_game.medal_spawned = 0u;
    bw_game.midboss_spawned = 0u;
    terrain_open_count = 0u;
    bw_game.terrain_patch_count = 0u;
    bw_game.terrain_patch_full = 0u;
    bw_game.charge_frames = 0u;
    bw_game.charge_pinged = 0u;
    bw_game.palette_flash = 0u;
    bw_game.hit_timer = 0u;
    bw_game.hit_cause = 0u;
    bw_game.fire_cooldown = 0u;
    bw_game.invuln_timer = 120u;
    bw_game.player_dead = 0u;
    bw_game.respawn_timer = 0u;
    bw_game.chain_count = 0u;
    bw_game.chain_timer = 0u;
    bw_game.graze_timer = 0u;
    if (bw_game.bombs == 0u) bw_game.bombs = 3u;
    bw_game.player = spawn_object(BW_OBJ_PLAYER, 0u, 80, 122, 0, 0, 1, 1u, 8u, 8u);
    bw_game.boss = BW_HANDLE_NULL;
}

void bw_init(void) BW_BANKED {
    memset(&bw_game, 0, sizeof(bw_game));
    bw_pool_init();
    bw_game.scene = BW_SCENE_TITLE;
    bw_game.difficulty = BW_DIFFICULTY_PILOT;
    bw_game.weapon = BW_WEAPON_NEEDLE;
    bw_game.weapon_power = 1u;
    bw_game.highest_stage = 0u;
    bw_game.lives = difficulty_lives(bw_game.difficulty);
    bw_game.continues_left = difficulty_continues(bw_game.difficulty);
}

uint8_t bw_start_main(uint8_t difficulty) BW_BANKED {
    bw_game.run_mode = BW_MODE_MAIN_MISSION;
    bw_game.difficulty = difficulty;
    bw_game.lives = difficulty_lives(difficulty);
    bw_game.continues_left = difficulty_continues(difficulty);
    bw_game.weapon = BW_WEAPON_NEEDLE;
    bw_game.weapon_power = 1u;
    bw_game.speed_level = 1u;
    bw_game.shield = 0u;
    bw_game.bombs = 3u;
    bw_game.score = 0u;
    bw_game.medals = 0u;
    return bw_start_stage(0u);
}

uint8_t bw_start_practice(uint8_t stage) BW_BANKED {
    if (stage >= BW_STAGE_COUNT) stage = 0u;
    bw_game.run_mode = BW_MODE_PRACTICE;
    bw_game.lives = 3u;
    bw_game.continues_left = 0u;
    bw_game.weapon = BW_WEAPON_NEEDLE;
    bw_game.weapon_power = 1u;
    bw_game.speed_level = 1u;
    bw_game.shield = 0u;
    bw_game.bombs = 3u;
    bw_game.score = 0u;
    bw_game.medals = 0u;
    return bw_start_stage(stage);
}

uint8_t bw_start_boss_trial(uint8_t difficulty) BW_BANKED {
    bw_game.run_mode = BW_MODE_BOSS_TRIAL;
    bw_game.difficulty = difficulty;
    bw_game.lives = difficulty_lives(difficulty);
    bw_game.continues_left = 0u;
    bw_game.weapon = BW_WEAPON_NEEDLE;
    bw_game.weapon_power = 2u;
    bw_game.speed_level = 1u;
    bw_game.shield = 0u;
    bw_game.bombs = 3u;
    bw_game.score = 0u;
    bw_game.medals = 0u;
    bw_game.boss_trial_stage = 0u;
    return start_boss_trial_stage(0u);
}

uint8_t bw_start_stage(uint8_t stage) BW_BANKED {
    if (stage >= BW_STAGE_COUNT) stage = 0u;
    init_stage_common(stage);
    return BW_SCENE_STAGE_INTRO;
}

static uint8_t start_boss_trial_stage(uint8_t stage) {
    uint8_t scene = bw_start_stage(stage);
    bw_game.stage_timer = (uint16_t)(BW_NORMAL_STAGE_END - 1u);
    bw_game.scroll_y = scroll_for_stage_timer(BW_NORMAL_STAGE_END - 1u);
    bw_game.next_wave = next_wave_after_timer(BW_NORMAL_STAGE_END);
    bw_game.midboss_spawned = 1u;
    return scene;
}

static uint8_t bw_continue_stage(void) {
    uint8_t resume_stage;
    uint8_t resume_checkpoint;
    uint8_t scene;
    resume_stage = bw_game.stage;
    resume_checkpoint = bw_game.checkpoint;
    scene = bw_start_stage(resume_stage);
    if (bw_game.difficulty == BW_DIFFICULTY_ACE || resume_checkpoint == 0u) return scene;
    if (resume_checkpoint >= 2u) {
        bw_game.checkpoint = 2u;
        bw_game.stage_timer = BW_NORMAL_STAGE_END;
        bw_game.scroll_y = scroll_for_stage_timer(BW_NORMAL_STAGE_END);
        bw_game.next_wave = next_wave_after_timer(BW_NORMAL_STAGE_END);
        spawn_boss();
    } else {
        bw_game.checkpoint = 1u;
        bw_game.midboss_spawned = 1u;
        bw_game.stage_timer = BW_MID_STAGE_CHECKPOINT;
        bw_game.scroll_y = scroll_for_stage_timer(BW_MID_STAGE_CHECKPOINT);
        bw_game.next_wave = next_wave_after_timer(BW_MID_STAGE_CHECKPOINT);
    }
    return scene;
}

static uint8_t highest_selectable_stage(void) {
    return (bw_game.highest_stage < BW_STAGE_COUNT) ? bw_game.highest_stage : (uint8_t)(BW_STAGE_COUNT - 1u);
}

static uint8_t enter_password_scene(uint8_t entry_mode) {
    bw_game.password_mode = entry_mode;
    bw_game.password_cursor = 5u;
    bw_game.password_error_timer = 0u;
    bw_make_password(bw_game.password);
    return BW_SCENE_PASSWORD;
}

static uint8_t enter_practice_select(void) {
    bw_game.selected_stage = highest_selectable_stage();
    return BW_SCENE_STAGE_SELECT;
}

static uint8_t update_splash(uint8_t mask) {
    if (bw_game.splash_timer) bw_game.splash_timer--;
    if (bw_game.splash_timer == 0u ||
        edge_pressed(mask, 0x40u) ||
        edge_pressed(mask, 0x10u) ||
        edge_pressed(mask, 0x20u)) {
        return BW_SCENE_TITLE;
    }
    return BW_SCENE_SPLASH;
}

static uint8_t update_title(uint8_t mask) {
    uint8_t choices;
    uint8_t practice;
    uint8_t password_index;
    uint8_t boss_index;
    practice = (uint8_t)(bw_game.practice_unlocked || bw_game.highest_stage >= 2u);
    choices = (uint8_t)(3u + practice);
    if (bw_game.boss_trial_unlocked) choices++;
    if (bw_game.title_choice >= choices) bw_game.title_choice = (uint8_t)(choices - 1u);
    password_index = practice ? 2u : 1u;
    boss_index = (uint8_t)(password_index + 1u);
    if (edge_pressed(mask, 0x01u) && bw_game.title_choice) bw_game.title_choice--;
    if (edge_pressed(mask, 0x02u) && bw_game.title_choice + 1u < choices) bw_game.title_choice++;
    if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x10u) || edge_pressed(mask, 0x20u)) {
        if (bw_game.title_choice == 0u) return bw_start_main(bw_game.difficulty);
        if (practice && bw_game.title_choice == 1u) return enter_practice_select();
        if (bw_game.title_choice == password_index) return enter_password_scene(1u);
        if (bw_game.boss_trial_unlocked && bw_game.title_choice == boss_index) {
            return bw_start_boss_trial(bw_game.difficulty);
        }
        bw_game.option_choice = 0u;
        return BW_SCENE_OPTIONS;
    }
    return BW_SCENE_TITLE;
}

static uint8_t update_options(uint8_t mask) {
    if (edge_pressed(mask, 0x01u) && bw_game.option_choice) bw_game.option_choice--;
    if (edge_pressed(mask, 0x02u) && bw_game.option_choice < 2u) bw_game.option_choice++;
    if (edge_pressed(mask, 0x04u) || edge_pressed(mask, 0x08u) || edge_pressed(mask, 0x10u)) {
        if (bw_game.option_choice == 0u) bw_game.difficulty = (uint8_t)((bw_game.difficulty + 1u) % 3u);
        else if (bw_game.option_choice == 1u) bw_game.button_layout ^= 1u;
        else if (bw_game.sound_test_unlocked) bw_game.last_sfx = BW_SFX_PLAYER_SHOT;
    }
    if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x80u) || edge_pressed(mask, 0x20u)) return BW_SCENE_TITLE;
    return BW_SCENE_OPTIONS;
}

static uint8_t update_stage_select(uint8_t mask) {
    uint8_t max_stage;
    max_stage = highest_selectable_stage();
    if (bw_game.selected_stage > max_stage) bw_game.selected_stage = max_stage;
    if (edge_pressed(mask, 0x04u) || edge_pressed(mask, 0x01u)) {
        bw_game.selected_stage = bw_game.selected_stage ? (uint8_t)(bw_game.selected_stage - 1u) : max_stage;
    }
    if (edge_pressed(mask, 0x08u) || edge_pressed(mask, 0x02u)) {
        bw_game.selected_stage = (bw_game.selected_stage < max_stage) ? (uint8_t)(bw_game.selected_stage + 1u) : 0u;
    }
    if (edge_pressed(mask, 0x80u)) return BW_SCENE_TITLE;
    if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x10u) || edge_pressed(mask, 0x20u)) {
        return bw_start_practice(bw_game.selected_stage);
    }
    return BW_SCENE_STAGE_SELECT;
}

static uint8_t update_game_over(uint8_t mask) {
    if (edge_pressed(mask, 0x04u) || edge_pressed(mask, 0x08u)) bw_game.title_choice ^= 1u;
    if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x10u) || edge_pressed(mask, 0x20u)) {
        if (bw_game.title_choice == 0u && bw_game.continues_left) {
            bw_game.continues_left--;
            bw_game.lives = difficulty_lives(bw_game.difficulty);
            return bw_continue_stage();
        }
        return BW_SCENE_TITLE;
    }
    return BW_SCENE_GAME_OVER;
}

static uint8_t update_password(uint8_t mask) {
    if (bw_game.password_error_timer) bw_game.password_error_timer--;

    if (!bw_game.password_mode) {
        if (edge_pressed(mask, 0x80u) || edge_pressed(mask, 0x20u)) return BW_SCENE_TITLE;
        if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x10u)) {
            if (bw_game.stage + 1u < BW_STAGE_COUNT && bw_game.boss_defeated) {
                return bw_start_stage((uint8_t)(bw_game.stage + 1u));
            }
            return BW_SCENE_TITLE;
        }
        return BW_SCENE_PASSWORD;
    }

    if (edge_pressed(mask, 0x80u) || edge_pressed(mask, 0x20u)) return BW_SCENE_TITLE;
    if (edge_pressed(mask, 0x04u)) bw_game.password_cursor = bw_password_next_cursor(bw_game.password_cursor, -1);
    if (edge_pressed(mask, 0x08u)) bw_game.password_cursor = bw_password_next_cursor(bw_game.password_cursor, 1);
    if (edge_pressed(mask, 0x01u)) {
        bw_game.password[bw_game.password_cursor] = bw_password_cycle_char(
            bw_game.password[bw_game.password_cursor],
            1,
            (uint8_t)(bw_game.password_cursor == 10u));
        bw_game.password_error_timer = 0u;
    }
    if (edge_pressed(mask, 0x02u)) {
        bw_game.password[bw_game.password_cursor] = bw_password_cycle_char(
            bw_game.password[bw_game.password_cursor],
            -1,
            (uint8_t)(bw_game.password_cursor == 10u));
        bw_game.password_error_timer = 0u;
    }
    if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x10u)) {
        if (bw_load_password(bw_game.password)) {
            bw_game.run_mode = BW_MODE_MAIN_MISSION;
            bw_game.score = 0u;
            bw_game.password_mode = 0u;
            return bw_start_stage(bw_game.highest_stage);
        }
        bw_game.password_error_timer = 60u;
        set_sfx(BW_SFX_WARNING);
    }
    return BW_SCENE_PASSWORD;
}

static uint8_t update_stage_intro(uint8_t mask) {
    if (bw_game.intro_timer) bw_game.intro_timer--;
    if (bw_game.intro_timer == 0u || edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x10u) || edge_pressed(mask, 0x20u)) {
        return BW_SCENE_PLAY;
    }
    return BW_SCENE_STAGE_INTRO;
}

static uint8_t update_pause(uint8_t mask) {
    if ((mask & 0xc0u) == 0xc0u) return BW_SCENE_TITLE;
    if (edge_pressed(mask, 0x40u)) return BW_SCENE_PLAY;
    return BW_SCENE_PAUSE;
}

static uint8_t update_stage_clear(uint8_t mask) {
    if (bw_game.clear_timer) bw_game.clear_timer--;
    if (bw_game.clear_timer == 0u || edge_pressed(mask, 0x40u)) {
        return bw_start_stage((uint8_t)(bw_game.stage + 1u));
    }
    return BW_SCENE_STAGE_CLEAR;
}

static uint8_t update_ending(uint8_t mask) {
    if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x10u) || edge_pressed(mask, 0x20u)) return BW_SCENE_TITLE;
    return BW_SCENE_ENDING;
}

void bw_update(const BWInput *input) BW_BANKED {
    uint8_t mask;
    uint8_t next;
    mask = input_mask(input);
    bw_game.last_sfx = BW_SFX_NONE;
    switch (bw_game.scene) {
        case BW_SCENE_SPLASH:       next = update_splash(mask); break;
        case BW_SCENE_TITLE:        next = update_title(mask); break;
        case BW_SCENE_OPTIONS:      next = update_options(mask); break;
        case BW_SCENE_STAGE_SELECT: next = update_stage_select(mask); break;
        case BW_SCENE_STAGE_INTRO:  next = update_stage_intro(mask); break;
        case BW_SCENE_PLAY:         next = update_play(mask); break;
        case BW_SCENE_PAUSE:        next = update_pause(mask); break;
        case BW_SCENE_STAGE_CLEAR:  next = update_stage_clear(mask); break;
        case BW_SCENE_PASSWORD:     next = update_password(mask); break;
        case BW_SCENE_GAME_OVER:    next = update_game_over(mask); break;
        case BW_SCENE_ENDING:       next = update_ending(mask); break;
        default:                    next = bw_game.scene; break;
    }
    bw_game.scene = next;
    bw_game.last_input_mask = mask;
}

#ifndef __SDCC
uint8_t bw_live_objects(void) BW_BANKED {
    return (uint8_t)(BW_POOL_CAP - bw_pool_free_top);
}

static uint8_t count_objects_matching(uint8_t type, uint8_t subtype, uint8_t match_subtype) {
    uint8_t i;
    uint8_t count = 0u;
    for (i = 0u; i < bw_pool_end; i++) {
        if (!bw_pool_alive[i]) continue;
        {
            BWObject *o = &bw_pool[i].obj;
            if (o->type == type && (!match_subtype || o->subtype == subtype)) count++;
        }
    }
    return count;
}

uint8_t bw_count_objects(uint8_t type) BW_BANKED {
    return count_objects_matching(type, 0u, 0u);
}

uint8_t bw_count_objects_of(uint8_t type, uint8_t subtype) BW_BANKED {
    return count_objects_matching(type, subtype, 1u);
}
#endif

static void add_sprite_entry(BWSpriteEntry *out, uint8_t *count, uint8_t max_count, uint8_t tile, int16_t x, int16_t y, uint8_t flags) {
    if (*count >= max_count) return;
    if (y < (int16_t)BW_PLAY_TOP) return;
    if (x < -8 || x > 168 || y < -16 || y > 160) return;
    out[*count].tile = tile;
    out[*count].x = (uint8_t)x;
    out[*count].y = (uint8_t)y;
    out[*count].flags = flags;
    (*count)++;
}

static uint8_t explosion_render_tile(uint16_t timer) {
    /* Dedicated burst frames, not the bullet tiles. Impact first, then fade. */
    if (timer > 13u) return 39u;
    if (timer > 8u) return 38u;
    if (timer > 4u) return 37u;
    return 36u;
}


uint8_t bw_collect_sprites(BWSpriteEntry *out, uint8_t max_count) BW_BANKED {
    uint8_t count = 0u;
    uint8_t i;
    if (out == 0 || max_count == 0u) return 0u;
    for (i = 0u; i < bw_pool_end && count < max_count; i++) {
        if (!bw_pool_alive[i]) continue;
        {
        BWObject *o = &bw_pool[i].obj;
        BWPosition *p = &bw_pool[i].pos;
        BWVelocity *v = &bw_pool[i].vel;
        BWRender *r = &bw_pool[i].ren;
        int32_t render_x = p->x;
        int32_t render_y = p->y;
        int16_t x;
        int16_t y;
        if (o->type == BW_OBJ_PLAYER && bw_game.player_dead) continue;
        if (o->type == BW_OBJ_PLAYER && bw_game.invuln_timer && (bw_game.invuln_timer & 4u)) continue;
        if (o->type != BW_OBJ_PLAYER && (bw_game.frame & 1u)) {
            render_x += half_velocity_for_render(v->x);
            render_y += half_velocity_for_render(v->y);
        }
        x = (int16_t)(fix_to_render_px(render_x) - 4);
        y = (int16_t)(fix_to_render_px(render_y) - 4);
        if (o->type == BW_OBJ_PLAYER) {
            add_sprite_entry(out, &count, max_count, (bw_game.shield && !(bw_game.frame & 8u)) ? 21u : 1u, x, y, 0u);
            add_sprite_entry(out, &count, max_count, (bw_game.frame & 4u) ? 2u : 3u, x, (int16_t)(y + 8), 0u);
        } else if (o->type == BW_OBJ_BOSS_PART) {
            if (!(bw_game.stage == BW_BOSS_BLACKWATER_CORE && bw_game.boss_phase == 2u)) {
                add_sprite_entry(out, &count, max_count, r->tile, (int16_t)(x - 8), y, 0u);
                add_sprite_entry(out, &count, max_count, (uint8_t)(r->tile + 1u), x, y, 0u);
                add_sprite_entry(out, &count, max_count, (uint8_t)(r->tile + 2u), (int16_t)(x + 8), y, 0u);
                if (bw_game.stage == BW_BOSS_BLACKWATER_CORE && bw_game.boss_phase == 1u) {
                    int8_t gap = (int8_t)brain_shield_x[(bw_game.frame >> 4) & 3u];
                    add_sprite_entry(out, &count, max_count, 21u, (int16_t)(x + gap), (int16_t)(y + 4), 0u);
                    add_sprite_entry(out, &count, max_count, 21u, (int16_t)(x - gap), (int16_t)(y + 4), 0u);
                }
                y = (int16_t)(y + 8);
            }
            add_sprite_entry(out, &count, max_count, (uint8_t)(r->tile + 3u), x, y, (uint8_t)(bw_game.frame & 0x20u));
        } else if (o->type == BW_OBJ_EXPLOSION) {
            add_sprite_entry(out, &count, max_count, explosion_render_tile(o->timer), x, y, 0u);
        } else if (o->type == BW_OBJ_PICKUP && y > 124 && (bw_game.frame & 8u)) {
            continue;
        } else {
            uint8_t tile = r->tile;
            if (o->type == BW_OBJ_ENEMY_SHOT && o->timer) {
                tile = o->subtype ? 23u : 16u;
            }
            add_sprite_entry(out, &count, max_count, tile, x, y, r->flags);
        }
        }
    }
    if (bw_game.charge_frames >= 20u && count < max_count &&
        (bw_game.charge_frames < BW_CHARGE_FULL || !(bw_game.frame & 8u))) {
        BWPosition *p = pos_of(bw_game.player);
        if (p != 0) {
            uint8_t tile = (bw_game.charge_frames >= BW_CHARGE_FULL) ? 17u : (bw_game.charge_frames >= 45u ? 7u : 6u);
            add_sprite_entry(out, &count, max_count, tile, (int16_t)(fix_to_render_px(p->x) + 9), (int16_t)(fix_to_render_px(p->y) - 2), 0u);
        }
    }
    return count;
}

static void build_bg_rows(uint8_t *out, uint8_t rows) {
    uint8_t y;
    uint16_t world_row = bw_game.scroll_y >> 3;
    uint8_t *dest = out;
    if (!out) return;
    memset(dest, BW_TILE_UI_DARK, BW_HUD_TILES_H * BW_SCREEN_TILES_W);
    dest += BW_HUD_TILES_H * BW_SCREEN_TILES_W;
    for (y = BW_HUD_TILES_H; y < rows; y++) {
        bw_build_bg_row(dest, world_row++);
        dest += BW_SCREEN_TILES_W;
    }
    if (bw_game.boss_spawned && !bw_game.boss_defeated &&
        !(bw_game.stage == BW_BOSS_BLACKWATER_CORE && bw_game.boss_phase == 2u)) {
        out[3u * BW_SCREEN_TILES_W + 8u] = BW_TILE_BOSS_BODY;
        out[3u * BW_SCREEN_TILES_W + 9u] = BW_TILE_BOSS_BODY;
        out[3u * BW_SCREEN_TILES_W + 10u] = BW_TILE_BOSS_BODY;
        out[3u * BW_SCREEN_TILES_W + 11u] = BW_TILE_BOSS_BODY;
        out[4u * BW_SCREEN_TILES_W + 9u] = BW_TILE_BOSS_BODY;
        out[4u * BW_SCREEN_TILES_W + 10u] = BW_TILE_BOSS_BODY;
    }
}

void bw_build_scrolled_bg(uint8_t *out_20x19) BW_BANKED {
    build_bg_rows(out_20x19, (uint8_t)(BW_SCREEN_TILES_H + 1u));
}

void bw_build_bg_row(uint8_t *out_20, uint16_t row) BW_BANKED {
    uint8_t x;
    if (out_20 == 0) return;
    for (x = 0u; x < BW_SCREEN_TILES_W; x++) {
        out_20[x] = stage_tile_at(bw_game.stage, x, row);
    }
}

#ifndef __SDCC
void bw_build_bg(uint8_t *out_20x18) BW_BANKED {
    build_bg_rows(out_20x18, BW_SCREEN_TILES_H);
}
#endif

uint8_t bw_consume_sfx(void) BW_BANKED {
    uint8_t sfx;
    sfx = bw_game.last_sfx;
    bw_game.last_sfx = BW_SFX_NONE;
    return sfx;
}

void bw_format_score_6(char *out_6_chars, uint32_t value) BW_BANKED {
    uint8_t i;
    uint8_t digit;
    uint32_t place;
    if (out_6_chars == 0) return;
    if (value > 999999u) value = 999999u;
    for (i = 0u; i < 6u; i++) {
        digit = 0u;
        place = i ? (uint32_t)score_places[(uint8_t)(i - 1u)] : 100000u;
        while (value >= place) {
            value -= place;
            digit++;
        }
        out_6_chars[i] = (char)('0' + digit);
    }
}

void bw_format_hud(char *out_20_chars) BW_BANKED {
    static const char weapon_glyph[BW_WEAPON_COUNT] = { 'N', 'F', 'D', 'M', 'S' };
    uint8_t mult;
    if (out_20_chars == 0) return;
    memset(out_20_chars, ' ', 20u);
    out_20_chars[0] = 'L';
    out_20_chars[1] = (char)('0' + (bw_game.lives > BW_MAX_LIVES ? BW_MAX_LIVES : bw_game.lives));
    out_20_chars[3] = weapon_glyph[bw_game.weapon % BW_WEAPON_COUNT];
    out_20_chars[4] = (char)('0' + bw_game.weapon_power);
    out_20_chars[6] = 'B';
    out_20_chars[7] = (char)('0' + (bw_game.bombs > 9u ? 9u : bw_game.bombs));
    out_20_chars[9] = 'V';
    out_20_chars[10] = (char)('0' + bw_game.speed_level);
    mult = 1u;
    if (bw_game.chain_count >= 10u) mult = 4u;
    else if (bw_game.chain_count >= 6u) mult = 3u;
    else if (bw_game.chain_count >= 3u) mult = 2u;
    if (mult > 1u) {
        out_20_chars[12] = 'X';
        out_20_chars[13] = (char)('0' + mult);
    }
    bw_format_score_6(&out_20_chars[14], bw_game.score);
}

uint8_t bw_boss_health_segments(void) BW_BANKED {
    if (!bw_game.boss_spawned || bw_game.boss_defeated || bw_game.boss_max_hp == 0u) return 0u;
    return (uint8_t)((bw_game.boss_hp * 8u + bw_game.boss_max_hp - 1u) / bw_game.boss_max_hp);
}

#ifndef __SDCC
uint8_t bw_current_music_track(void) BW_BANKED {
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

const char *bw_stage_name(uint8_t stage) BW_BANKED {
    return stage < BW_STAGE_COUNT ? stage_names[stage] : "";
}

const char *bw_difficulty_name(uint8_t difficulty) BW_BANKED {
    return difficulty < 3u ? difficulty_names[difficulty] : "";
}

uint8_t bw_player_x_px(void) BW_BANKED {
    BWPosition *p = pos_of(bw_game.player);
    return p ? (uint8_t)(p->x >> BW_FP_SHIFT) : 80u;
}

uint8_t bw_player_y_px(void) BW_BANKED {
    BWPosition *p = pos_of(bw_game.player);
    return p ? (uint8_t)(p->y >> BW_FP_SHIFT) : 122u;
}

int16_t bw_test_player_vy(void) {
    BWVelocity *v = vel_of(bw_game.player);
    return v ? v->y : 0;
}

const char *bw_boss_name(uint8_t boss) BW_BANKED {
    return boss < BW_BOSS_COUNT ? boss_names[boss] : "";
}

const char *bw_weapon_name(uint8_t weapon) BW_BANKED {
    return weapon < BW_WEAPON_COUNT ? weapon_names[weapon] : "";
}

#endif
