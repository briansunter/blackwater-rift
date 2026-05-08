#include <stdint.h>
#include <string.h>

#define CECS_ENABLE_RESOURCES 0u
#define CECS_ENABLE_CONST_GET 0u
#define CECS_ENABLE_REMOVE 0u
#define CECS_ENABLE_QUERY_EACH 0u
#define CECS_ENABLE_SCHEDULES 0u
#define CECS_ENABLE_REGISTER_TYPES 0u
#define CECS_ENABLE_LIVE_COUNT 0u
#define CECS_IMPLEMENTATION
#include "game-logic.h"

#define BW_TILE_PX 8u
#define BW_PLAY_TOP 16u
#define BW_PLAYER_MIN_X 8
#define BW_PLAYER_MAX_X 144
#define BW_PLAYER_MIN_Y 24
#define BW_PLAYER_MAX_Y 132
#define BW_NORMAL_STAGE_END 1220u
#define BW_MID_STAGE_CHECKPOINT 610u
#define BW_BOSS_WARNING_FRAMES 90u
#define BW_STAGE_SCROLL_START 1536u
#define BW_CHAIN_TIME 90u
#define BW_PLAYER_BASE_SPEED (BW_FIX(1) + (BW_FIX(1) / 2))
#define BW_PLAYER_SPEED_STEP (BW_FIX(1) / 2)
#define BW_PLAYER_ACCEL (BW_FIX(1) / 4)
#define BW_PLAYER_DECEL (BW_FIX(1) / 2)
#define BW_PLAYER_FORWARD_SPEED BW_FIX(1)
#define BW_PLAYER_FORWARD_ACCEL (BW_FIX(1) / 2)
#define BW_FLAG_PIERCING 0x01u
#define BW_FLAG_HEAVY 0x02u
#define BW_FLAG_LASER 0x04u
#define BW_FLAG_MINE 0x08u
#define BW_FLAG_BOSS 0x10u
#define BW_FLAG_BLOCKABLE 0x20u
#define BW_FLAG_MINIBOSS 0x40u
#define BW_TERRAIN_OPEN_MAX 12u
#define BW_HAZARD_WARNING 0u
#define BW_HAZARD_ACTIVE 1u

typedef struct BWPosition {
    int32_t x;
    int32_t y;
} BWPosition;

typedef struct BWVelocity {
    int16_t x;
    int16_t y;
} BWVelocity;

typedef struct BWCollider {
    int8_t ox;
    int8_t oy;
    uint8_t w;
    uint8_t h;
} BWCollider;

typedef struct BWObject {
    uint8_t type;
    uint8_t subtype;
    uint8_t state;
    uint8_t flags;
    int16_t hp;
    uint16_t timer;
    uint8_t cooldown;
} BWObject;

typedef struct BWRender {
    uint8_t tile;
    uint8_t flags;
} BWRender;

CECS_COMPONENT_DECLARE(BWPosition);
CECS_COMPONENT_DECLARE(BWVelocity);
CECS_COMPONENT_DECLARE(BWCollider);
CECS_COMPONENT_DECLARE(BWObject);
CECS_COMPONENT_DECLARE(BWRender);

BWGame bw_game;
cecs_world bw_world;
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

static const char *const pod_upgrade_names[6] = {
    "NONE",
    "SPIKE CORE",
    "LENS CORE",
    "GUARD CORE",
    "PULSE CORE",
    "CHAIN CORE"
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

static void enter_password_scene(uint8_t entry_mode);
static void enter_practice_select(void);
static void update_stage_select(uint8_t mask);
static void update_password(uint8_t mask);
static void set_sfx(uint8_t sfx);
static void spawn_pickup(uint8_t pickup, int16_t x, int16_t y);
static cecs_entity spawn_enemy(uint8_t type, int16_t x, int16_t y, int8_t pattern);
static void fire_enemy_shot(int16_t x, int16_t y, int16_t vx, int16_t vy, uint8_t heavy);
static void start_boss_trial_stage(uint8_t stage);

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
    return (bw_game.button_layout == BW_LAYOUT_ALTERNATE) ? 0x10u : 0x20u;
}

static uint8_t pod_bit(void) {
    return (bw_game.button_layout == BW_LAYOUT_ALTERNATE) ? 0x20u : 0x10u;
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

static uint8_t difficulty_lives(uint8_t difficulty) {
    if (difficulty == BW_DIFFICULTY_CADET) return 5u;
    if (difficulty == BW_DIFFICULTY_ACE) return 2u;
    return 3u;
}

static uint8_t difficulty_continues(uint8_t difficulty) {
    if (difficulty == BW_DIFFICULTY_ACE) return 1u;
    return difficulty_lives(difficulty);
}

static int16_t difficulty_bullet_speed(void) {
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

static void move_downscreen_object(BWPosition *p, BWVelocity *v) {
    p->x += v->x;
    p->y += v->y;
}

static void advance_stage_scroll(void) {
    if (bw_game.scroll_y) bw_game.scroll_y--;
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

static void open_terrain(uint8_t stage, uint8_t x, uint16_t row) {
    uint8_t slot;
    if (terrain_open_at(stage, x, row)) return;
    slot = terrain_open_count;
    if (slot < BW_TERRAIN_OPEN_MAX) terrain_open_count++;
    else slot = (uint8_t)(bw_game.frame % BW_TERRAIN_OPEN_MAX);
    terrain_open_stage[slot] = stage;
    terrain_open_x[slot] = x;
    terrain_open_row[slot] = row;
    bw_game.terrain_version++;
}

static uint8_t stage_base_tile_at(uint8_t stage, uint8_t x, uint16_t row) {
    uint8_t band;
    uint8_t wobble;
    if (x == 0u || x == 19u) return BW_TILE_WALL;
    band = (uint8_t)(row & 31u);
    wobble = (uint8_t)((row + (uint16_t)(x * 3u)) & 15u);

    if (stage == 0u) {
        if ((x < 4u || x > 15u) && (band < 22u)) return BW_TILE_WALL;
        if ((x == 5u || x == 14u) && (band == 10u || band == 11u)) return BW_TILE_TURRET_MOUNT;
        if ((x == 9u || x == 10u) && band == 18u) return BW_TILE_HAZARD;
        if ((x == 7u || x == 12u) && band == 26u) return BW_TILE_DESTRUCTIBLE;
        return BW_TILE_WATER;
    }
    if (stage == 1u) {
        if ((x == 6u || x == 13u) && band == 22u) return BW_TILE_DESTRUCTIBLE;
        if ((wobble < 2u) || ((x == 3u || x == 16u) && band > 10u)) return BW_TILE_CRYSTAL;
        if ((x == 8u || x == 11u) && (band == 6u || band == 7u)) return BW_TILE_HAZARD;
        return BW_TILE_GROUND;
    }
    if (stage == 2u) {
        if ((x < 3u || x > 16u) || ((row / 12u) & 1u && (x == 8u || x == 11u))) return BW_TILE_WALL;
        if ((x == 9u || x == 10u) && band == 14u) return BW_TILE_GATE;
        if ((x == 6u || x == 13u) && band == 24u) return BW_TILE_DESTRUCTIBLE;
        if ((x == 4u || x == 15u) && (band == 20u || band == 21u)) return BW_TILE_TURRET_MOUNT;
        return BW_TILE_WATER;
    }
    if (stage == 3u) {
        if ((x < 2u || x > 17u) && band < 25u) return BW_TILE_WALL;
        if (((row + x) & 15u) == 0u) return BW_TILE_VENT_WARN;
        if ((x == 6u || x == 13u) && band == 9u) return BW_TILE_WALL;
        return BW_TILE_GROUND;
    }
    if (stage == 4u) {
        if ((x == 2u || x == 17u) && band < 28u) return BW_TILE_WALL;
        if (((row + (uint16_t)(x * 5u)) & 31u) == 8u) return BW_TILE_BLACK_POOL;
        if ((x == 8u || x == 11u) && band == 25u) return BW_TILE_DESTRUCTIBLE;
        if ((x == 5u || x == 14u) && band == 17u) return BW_TILE_TURRET_MOUNT;
        return BW_TILE_GROUND;
    }
    if (((row / 10u) & 1u) && (x < 5u || x > 14u)) return BW_TILE_WALL;
    if (!((row / 10u) & 1u) && (x == 8u || x == 11u) && band < 12u) return BW_TILE_WALL;
    if (((row + x) & 23u) == 3u) return BW_TILE_BLACK_POOL;
    if ((x == 9u || x == 10u) && band == 22u) return BW_TILE_DESTRUCTIBLE;
    return BW_TILE_GROUND;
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
        spawn_pickup(pickup, (int16_t)((tx << 3u) + 4u), (int16_t)ty);
    }
    set_sfx(BW_SFX_ENEMY_HIT);
    return 1u;
}

static void register_world(void) {
    cecs_world_init(&bw_world);
    CECS_COMPONENT(&bw_world, BWPosition);
    CECS_COMPONENT(&bw_world, BWVelocity);
    CECS_COMPONENT(&bw_world, BWCollider);
    CECS_COMPONENT(&bw_world, BWObject);
    CECS_COMPONENT(&bw_world, BWRender);
}

static BWPosition *pos_of(cecs_entity entity) {
    return CECS_GET(&bw_world, entity, BWPosition);
}

static BWVelocity *vel_of(cecs_entity entity) {
    return CECS_GET(&bw_world, entity, BWVelocity);
}

static BWObject *obj_of(cecs_entity entity) {
    return CECS_GET(&bw_world, entity, BWObject);
}

static BWCollider *col_of(cecs_entity entity) {
    return CECS_GET(&bw_world, entity, BWCollider);
}

static cecs_entity spawn_object(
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
    cecs_entity entity;
    BWPosition p;
    BWVelocity v;
    BWCollider c;
    BWObject o;
    BWRender r;

    entity = cecs_spawn(&bw_world);
    if (cecs_entity_is_null(entity)) return entity;

    p.x = BW_FIX(x);
    p.y = BW_FIX(y);
    v.x = vx;
    v.y = vy;
    c.ox = (int8_t)(-((int8_t)w / 2));
    c.oy = (int8_t)(-((int8_t)h / 2));
    c.w = w;
    c.h = h;
    o.type = type;
    o.subtype = subtype;
    o.state = 0u;
    o.flags = 0u;
    o.hp = hp;
    o.timer = 0u;
    o.cooldown = 0u;
    r.tile = tile;
    r.flags = 0u;

    CECS_ADD(&bw_world, entity, BWPosition, &p);
    CECS_ADD(&bw_world, entity, BWVelocity, &v);
    CECS_ADD(&bw_world, entity, BWCollider, &c);
    CECS_ADD(&bw_world, entity, BWObject, &o);
    CECS_ADD(&bw_world, entity, BWRender, &r);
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

static uint8_t entity_rect(cecs_entity entity, int16_t *x, int16_t *y, uint8_t *w, uint8_t *h) {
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

static void spawn_explosion(int16_t x, int16_t y) {
    cecs_entity e;
    e = spawn_object(BW_OBJ_EXPLOSION, 0u, x, y, 0, 0, 1, 22u, 8u, 8u);
    if (!cecs_entity_is_null(e)) {
        BWObject *o = obj_of(e);
        o->timer = 18u;
    }
}

static void award_score(uint16_t points) {
    uint8_t mult;
    mult = 1u;
    if (bw_game.chain_count >= 10u) mult = 4u;
    else if (bw_game.chain_count >= 6u) mult = 3u;
    else if (bw_game.chain_count >= 3u) mult = 2u;
    bw_game.score += (uint32_t)points * (uint32_t)mult;
    if (bw_game.chain_count < 99u) bw_game.chain_count++;
    bw_game.chain_timer = BW_CHAIN_TIME;
}

static uint16_t boss_time_bonus(void) {
    if (bw_game.boss_timer >= 600u) return 0u;
    return (uint16_t)(10000u - (uint16_t)(bw_game.boss_timer / 6u) * 100u);
}

static void clear_enemy_bullets(void) {
    cecs_query query;
    cecs_query_init(&query, &bw_world);
    cecs_query_require(&query, BWObject_component_id);
    while (cecs_query_next(&query)) {
        BWObject *o = CECS_QUERY_GET(&query, BWObject);
        if (o != 0 && o->type == BW_OBJ_ENEMY_SHOT) {
            cecs_despawn(&bw_world, query.entity);
        }
    }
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
}

static void player_hit(void) {
    BWPosition *p;
    if (bw_game.invuln_timer || bw_game.player_dead) return;
    if (bw_game.shield) {
        bw_game.shield = 0u;
        bw_game.invuln_timer = 90u;
        set_sfx(BW_SFX_PLAYER_DEATH);
        clear_enemy_bullets();
        return;
    }
    if (bw_game.lives) bw_game.lives--;
    if (bw_game.weapon_power > 1u) bw_game.weapon_power--;
    if (bw_game.speed_level) bw_game.speed_level--;
    p = pos_of(bw_game.player);
    if (p != 0) spawn_explosion((int16_t)(p->x >> BW_FP_SHIFT), (int16_t)(p->y >> BW_FP_SHIFT));
    bw_game.pod_upgrade = BW_POD_CORE_NONE;
    bw_game.player_dead = 1u;
    bw_game.respawn_timer = 72u;
    set_sfx(BW_SFX_PLAYER_DEATH);
    clear_enemy_bullets();
    if (bw_game.lives == 0u) {
        bw_game.scene = BW_SCENE_GAME_OVER;
        bw_game.title_choice = 0u;
    }
}

static void spawn_pickup(uint8_t pickup, int16_t x, int16_t y) {
    spawn_object(BW_OBJ_PICKUP, pickup, x, y, BW_FIX(1) / 2, BW_FIX(1) / 2, 1, (uint8_t)(24u + pickup), 8u, 8u);
}

static void cinder_tread_removed(BWObject *enemy) {
    if (bw_game.stage != BW_BOSS_CINDER_TREAD || enemy->subtype != BW_ENEMY_GATE_WALKER) return;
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
    } else if (enemy->subtype == BW_ENEMY_SKIM_DART && bw_game.stage == 5u) {
        fire_enemy_shot(x, y, 0, difficulty_bullet_speed(), 0u);
    } else if (enemy->subtype == BW_ENEMY_SHELLBACK && bw_game.stage == 5u) {
        spawn_enemy(BW_ENEMY_RIFT_LARVA, x, y, 0);
    }
    if (((bw_game.stage_timer + (uint16_t)x + (uint16_t)y) & 31u) == 0u) {
        spawn_pickup(BW_PICKUP_SCORE, x, y);
    }
}

static void damage_entity(cecs_entity entity, int16_t damage) {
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
        cecs_despawn(&bw_world, entity);
    }
}

static void spawn_player_shot(int16_t x, int16_t y, int16_t vx, int16_t vy, uint8_t power, uint8_t flags, uint8_t tile) {
    cecs_entity e;
    e = spawn_object(BW_OBJ_PLAYER_SHOT, bw_game.weapon, x, y, vx, vy, power, tile, 5u, 5u);
    if (!cecs_entity_is_null(e)) {
        BWObject *o = obj_of(e);
        o->flags = flags;
        o->timer = (flags & BW_FLAG_MINE) ? 61u : 90u;
    }
}

static void fire_pod_shot(int16_t x, int16_t y, int16_t vy) {
    if (bw_game.weapon == BW_WEAPON_MINE) {
        spawn_player_shot(x, y, 0, vy, 2u, BW_FLAG_MINE, 14u);
    } else if (bw_game.weapon == BW_WEAPON_SPARK) {
        spawn_player_shot(x, y, 0, vy, (uint8_t)(1u + bw_game.weapon_power), BW_FLAG_PIERCING, 15u);
    } else if (bw_game.pod_upgrade == BW_POD_CORE_CHAIN) {
        spawn_player_shot(x, y, 0, vy, 2u, (uint8_t)(BW_FLAG_PIERCING | BW_FLAG_LASER), 15u);
        spawn_player_shot((int16_t)(x - 5), y, (int16_t)-BW_FIX(1), vy, 1u, BW_FLAG_PIERCING, 15u);
        spawn_player_shot((int16_t)(x + 5), y, BW_FIX(1), vy, 1u, BW_FLAG_PIERCING, 15u);
    } else {
        spawn_player_shot(x, y, 0, vy, 1u, 0u, 11u);
    }
}

static void fire_weapon(uint8_t charged) {
    BWPosition *p;
    int16_t x;
    int16_t y;
    uint8_t pow;
    uint8_t lens;
    p = pos_of(bw_game.player);
    if (p == 0) return;
    x = (int16_t)(p->x >> BW_FP_SHIFT);
    y = (int16_t)(p->y >> BW_FP_SHIFT);
    pow = bw_game.weapon_power;
    lens = (uint8_t)(bw_game.pod_state == BW_POD_ATTACHED_FRONT && bw_game.pod_upgrade == BW_POD_CORE_LENS);
    if (charged) {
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
            spawn_player_shot(x, (int16_t)(y - 10), 0, (int16_t)-BW_FIX(7), (uint8_t)(5u + pow + lens), BW_FLAG_PIERCING, 12u);
        }
        set_sfx(BW_SFX_PLAYER_SHOT);
        return;
    }

    if (bw_game.weapon == BW_WEAPON_NEEDLE) {
        if (pow == 1u) {
            spawn_player_shot(x, (int16_t)(y - 9), 0, (int16_t)-BW_FIX(6), (uint8_t)(1u + lens), 0u, 10u);
        } else {
            spawn_player_shot((int16_t)(x - 4), (int16_t)(y - 9), 0, (int16_t)-BW_FIX(6), (uint8_t)(1u + lens), 0u, 10u);
            spawn_player_shot((int16_t)(x + 4), (int16_t)(y - 9), 0, (int16_t)-BW_FIX(6), (uint8_t)(1u + lens), 0u, 10u);
            if (pow >= 3u) spawn_player_shot(x, (int16_t)(y - 13), 0, (int16_t)-BW_FIX(7), (uint8_t)(1u + lens), 0u, 10u);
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
        spawn_player_shot(x, (int16_t)(y - 9), 0, (int16_t)-BW_FIX(7), (uint8_t)(2u + pow + lens), BW_FLAG_PIERCING, 12u);
    } else if (bw_game.weapon == BW_WEAPON_MINE) {
        spawn_player_shot(x, (int16_t)(y + 8), 0, (pow >= 2u) ? (int16_t)-BW_FIX(1) : BW_FIX(1) / 2, (uint8_t)(2u + pow), BW_FLAG_MINE, 14u);
    } else {
        spawn_player_shot(x, (int16_t)(y - 4), 0, (int16_t)-BW_FIX(3), (uint8_t)(1u + pow), (uint8_t)(BW_FLAG_PIERCING | (pow >= 3u ? BW_FLAG_LASER : 0u)), 15u);
    }
    set_sfx(BW_SFX_PLAYER_SHOT);
}

static void fire_enemy_shot(int16_t x, int16_t y, int16_t vx, int16_t vy, uint8_t heavy) {
    cecs_entity e;
    e = spawn_object(BW_OBJ_ENEMY_SHOT, heavy ? 1u : 0u, x, y, vx, vy, 1, heavy ? 19u : 18u, heavy ? 6u : 4u, heavy ? 6u : 4u);
    if (!cecs_entity_is_null(e)) {
        BWObject *o = obj_of(e);
        o->flags = heavy ? BW_FLAG_HEAVY : BW_FLAG_BLOCKABLE;
    }
}

static void spawn_laser_column(int16_t x, int16_t y_top, uint8_t active) {
    uint8_t i;
    uint8_t limit;
    limit = active == 2u ? 3u : 7u;
    for (i = 0u; i < limit; i++) {
        int16_t y = (int16_t)(y_top + (int16_t)(i * 16u));
        cecs_entity e;
        if (y > 148) break;
        e = spawn_object(BW_OBJ_HAZARD, active ? BW_HAZARD_ACTIVE : BW_HAZARD_WARNING, x, y, 0, 0, 1, active ? 20u : 16u, 5u, 16u);
        if (!cecs_entity_is_null(e)) {
            BWObject *o = obj_of(e);
            o->timer = 14u;
        }
    }
}

static cecs_entity spawn_enemy(uint8_t type, int16_t x, int16_t y, int8_t pattern) {
    cecs_entity e;
    uint8_t hp;
    hp = enemy_hp[type % BW_ENEMY_TYPE_COUNT];
    if (bw_game.difficulty == BW_DIFFICULTY_ACE && hp < 9u) hp++;
    e = spawn_object(BW_OBJ_ENEMY, type, x, y, 0, BW_FIX(1), hp, (uint8_t)(40u + type), (type == BW_ENEMY_GATE_WALKER) ? 14u : 8u, (type == BW_ENEMY_GATE_WALKER) ? 14u : 8u);
    if (!cecs_entity_is_null(e)) {
        BWObject *o = obj_of(e);
        BWVelocity *v = vel_of(e);
        o->state = (uint8_t)pattern;
        if (type == BW_ENEMY_SKIM_DART) v->y = (int16_t)(BW_FIX(2) + (bw_game.stage > 2u ? BW_FIX(1) / 2 : 0));
        else if (type == BW_ENEMY_SPLIT_GULL) { v->x = (pattern < 0) ? (int16_t)-BW_FIX(1) : BW_FIX(1); v->y = BW_FIX(1); }
        else if (type == BW_ENEMY_MUD_CRAWLER) { v->x = (pattern < 0) ? (int16_t)-BW_FIX(1) : BW_FIX(1); v->y = BW_FIX(1) / 2; }
        else if (type == BW_ENEMY_REEF_TURRET || type == BW_ENEMY_CORE_EYE) { v->y = BW_FIX(1) / 4; o->cooldown = 50u; }
        else if (type == BW_ENEMY_IRON_LEECH) { v->y = BW_FIX(1); }
        else if (type == BW_ENEMY_SIGNAL_WASP) { v->x = (pattern < 0) ? BW_FIX(2) : (int16_t)-BW_FIX(2); v->y = BW_FIX(1); }
        else if (type == BW_ENEMY_GATE_WALKER) { v->y = BW_FIX(1) / 2; o->cooldown = 40u; }
        else if (type == BW_ENEMY_CHAIN_MINE) { v->y = BW_FIX(1) / 3; o->flags = BW_FLAG_MINE; }
    }
    return e;
}

static void spawn_midboss(void) {
    static const uint8_t midboss_types[BW_STAGE_COUNT] = {
        BW_ENEMY_REEF_TURRET,
        BW_ENEMY_CHAIN_MINE,
        BW_ENEMY_GATE_WALKER,
        BW_ENEMY_GATE_WALKER,
        BW_ENEMY_CORE_EYE,
        BW_ENEMY_CORE_EYE
    };
    cecs_entity e;
    e = spawn_enemy(midboss_types[bw_game.stage], 80, 8, 0);
    if (!cecs_entity_is_null(e)) {
        BWObject *o = obj_of(e);
        BWVelocity *v = vel_of(e);
        o->flags |= BW_FLAG_MINIBOSS;
        o->hp = (int16_t)(10u + bw_game.stage * 2u);
        o->cooldown = 24u;
        if (v != 0) {
            v->y = BW_FIX(1) / 3;
            if (bw_game.stage == 0u) v->x = BW_FIX(1);
        }
    }
    set_sfx(BW_SFX_WARNING);
}

static void spawn_boss(void) {
    cecs_entity e;
    uint8_t boss;
    boss = bw_game.stage;
    bw_game.checkpoint = 2u;
    bw_game.boss_spawned = 1u;
    bw_game.boss_phase = 0u;
    bw_game.boss_timer = 0u;
    bw_game.boss_max_hp = (uint16_t)(46u + (uint16_t)boss * 20u);
    if (boss == BW_BOSS_BLACKWATER_CORE) bw_game.boss_max_hp = 132u;
    bw_game.boss_hp = bw_game.boss_max_hp;
    e = spawn_object(BW_OBJ_BOSS_PART, boss, 80, 35, BW_FIX(1), 0, (int16_t)bw_game.boss_max_hp, (uint8_t)(60u + boss), 28u, 18u);
    if (!cecs_entity_is_null(e)) {
        bw_game.boss = e;
    }
    set_sfx(BW_SFX_WARNING);
}

static void stage_wave(uint8_t stage, uint8_t wave) {
    if (stage == 0u) {
        if (wave == 0u) { spawn_enemy(BW_ENEMY_SKIM_DART, 60, 12, 0); spawn_enemy(BW_ENEMY_SKIM_DART, 100, 8, 0); }
        else if (wave == 1u) { spawn_enemy(BW_ENEMY_SKIM_DART, 40, 8, 0); spawn_enemy(BW_ENEMY_SKIM_DART, 72, 0, 0); spawn_enemy(BW_ENEMY_SKIM_DART, 104, 8, 0); spawn_enemy(BW_ENEMY_SKIM_DART, 136, 0, 0); spawn_pickup(BW_PICKUP_POWER, 80, 24); }
        else if (wave == 2u) { spawn_enemy(BW_ENEMY_REEF_TURRET, 32, 24, 0); spawn_enemy(BW_ENEMY_SPLIT_GULL, 44, 0, -1); spawn_enemy(BW_ENEMY_SPLIT_GULL, 116, 0, 1); }
        else if (wave == 3u) { spawn_pickup(BW_PICKUP_WEAPON_F, 80, 20); spawn_enemy(BW_ENEMY_MUD_CRAWLER, 24, 20, 1); spawn_enemy(BW_ENEMY_MUD_CRAWLER, 136, 16, -1); }
        else { spawn_enemy((wave & 1u) ? BW_ENEMY_SPLIT_GULL : BW_ENEMY_REEF_TURRET, (int16_t)(32u + (wave * 17u) % 96u), 8, (wave & 1u) ? -1 : 1); }
    } else if (stage == 1u) {
        if (wave == 0u) { spawn_enemy(BW_ENEMY_IRON_LEECH, 40, 8, 0); spawn_enemy(BW_ENEMY_IRON_LEECH, 120, 8, 0); }
        else if (wave == 1u) { spawn_enemy(BW_ENEMY_SHELLBACK, 80, 8, 0); spawn_pickup(BW_PICKUP_WEAPON_D, 70, 24); }
        else if (wave == 2u) { spawn_enemy(BW_ENEMY_CHAIN_MINE, 64, 28, 0); spawn_enemy(BW_ENEMY_CHAIN_MINE, 96, 28, 0); spawn_enemy(BW_ENEMY_SIGNAL_WASP, 150, 40, 1); }
        else { spawn_enemy((wave & 1u) ? BW_ENEMY_SHELLBACK : BW_ENEMY_SIGNAL_WASP, (wave & 1u) ? 80 : 10, 12, (wave & 1u) ? 0 : -1); }
    } else if (stage == 2u) {
        if (wave == 0u) { spawn_enemy(BW_ENEMY_MUD_CRAWLER, 40, 8, 1); spawn_enemy(BW_ENEMY_SPORE_POD, 110, 12, 0); }
        else if (wave == 1u) { spawn_enemy(BW_ENEMY_GATE_WALKER, 80, 8, 0); spawn_pickup(BW_PICKUP_SPEED, 60, 24); }
        else if (wave == 2u) { spawn_enemy(BW_ENEMY_CORE_EYE, 40, 18, 0); spawn_enemy(BW_ENEMY_CORE_EYE, 120, 18, 0); }
        else { spawn_enemy((wave & 1u) ? BW_ENEMY_GATE_WALKER : BW_ENEMY_SPORE_POD, (int16_t)(48u + (wave * 13u) % 64u), 8, 0); }
    } else if (stage == 3u) {
        if (wave == 0u) { spawn_enemy(BW_ENEMY_GATE_WALKER, 68, 8, 0); spawn_enemy(BW_ENEMY_SHELLBACK, 112, 8, 0); spawn_enemy(BW_ENEMY_SKIM_DART, 84, 4, 0); }
        else if (wave == 1u) { spawn_enemy(BW_ENEMY_REEF_TURRET, 40, 18, 0); spawn_enemy(BW_ENEMY_REEF_TURRET, 120, 18, 0); spawn_pickup(BW_PICKUP_WEAPON_M, 80, 24); }
        else if (wave == 2u) { spawn_enemy(BW_ENEMY_SIGNAL_WASP, 150, 36, 1); spawn_enemy(BW_ENEMY_SIGNAL_WASP, 10, 54, -1); }
        else { spawn_enemy((wave & 1u) ? BW_ENEMY_GATE_WALKER : BW_ENEMY_SHELLBACK, (int16_t)(44u + (wave * 19u) % 72u), 8, 0); }
    } else if (stage == 4u) {
        if (wave == 0u) { spawn_enemy(BW_ENEMY_SIGNAL_WASP, 150, 40, 1); spawn_enemy(BW_ENEMY_SIGNAL_WASP, 10, 24, -1); bw_game.last_sfx = BW_SFX_WARNING; }
        else if (wave == 1u) { spawn_enemy(BW_ENEMY_CORE_EYE, 80, 18, 0); spawn_pickup(BW_PICKUP_WEAPON_S, 80, 30); }
        else if (wave == 2u) { spawn_enemy(BW_ENEMY_RIFT_LARVA, 48, 8, 0); spawn_enemy(BW_ENEMY_RIFT_LARVA, 112, 8, 0); spawn_enemy(BW_ENEMY_SPORE_POD, 80, 12, 0); }
        else { spawn_enemy((wave & 1u) ? BW_ENEMY_CORE_EYE : BW_ENEMY_RIFT_LARVA, (int16_t)(30u + (wave * 23u) % 100u), 8, 0); }
    } else {
        if (wave == 0u) { spawn_enemy(BW_ENEMY_RIFT_LARVA, 44, 8, 0); spawn_enemy(BW_ENEMY_RIFT_LARVA, 116, 8, 0); spawn_enemy(BW_ENEMY_SKIM_DART, 80, 4, 0); }
        else if (wave == 1u) { spawn_enemy(BW_ENEMY_CORE_EYE, 44, 18, 0); spawn_enemy(BW_ENEMY_SHELLBACK, 96, 8, 0); }
        else if (wave == 2u) { spawn_enemy(BW_ENEMY_GATE_WALKER, 80, 8, 0); spawn_enemy(BW_ENEMY_SPORE_POD, 120, 16, 0); }
        else { spawn_enemy((wave & 1u) ? BW_ENEMY_GATE_WALKER : BW_ENEMY_RIFT_LARVA, (int16_t)(42u + (wave * 11u) % 76u), 8, 0); }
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
    } else if (type == BW_PICKUP_POD_CORE) {
        bw_game.pod_upgrade++;
        if (bw_game.pod_upgrade > BW_POD_CORE_CHAIN) bw_game.pod_upgrade = BW_POD_CORE_SPIKE;
        bw_game.pod_disabled_timer = 0u;
    } else if (type == BW_PICKUP_1UP) {
        if (bw_game.lives < 9u) bw_game.lives++;
    } else if (type == BW_PICKUP_RIFT_MEDAL) {
        bw_game.medals |= (uint8_t)(1u << bw_game.stage);
        bw_game.score += 5000u;
    }
    set_sfx(BW_SFX_PICKUP);
}

#ifndef __SDCC
void bw_test_collect_pickup(uint8_t pickup) {
    collect_pickup(pickup);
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
    cecs_query query;
    cecs_query_init(&query, &bw_world);
    cecs_query_require(&query, BWObject_component_id);
    while (cecs_query_next(&query)) {
        BWObject *o = CECS_QUERY_GET(&query, BWObject);
        if (o != 0 && o->type == BW_OBJ_ENEMY && o->subtype == type) return o->hp;
    }
    return -1;
}

void bw_test_set_object_position(uint8_t type, uint8_t subtype, int16_t x, int16_t y) {
    cecs_query query;
    cecs_query_init(&query, &bw_world);
    cecs_query_require(&query, BWObject_component_id);
    cecs_query_require(&query, BWPosition_component_id);
    while (cecs_query_next(&query)) {
        BWObject *o = CECS_QUERY_GET(&query, BWObject);
        BWPosition *p = CECS_QUERY_GET(&query, BWPosition);
        if (o != 0 && p != 0 && o->type == type && o->subtype == subtype) {
            p->x = BW_FIX(x);
            p->y = BW_FIX(y);
            return;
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
    int16_t step_y;
    int32_t old_x;
    int32_t old_y;
    uint8_t fbit;
    uint8_t pbit;
    uint8_t fire_down;
    uint8_t fire_pressed;
    uint8_t fire_released;
    int16_t px;
    int16_t py;
    uint8_t tile;

    p = pos_of(bw_game.player);
    v = vel_of(bw_game.player);
    if (p == 0 || v == 0 || bw_game.player_dead) return;

    speed = player_move_speed();
    target_x = 0;
    target_y = 0;
    if ((mask & 0x04u) && !(mask & 0x08u)) target_x = (int16_t)-speed;
    if ((mask & 0x08u) && !(mask & 0x04u)) target_x = speed;
    if ((mask & 0x01u) && !(mask & 0x02u)) target_y = (int16_t)-BW_PLAYER_FORWARD_SPEED;
    if ((mask & 0x02u) && !(mask & 0x01u)) target_y = speed;

    v->x = approach_i16(v->x, target_x, target_x ? BW_PLAYER_ACCEL : BW_PLAYER_DECEL);
    step_y = target_y ? ((target_y < 0) ? BW_PLAYER_FORWARD_ACCEL : BW_PLAYER_ACCEL) : BW_PLAYER_DECEL;
    v->y = approach_i16(v->y, target_y, step_y);
    old_x = p->x;
    p->x += v->x;
    p->x = clamp_fix_i32(p->x, BW_PLAYER_MIN_X, BW_PLAYER_MAX_X);
    px = (int16_t)(p->x >> BW_FP_SHIFT);
    py = (int16_t)(p->y >> BW_FP_SHIFT);
    tile = tile_at_screen((uint8_t)px, (uint8_t)py);
    if (tile_solid(tile)) {
        p->x = old_x;
        v->x = 0;
    }

    old_y = p->y;
    p->y += v->y;
    p->y = clamp_fix_i32(p->y, BW_PLAYER_MIN_Y, BW_PLAYER_MAX_Y);
    px = (int16_t)(p->x >> BW_FP_SHIFT);
    py = (int16_t)(p->y >> BW_FP_SHIFT);
    tile = tile_at_screen((uint8_t)px, (uint8_t)py);
    if (tile_solid(tile)) {
        p->y = old_y;
        v->y = 0;
        px = (int16_t)(p->x >> BW_FP_SHIFT);
        py = (int16_t)(p->y >> BW_FP_SHIFT);
        tile = tile_at_screen((uint8_t)px, (uint8_t)py);
    }
    if (tile_hazard(tile)) player_hit();

    fbit = fire_bit();
    pbit = pod_bit();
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

    if (edge_pressed(mask, pbit)) {
        if (bw_game.pod_state == BW_POD_ATTACHED_FRONT || bw_game.pod_state == BW_POD_ATTACHED_REAR) {
            bw_game.pod_state = BW_POD_LAUNCHED;
            set_sfx(BW_SFX_POD_LAUNCH);
        } else if (bw_game.pod_state != BW_POD_DISABLED) {
            bw_game.pod_state = BW_POD_RETURNING;
            set_sfx(BW_SFX_POD_RECALL);
        }
    }
    if (edge_pressed(mask, 0x80u) && (bw_game.pod_state == BW_POD_ATTACHED_FRONT || bw_game.pod_state == BW_POD_ATTACHED_REAR)) {
        bw_game.pod_mount ^= 1u;
        bw_game.pod_state = bw_game.pod_mount ? BW_POD_ATTACHED_REAR : BW_POD_ATTACHED_FRONT;
    }
}

static void update_pod(void) {
    BWPosition *pp;
    BWPosition *podp;
    BWVelocity *podv;
    int16_t px;
    int16_t py;
    int16_t x;
    int16_t y;

    pp = pos_of(bw_game.player);
    podp = pos_of(bw_game.pod);
    podv = vel_of(bw_game.pod);
    if (pp == 0 || podp == 0 || podv == 0) return;
    px = (int16_t)(pp->x >> BW_FP_SHIFT);
    py = (int16_t)(pp->y >> BW_FP_SHIFT);
    x = (int16_t)(podp->x >> BW_FP_SHIFT);
    y = (int16_t)(podp->y >> BW_FP_SHIFT);

    if (bw_game.pod_disabled_timer) {
        bw_game.pod_disabled_timer--;
        bw_game.pod_state = BW_POD_DISABLED;
    } else if (bw_game.pod_state == BW_POD_DISABLED) {
        bw_game.pod_state = bw_game.pod_mount ? BW_POD_ATTACHED_REAR : BW_POD_ATTACHED_FRONT;
    }

    if (bw_game.pod_state == BW_POD_ATTACHED_FRONT || bw_game.pod_state == BW_POD_ATTACHED_REAR) {
        podp->x = BW_FIX(px);
        podp->y = BW_FIX((bw_game.pod_state == BW_POD_ATTACHED_FRONT) ? (int16_t)(py - 12) : (int16_t)(py + 12));
        podv->x = 0;
        podv->y = 0;
        if (bw_game.pod_state == BW_POD_ATTACHED_REAR && (bw_game.frame & 31u) == 0u) {
            fire_pod_shot(px, (int16_t)(py + 18), BW_FIX(3));
        }
    } else if (bw_game.pod_state == BW_POD_LAUNCHED || bw_game.pod_state == BW_POD_DETACHED) {
        if (tile_solid(tile_at_screen((uint8_t)x, (uint8_t)y))) {
            bw_game.pod_state = BW_POD_RETURNING;
            return;
        }
        podv->x = 0;
        podv->y = (int16_t)-BW_FIX(3);
        podp->y += podv->y;
        if ((int16_t)(podp->y >> BW_FP_SHIFT) < 36) {
            bw_game.pod_state = BW_POD_DETACHED;
            podv->y = 0;
            podp->y = BW_FIX(36);
        }
        if ((bw_game.frame & 31u) == 0u) {
            fire_pod_shot((int16_t)(podp->x >> BW_FP_SHIFT), (int16_t)((podp->y >> BW_FP_SHIFT) - 8), (int16_t)-BW_FIX(3));
        }
        if (bw_game.pod_upgrade == BW_POD_CORE_PULSE && (bw_game.frame & 63u) == 0u) {
            spawn_player_shot((int16_t)(podp->x >> BW_FP_SHIFT), (int16_t)(podp->y >> BW_FP_SHIFT), 0, 0, 3u, BW_FLAG_PIERCING, 15u);
        }
    } else if (bw_game.pod_state == BW_POD_RETURNING) {
        if (x < px) podp->x += BW_FIX(3);
        if (x > px) podp->x -= BW_FIX(3);
        if (y < py) podp->y += BW_FIX(3);
        if (y > py) podp->y -= BW_FIX(3);
        if (rect_hit((int16_t)(x - 4), (int16_t)(y - 4), 8u, 8u, (int16_t)(px - 6), (int16_t)(py - 6), 12u, 12u)) {
            bw_game.pod_state = bw_game.pod_mount ? BW_POD_ATTACHED_REAR : BW_POD_ATTACHED_FRONT;
        }
    }
}

static void update_enemy(cecs_entity entity, BWObject *o, BWPosition *p, BWVelocity *v) {
    int16_t x;
    int16_t y;
    BWPosition *pp;
    int16_t speed;
    o->timer++;
    if (o->cooldown) o->cooldown--;
    pp = pos_of(bw_game.player);
    x = (int16_t)(p->x >> BW_FP_SHIFT);
    y = (int16_t)(p->y >> BW_FP_SHIFT);
    if (o->flags & BW_FLAG_MINIBOSS) {
        if (bw_game.stage == 2u && (o->timer & 31u) == 0u) {
            fire_enemy_shot(80, y, 0, difficulty_bullet_speed(), 1u);
        } else if (bw_game.stage == 4u && (o->timer & 95u) == 24u) {
            spawn_enemy(BW_ENEMY_SIGNAL_WASP, 150, 36, 1);
            spawn_enemy(BW_ENEMY_SIGNAL_WASP, 10, 52, -1);
        } else if (bw_game.stage == 5u && o->timer == 32u) {
            spawn_laser_column(x, y, 1u);
            spawn_enemy(BW_ENEMY_RIFT_LARVA, 36, 10, 0);
            spawn_enemy(BW_ENEMY_RIFT_LARVA, 124, 10, 0);
        }
    }
    if (o->subtype == BW_ENEMY_IRON_LEECH || o->subtype == BW_ENEMY_RIFT_LARVA) {
        if (pp != 0) {
            int16_t px = (int16_t)(pp->x >> BW_FP_SHIFT);
            if (px < x) v->x = (int16_t)-BW_FIX(1);
            else if (px > x) v->x = BW_FIX(1);
        }
    }
    if (o->subtype == BW_ENEMY_MUD_CRAWLER && (o->timer & 63u) == 0u) {
        v->x = (int16_t)-v->x;
        fire_enemy_shot(x, y, v->x > 0 ? BW_FIX(2) : (int16_t)-BW_FIX(2), 0, 0u);
    }
    if (o->subtype == BW_ENEMY_SPLIT_GULL && o->timer == 36u) {
        fire_enemy_shot(x, y, 0, BW_FIX(1), 0u);
    }
    if (o->subtype == BW_ENEMY_REEF_TURRET && o->cooldown == 0u) {
        speed = difficulty_bullet_speed();
        if (bw_game.stage == 3u) {
            fire_enemy_shot(x, y, (o->timer & 1u) ? BW_FIX(1) : (int16_t)-BW_FIX(1), speed, 1u);
        } else if (pp != 0) {
            int16_t px = (int16_t)(pp->x >> BW_FP_SHIFT);
            fire_enemy_shot(x, y, (px < x) ? (int16_t)-BW_FIX(1) : (px > x) ? BW_FIX(1) : 0, speed, 0u);
        } else {
            fire_enemy_shot(x, y, 0, speed, 0u);
        }
        o->cooldown = 56u;
    }
    if (o->subtype == BW_ENEMY_CORE_EYE) {
        if (o->cooldown == 18u) spawn_laser_column(x, (int16_t)(y + 14), 0u);
        if (o->cooldown == 0u) {
            spawn_laser_column(x, (int16_t)(y + 14), 1u);
            o->cooldown = 82u;
        }
    }
    if (o->subtype == BW_ENEMY_SHELLBACK && o->cooldown == 0u) {
        fire_enemy_shot(x, y, 0, difficulty_bullet_speed(), 0u);
        o->cooldown = 90u;
    }
    if (o->subtype == BW_ENEMY_GATE_WALKER && o->cooldown == 0u) {
        fire_enemy_shot(x, y, (o->timer & 1u) ? BW_FIX(1) : (int16_t)-BW_FIX(1), difficulty_bullet_speed(), 0u);
        o->cooldown = 44u;
    }
    if (o->subtype == BW_ENEMY_SIGNAL_WASP && o->cooldown == 0u) {
        fire_enemy_shot(x, y, v->x, difficulty_bullet_speed(), 0u);
        o->cooldown = 48u;
    }
    if (o->subtype == BW_ENEMY_CHAIN_MINE && (o->timer > 120u || o->hp <= 0)) {
        fire_enemy_shot(x, y, BW_FIX(1), BW_FIX(1), 1u);
        fire_enemy_shot(x, y, (int16_t)-BW_FIX(1), BW_FIX(1), 1u);
        spawn_explosion(x, y);
        cecs_despawn(&bw_world, entity);
        return;
    }
    move_downscreen_object(p, v);
    x = (int16_t)(p->x >> BW_FP_SHIFT);
    y = (int16_t)(p->y >> BW_FP_SHIFT);
    if (x < 4 || x > 156) v->x = (int16_t)-v->x;
    if (y > 156) {
        cinder_tread_removed(o);
        cecs_despawn(&bw_world, entity);
    }
}

static void update_boss(BWObject *o, BWPosition *p, BWVelocity *v) {
    int16_t x;
    int16_t y;
    uint16_t phase_third;
    o->timer++;
    bw_game.boss_timer++;
    x = (int16_t)(p->x >> BW_FP_SHIFT);
    y = (int16_t)(p->y >> BW_FP_SHIFT);
    if (x < 42 || x > 118) v->x = (int16_t)-v->x;
    p->x += v->x;
    if (y < 34) p->y += BW_FIX(1) / 3;

    phase_third = (uint16_t)(bw_game.boss_max_hp / 3u);
    if (bw_game.boss_hp < phase_third) bw_game.boss_phase = 2u;
    else if (bw_game.boss_hp < (uint16_t)(phase_third * 2u)) bw_game.boss_phase = 1u;

    if (o->state != bw_game.boss_phase) {
        o->state = bw_game.boss_phase;
        if (bw_game.stage == BW_BOSS_CINDER_TREAD && bw_game.boss_phase == 1u) {
            bw_game.boss_guard = 4u;
            spawn_enemy(BW_ENEMY_GATE_WALKER, 40, 12, -1);
            spawn_enemy(BW_ENEMY_GATE_WALKER, 64, 14, -1);
            spawn_enemy(BW_ENEMY_GATE_WALKER, 96, 14, 1);
            spawn_enemy(BW_ENEMY_GATE_WALKER, 120, 12, 1);
        } else if (bw_game.stage == BW_BOSS_STORM_WRAITH && bw_game.boss_phase == 1u) {
            spawn_laser_column(52, y, 0u);
            spawn_laser_column(108, y, 0u);
        } else if (bw_game.stage == BW_BOSS_BLACKWATER_CORE && bw_game.boss_phase == 2u) {
            v->x = BW_FIX(2);
        }
    }

    if (bw_game.stage == BW_BOSS_MIRROR_MANTA && bw_game.boss_phase == 1u) {
        if ((o->timer & 39u) == 0u) {
            fire_enemy_shot(x, y, BW_FIX(2), BW_FIX(1), 0u);
            fire_enemy_shot(x, y, (int16_t)-BW_FIX(2), BW_FIX(1), 0u);
        }
    } else if (bw_game.stage == BW_BOSS_LOCKJAW && bw_game.boss_phase == 2u) {
        BWPosition *pp = pos_of(bw_game.player);
        if (pp != 0 && (int16_t)(pp->y >> BW_FP_SHIFT) > BW_PLAYER_MIN_Y) pp->y -= BW_FIX(1) / 2;
    } else if (bw_game.stage == BW_BOSS_CINDER_TREAD) {
        if (bw_game.boss_phase == 2u) {
            if ((o->timer & 63u) == 48u) spawn_laser_column(x, (int16_t)(y + 14), 0u);
            else if ((o->timer & 63u) == 0u) spawn_laser_column(x, (int16_t)(y + 14), 1u);
        }
        if ((o->timer & 47u) == 0u) fire_enemy_shot(x, (int16_t)(y + 12), 0, difficulty_bullet_speed(), 1u);
    } else if (bw_game.stage == BW_BOSS_STORM_WRAITH) {
        if (bw_game.boss_phase == 2u) {
            if ((o->timer & 63u) == 48u) spawn_laser_column((o->timer & 64u) ? 52 : 108, (int16_t)(y + 14), 0u);
            else if ((o->timer & 63u) == 0u) spawn_laser_column((o->timer & 64u) ? 52 : 108, (int16_t)(y + 14), 1u);
        } else if ((o->timer & 31u) == 0u) {
            fire_enemy_shot(x, (int16_t)(y + 10), (o->timer & 64u) ? BW_FIX(1) : (int16_t)-BW_FIX(1), difficulty_bullet_speed(), 0u);
        }
    } else if (bw_game.stage == BW_BOSS_BLACKWATER_CORE) {
        if (bw_game.boss_phase == 0u) {
            if ((o->timer & 47u) == 0u) {
                fire_enemy_shot((int16_t)(x - 18), (int16_t)(y + 10), 0, difficulty_bullet_speed(), 0u);
                fire_enemy_shot((int16_t)(x + 18), (int16_t)(y + 10), 0, difficulty_bullet_speed(), 0u);
                spawn_laser_column(x, y, 1u);
            }
            if (o->timer == 32u) spawn_enemy(BW_ENEMY_RIFT_LARVA, 80, 10, 0);
        } else if (bw_game.boss_phase == 1u) {
            if ((o->timer & 63u) == 48u) spawn_laser_column(x, (int16_t)(y + 14), 0u);
            else if ((o->timer & 63u) == 0u) spawn_laser_column(x, (int16_t)(y + 14), 2u);
            else if ((o->timer & 63u) == 16u) {
                fire_enemy_shot(x, y, (int16_t)-BW_FIX(1), difficulty_bullet_speed(), 0u);
                fire_enemy_shot(x, y, BW_FIX(1), difficulty_bullet_speed(), 0u);
            }
            if ((o->timer & 31u) == 0u) {
                BWPosition *pp = pos_of(bw_game.player);
                fire_enemy_shot(x, y, ((int16_t)(pp->x >> BW_FP_SHIFT) < x) ? (int16_t)-BW_FIX(1) : BW_FIX(1), difficulty_bullet_speed(), 1u);
            }
        } else if (bw_game.boss_phase == 2u) {
            if (bw_game.scroll_y < BW_STAGE_SCROLL_START) bw_game.scroll_y++;
            if ((o->timer & 23u) == 0u) fire_enemy_shot(x, y, 0, difficulty_bullet_speed(), 0u);
        }
    } else if ((o->timer & (bw_game.boss_phase ? 31u : 55u)) == 0u) {
        if (bw_game.stage == BW_BOSS_LOCKJAW) spawn_laser_column(x, (int16_t)(y + 14), 1u);
        if (bw_game.boss_phase == 1u) x = (int16_t)(x + ((o->timer & 32u) ? -18 : 18));
        fire_enemy_shot(x, (int16_t)(y + 10), bw_game.boss_phase == 1u ? ((o->timer & 32u) ? BW_FIX(1) : (int16_t)-BW_FIX(1)) : 0, difficulty_bullet_speed(), (uint8_t)(bw_game.boss_phase == 2u));
    }

    if (bw_game.boss_hp == 0u) {
        bw_game.boss_defeated = 1u;
        bw_game.clear_timer = 90u;
        bw_game.score += 10000u;
        bw_game.score += (uint32_t)bw_game.lives * 5000u;
        bw_game.score += boss_time_bonus();
        if (bw_game.shield) bw_game.score += 3000u;
        if (bw_game.medals & (uint8_t)(1u << bw_game.stage)) bw_game.score += 5000u;
        spawn_explosion(x, y);
        cecs_despawn(&bw_world, bw_game.boss);
    }
}

static void update_objects(void) {
    cecs_query query;
    cecs_query_init(&query, &bw_world);
    cecs_query_require(&query, BWObject_component_id);
    cecs_query_require(&query, BWPosition_component_id);
    cecs_query_require(&query, BWVelocity_component_id);
    while (cecs_query_next(&query)) {
        BWObject *o = CECS_QUERY_GET(&query, BWObject);
        BWPosition *p = CECS_QUERY_GET(&query, BWPosition);
        BWVelocity *v = CECS_QUERY_GET(&query, BWVelocity);
        int16_t y;
        if (o == 0 || p == 0 || v == 0) continue;
        if (o->type == BW_OBJ_PLAYER || o->type == BW_OBJ_POD) continue;
        if (o->type == BW_OBJ_ENEMY) {
            update_enemy(query.entity, o, p, v);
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
                    spawn_player_shot((int16_t)((p->x >> BW_FP_SHIFT) + 16), (int16_t)(p->y >> BW_FP_SHIFT), BW_FIX(1), 0, o->hp, BW_FLAG_PIERCING, 14u);
                    spawn_player_shot((int16_t)(p->x >> BW_FP_SHIFT), (int16_t)(p->y >> BW_FP_SHIFT), (int16_t)-BW_FIX(1), 0, o->hp, BW_FLAG_PIERCING, 14u);
                    if (o->flags & BW_FLAG_PIERCING) {
                        spawn_player_shot((int16_t)((p->x >> BW_FP_SHIFT) + 8), (int16_t)((p->y >> BW_FP_SHIFT) - 8), 0, (int16_t)-BW_FIX(1), o->hp, BW_FLAG_PIERCING, 14u);
                        spawn_player_shot((int16_t)((p->x >> BW_FP_SHIFT) + 8), (int16_t)((p->y >> BW_FP_SHIFT) + 8), 0, BW_FIX(1), o->hp, BW_FLAG_PIERCING, 14u);
                    }
                    cecs_despawn(&bw_world, query.entity);
                    continue;
                }
            } else {
                if (o->type == BW_OBJ_ENEMY_SHOT || o->type == BW_OBJ_PICKUP) {
                    move_downscreen_object(p, v);
                    if (o->type == BW_OBJ_PICKUP) {
                        if (p->x < BW_FIX(8) || p->x > BW_FIX(152)) v->x = (int16_t)-v->x;
                    }
                } else {
                    p->x += v->x;
                    p->y += v->y;
                }
            }
            y = (int16_t)(p->y >> BW_FP_SHIFT);
            if (o->type == BW_OBJ_PLAYER_SHOT && o->timer) o->timer--;
            if (y < -16 || y > 160 || (o->type == BW_OBJ_PLAYER_SHOT && o->timer == 0u)) {
                cecs_despawn(&bw_world, query.entity);
            }
        } else if (o->type == BW_OBJ_EXPLOSION) {
            if (o->timer) o->timer--;
            if (o->timer == 0u) cecs_despawn(&bw_world, query.entity);
        } else if (o->type == BW_OBJ_HAZARD) {
            if (o->timer) o->timer--;
            if (o->timer == 0u) cecs_despawn(&bw_world, query.entity);
        }
    }
}

static void pod_absorb_or_damage(void) {
    cecs_query shots;
    int16_t px;
    int16_t py;
    uint8_t pw;
    uint8_t ph;
    if (!entity_rect(bw_game.pod, &px, &py, &pw, &ph)) return;
    cecs_query_init(&shots, &bw_world);
    cecs_query_require(&shots, BWObject_component_id);
    cecs_query_require(&shots, BWPosition_component_id);
    cecs_query_require(&shots, BWCollider_component_id);
    while (cecs_query_next(&shots)) {
        BWObject *o = CECS_QUERY_GET(&shots, BWObject);
        int16_t sx;
        int16_t sy;
        uint8_t sw;
        uint8_t sh;
        if (o == 0) continue;
        if (!entity_rect(shots.entity, &sx, &sy, &sw, &sh)) continue;
        if (!rect_hit(px, py, pw, ph, sx, sy, sw, sh)) continue;
        if (o->type == BW_OBJ_ENEMY_SHOT &&
            (((o->flags & BW_FLAG_BLOCKABLE) && !(o->flags & BW_FLAG_HEAVY)) ||
             (bw_game.pod_upgrade == BW_POD_CORE_GUARD && (o->flags & BW_FLAG_HEAVY)))) {
            cecs_despawn(&bw_world, shots.entity);
            set_sfx(BW_SFX_ENEMY_HIT);
        } else if (o->type == BW_OBJ_ENEMY || o->type == BW_OBJ_BOSS_PART) {
            damage_entity(shots.entity, (int16_t)((bw_game.pod_upgrade == BW_POD_CORE_SPIKE || bw_game.boss_phase == 2u) ? 3 : 1));
            if (bw_game.pod_state == BW_POD_LAUNCHED &&
                (o->type == BW_OBJ_BOSS_PART || o->subtype == BW_ENEMY_SHELLBACK || o->subtype == BW_ENEMY_GATE_WALKER)) {
                bw_game.pod_state = BW_POD_RETURNING;
            }
        }
    }
}

static void resolve_collisions(void) {
    cecs_query shots;
    int16_t px;
    int16_t py;
    uint8_t pw;
    uint8_t ph;

    if (entity_rect(bw_game.player, &px, &py, &pw, &ph) && !bw_game.player_dead) {
        cecs_query enemies;
        cecs_query_init(&enemies, &bw_world);
        cecs_query_require(&enemies, BWObject_component_id);
        cecs_query_require(&enemies, BWPosition_component_id);
        cecs_query_require(&enemies, BWCollider_component_id);
        while (cecs_query_next(&enemies)) {
            BWObject *o = CECS_QUERY_GET(&enemies, BWObject);
            int16_t ex;
            int16_t ey;
            uint8_t ew;
            uint8_t eh;
            if (o == 0) continue;
            if (o->type != BW_OBJ_ENEMY && o->type != BW_OBJ_ENEMY_SHOT && o->type != BW_OBJ_BOSS_PART && o->type != BW_OBJ_PICKUP && o->type != BW_OBJ_HAZARD) continue;
            if (o->type == BW_OBJ_HAZARD && o->subtype != BW_HAZARD_ACTIVE) continue;
            if (!entity_rect(enemies.entity, &ex, &ey, &ew, &eh)) continue;
            if (!rect_hit(px, py, pw, ph, ex, ey, ew, eh)) continue;
            if (o->type == BW_OBJ_PICKUP) {
                collect_pickup(o->subtype);
                cecs_despawn(&bw_world, enemies.entity);
            } else {
                if (o->type == BW_OBJ_ENEMY_SHOT) cecs_despawn(&bw_world, enemies.entity);
                player_hit();
            }
        }
    }

    cecs_query_init(&shots, &bw_world);
    cecs_query_require(&shots, BWObject_component_id);
    cecs_query_require(&shots, BWPosition_component_id);
    cecs_query_require(&shots, BWCollider_component_id);
    while (cecs_query_next(&shots)) {
        BWObject *shot = CECS_QUERY_GET(&shots, BWObject);
        int16_t sx;
        int16_t sy;
        uint8_t sw;
        uint8_t sh;
        cecs_query targets;
        if (shot == 0 || shot->type != BW_OBJ_PLAYER_SHOT) continue;
        if (!entity_rect(shots.entity, &sx, &sy, &sw, &sh)) continue;
        if (shot_open_terrain(sx, sy, sw, sh)) {
            if (!(shot->flags & BW_FLAG_PIERCING)) cecs_despawn(&bw_world, shots.entity);
            continue;
        }
        cecs_query_init(&targets, &bw_world);
        cecs_query_require(&targets, BWObject_component_id);
        cecs_query_require(&targets, BWPosition_component_id);
        cecs_query_require(&targets, BWCollider_component_id);
        while (cecs_query_next(&targets)) {
            BWObject *target = CECS_QUERY_GET(&targets, BWObject);
            int16_t tx;
            int16_t ty;
            uint8_t tw;
            uint8_t th;
            if (target == 0) continue;
            if (target->type != BW_OBJ_ENEMY && target->type != BW_OBJ_BOSS_PART) continue;
            if (!entity_rect(targets.entity, &tx, &ty, &tw, &th)) continue;
            if (!rect_hit(sx, sy, sw, sh, tx, ty, tw, th)) continue;
            if (target->type == BW_OBJ_ENEMY &&
                target->subtype == BW_ENEMY_SHELLBACK &&
                (int16_t)(sy + (int16_t)(sh >> 1u)) >= (int16_t)(ty + (int16_t)(th >> 1u))) {
                if (bw_game.stage == 5u && shot->hp <= 1) fire_enemy_shot(sx, sy, 0, difficulty_bullet_speed(), 0u);
                set_sfx(BW_SFX_ENEMY_HIT);
                cecs_despawn(&bw_world, shots.entity);
                break;
            }
            if (target->type == BW_OBJ_BOSS_PART &&
                bw_game.stage == BW_BOSS_MIRROR_MANTA &&
                bw_game.boss_phase == 1u &&
                shot->subtype != BW_WEAPON_DRILL) {
                fire_enemy_shot(sx, sy, 0, difficulty_bullet_speed(), 0u);
                cecs_despawn(&bw_world, shots.entity);
                break;
            }
            damage_entity(targets.entity, shot->hp);
            if (shot->flags & BW_FLAG_LASER) {
                shot->flags = 0u;
                spawn_player_shot((int16_t)(tx + 16), (int16_t)(ty + 4), 0, 0, 1u, BW_FLAG_PIERCING, 15u);
            }
            if (!(shot->flags & BW_FLAG_PIERCING)) cecs_despawn(&bw_world, shots.entity);
            break;
        }
    }
    pod_absorb_or_damage();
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
                    bw_game.scene = BW_SCENE_ENDING;
                } else {
                    bw_game.boss_trial_stage++;
                    start_boss_trial_stage(bw_game.boss_trial_stage);
                }
            } else if (bw_game.stage + 1u >= BW_STAGE_COUNT) {
                bw_game.highest_stage = BW_STAGE_COUNT - 1u;
                bw_game.boss_trial_unlocked = 1u;
                bw_game.sound_test_unlocked = 1u;
                bw_game.scene = BW_SCENE_ENDING;
            } else {
                if (bw_game.highest_stage < bw_game.stage + 1u) bw_game.highest_stage = (uint8_t)(bw_game.stage + 1u);
                if (bw_game.highest_stage >= 2u) bw_game.practice_unlocked = 1u;
                bw_make_password(bw_game.password);
                bw_game.password_mode = 0u;
                bw_game.password_cursor = 5u;
                bw_game.password_error_timer = 0u;
                if (bw_game.difficulty == BW_DIFFICULTY_CADET ||
                    (bw_game.difficulty == BW_DIFFICULTY_PILOT && ((bw_game.stage & 1u) == 1u))) {
                    bw_game.scene = BW_SCENE_PASSWORD;
                } else {
                    bw_game.scene = BW_SCENE_STAGE_CLEAR;
                    bw_game.clear_timer = 70u;
                }
            }
        }
        return;
    }

    if (!bw_game.boss_spawned) {
        if (bw_game.stage_timer >= BW_MID_STAGE_CHECKPOINT && bw_game.checkpoint < 1u) bw_game.checkpoint = 1u;
        if (!bw_game.midboss_spawned && bw_game.stage_timer >= BW_MID_STAGE_CHECKPOINT) {
            spawn_midboss();
            bw_game.midboss_spawned = 1u;
        }
        if (bw_game.stage_timer >= bw_game.next_wave) {
            wave = (uint8_t)(bw_game.next_wave / 95u);
            stage_wave(bw_game.stage, wave);
            bw_game.next_wave = (uint16_t)(bw_game.next_wave + 95u);
        }
        if (bw_game.stage_timer >= (uint16_t)(BW_NORMAL_STAGE_END - BW_BOSS_WARNING_FRAMES) && bw_game.last_sfx != BW_SFX_WARNING) {
            set_sfx(BW_SFX_WARNING);
        }
        if (bw_game.stage_timer >= BW_NORMAL_STAGE_END) spawn_boss();
    }
}

static void update_play(uint8_t mask) {
    bw_game.frame++;
    bw_game.stage_timer++;
    if (edge_pressed(mask, 0x40u)) {
        bw_game.scene = BW_SCENE_PAUSE;
        return;
    }
    if (bw_game.invuln_timer) bw_game.invuln_timer--;
    if (bw_game.respawn_timer) {
        bw_game.respawn_timer--;
        if (bw_game.respawn_timer == 0u && bw_game.lives) respawn_player();
    }
    if (bw_game.chain_timer) {
        bw_game.chain_timer--;
        if (bw_game.chain_timer == 0u) bw_game.chain_count = 0u;
    }
    if (!bw_game.boss_spawned && bw_game.stage_timer < (uint16_t)(BW_NORMAL_STAGE_END - BW_BOSS_WARNING_FRAMES)) advance_stage_scroll();
    if (bw_game.stage == 4u && ((bw_game.stage_timer & 127u) == 96u)) {
        if (bw_game.pod_state == BW_POD_DETACHED || bw_game.pod_state == BW_POD_LAUNCHED) bw_game.pod_disabled_timer = 60u;
    }
    update_player(mask);
    update_pod();
    update_objects();
    resolve_collisions();
    update_stage_flow();
}

static void init_stage_common(uint8_t stage) {
    register_world();
    bw_game.stage = stage;
    bw_game.selected_stage = stage;
    bw_game.scene = BW_SCENE_STAGE_INTRO;
    bw_game.intro_timer = 80u;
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
    bw_game.medal_spawned = 0u;
    bw_game.midboss_spawned = 0u;
    terrain_open_count = 0u;
    bw_game.terrain_version++;
    bw_game.charge_frames = 0u;
    bw_game.charge_pinged = 0u;
    bw_game.fire_cooldown = 0u;
    bw_game.invuln_timer = 120u;
    bw_game.player_dead = 0u;
    bw_game.respawn_timer = 0u;
    bw_game.chain_count = 0u;
    bw_game.chain_timer = 0u;
    bw_game.pod_state = bw_game.pod_mount ? BW_POD_ATTACHED_REAR : BW_POD_ATTACHED_FRONT;
    bw_game.pod_disabled_timer = 0u;
    bw_game.player = spawn_object(BW_OBJ_PLAYER, 0u, 80, 122, 0, 0, 1, 1u, 8u, 8u);
    bw_game.pod = spawn_object(BW_OBJ_POD, 0u, 80, 110, 0, 0, 3, 8u, 8u, 8u);
    bw_game.boss = cecs_entity_null();
}

void bw_init(void) BW_BANKED {
    memset(&bw_game, 0, sizeof(bw_game));
    register_world();
    bw_game.scene = BW_SCENE_TITLE;
    bw_game.difficulty = BW_DIFFICULTY_PILOT;
    bw_game.weapon = BW_WEAPON_NEEDLE;
    bw_game.weapon_power = 1u;
    bw_game.highest_stage = 0u;
    bw_game.lives = difficulty_lives(bw_game.difficulty);
    bw_game.continues_left = difficulty_continues(bw_game.difficulty);
}

void bw_start_main(uint8_t difficulty) BW_BANKED {
    bw_game.run_mode = BW_MODE_MAIN_MISSION;
    bw_game.difficulty = difficulty;
    bw_game.lives = difficulty_lives(difficulty);
    bw_game.continues_left = difficulty_continues(difficulty);
    bw_game.weapon = BW_WEAPON_NEEDLE;
    bw_game.weapon_power = 1u;
    bw_game.speed_level = 1u;
    bw_game.shield = 0u;
    bw_game.pod_mount = 0u;
    bw_game.pod_upgrade = BW_POD_CORE_NONE;
    bw_game.score = 0u;
    bw_game.medals = 0u;
    bw_start_stage(0u);
}

void bw_start_practice(uint8_t stage) BW_BANKED {
    if (stage >= BW_STAGE_COUNT) stage = 0u;
    bw_game.run_mode = BW_MODE_PRACTICE;
    bw_game.lives = 3u;
    bw_game.continues_left = 0u;
    bw_game.weapon = BW_WEAPON_NEEDLE;
    bw_game.weapon_power = 1u;
    bw_game.speed_level = 1u;
    bw_game.shield = 0u;
    bw_game.pod_upgrade = BW_POD_CORE_NONE;
    bw_start_stage(stage);
}

void bw_start_boss_trial(uint8_t difficulty) BW_BANKED {
    bw_game.run_mode = BW_MODE_BOSS_TRIAL;
    bw_game.difficulty = difficulty;
    bw_game.lives = difficulty_lives(difficulty);
    bw_game.continues_left = 0u;
    bw_game.weapon = BW_WEAPON_NEEDLE;
    bw_game.weapon_power = 2u;
    bw_game.speed_level = 1u;
    bw_game.boss_trial_stage = 0u;
    start_boss_trial_stage(0u);
}

void bw_start_stage(uint8_t stage) BW_BANKED {
    if (stage >= BW_STAGE_COUNT) stage = 0u;
    init_stage_common(stage);
}

static void start_boss_trial_stage(uint8_t stage) {
    bw_start_stage(stage);
    bw_game.stage_timer = (uint16_t)(BW_NORMAL_STAGE_END - 1u);
    bw_game.scroll_y = scroll_for_stage_timer(BW_NORMAL_STAGE_END - 1u);
    bw_game.next_wave = next_wave_after_timer(BW_NORMAL_STAGE_END);
    bw_game.midboss_spawned = 1u;
}

static void bw_continue_stage(void) {
    uint8_t resume_stage;
    uint8_t resume_checkpoint;
    resume_stage = bw_game.stage;
    resume_checkpoint = bw_game.checkpoint;
    bw_start_stage(resume_stage);
    if (bw_game.difficulty == BW_DIFFICULTY_ACE || resume_checkpoint == 0u) return;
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
}

static uint8_t highest_selectable_stage(void) {
    return (bw_game.highest_stage < BW_STAGE_COUNT) ? bw_game.highest_stage : (uint8_t)(BW_STAGE_COUNT - 1u);
}

static void enter_password_scene(uint8_t entry_mode) {
    bw_game.scene = BW_SCENE_PASSWORD;
    bw_game.password_mode = entry_mode;
    bw_game.password_cursor = 5u;
    bw_game.password_error_timer = 0u;
    bw_make_password(bw_game.password);
}

static void enter_practice_select(void) {
    bw_game.selected_stage = highest_selectable_stage();
    bw_game.scene = BW_SCENE_STAGE_SELECT;
}

static void update_title(uint8_t mask) {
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
        if (bw_game.title_choice == 0u) bw_start_main(bw_game.difficulty);
        else if (practice && bw_game.title_choice == 1u) enter_practice_select();
        else if (bw_game.title_choice == password_index) enter_password_scene(1u);
        else if (bw_game.boss_trial_unlocked && bw_game.title_choice == boss_index) {
            bw_start_boss_trial(bw_game.difficulty);
        } else {
            bw_game.scene = BW_SCENE_OPTIONS;
            bw_game.option_choice = 0u;
        }
    }
}

static void update_options(uint8_t mask) {
    if (edge_pressed(mask, 0x01u) && bw_game.option_choice) bw_game.option_choice--;
    if (edge_pressed(mask, 0x02u) && bw_game.option_choice < 2u) bw_game.option_choice++;
    if (edge_pressed(mask, 0x04u) || edge_pressed(mask, 0x08u) || edge_pressed(mask, 0x10u) || edge_pressed(mask, 0x20u)) {
        if (bw_game.option_choice == 0u) bw_game.difficulty = (uint8_t)((bw_game.difficulty + 1u) % 3u);
        else if (bw_game.option_choice == 1u) bw_game.button_layout ^= 1u;
        else if (bw_game.sound_test_unlocked) bw_game.last_sfx = BW_SFX_PLAYER_SHOT;
    }
    if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x80u)) bw_game.scene = BW_SCENE_TITLE;
}

static void update_stage_select(uint8_t mask) {
    uint8_t max_stage;
    max_stage = highest_selectable_stage();
    if (bw_game.selected_stage > max_stage) bw_game.selected_stage = max_stage;
    if (edge_pressed(mask, 0x04u) || edge_pressed(mask, 0x01u)) {
        bw_game.selected_stage = bw_game.selected_stage ? (uint8_t)(bw_game.selected_stage - 1u) : max_stage;
    }
    if (edge_pressed(mask, 0x08u) || edge_pressed(mask, 0x02u)) {
        bw_game.selected_stage = (bw_game.selected_stage < max_stage) ? (uint8_t)(bw_game.selected_stage + 1u) : 0u;
    }
    if (edge_pressed(mask, 0x80u)) {
        bw_game.scene = BW_SCENE_TITLE;
        return;
    }
    if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x10u) || edge_pressed(mask, 0x20u)) {
        bw_start_practice(bw_game.selected_stage);
    }
}

static void update_game_over(uint8_t mask) {
    if (edge_pressed(mask, 0x04u) || edge_pressed(mask, 0x08u)) bw_game.title_choice ^= 1u;
    if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x10u) || edge_pressed(mask, 0x20u)) {
        if (bw_game.title_choice == 0u && bw_game.continues_left) {
            bw_game.continues_left--;
            bw_game.lives = difficulty_lives(bw_game.difficulty);
            bw_continue_stage();
        } else {
            bw_game.scene = BW_SCENE_TITLE;
        }
    }
}

static void update_password(uint8_t mask) {
    if (bw_game.password_error_timer) bw_game.password_error_timer--;

    if (!bw_game.password_mode) {
        if (edge_pressed(mask, 0x80u)) {
            bw_game.scene = BW_SCENE_TITLE;
            return;
        }
        if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x10u) || edge_pressed(mask, 0x20u)) {
            if (bw_game.stage + 1u < BW_STAGE_COUNT && bw_game.boss_defeated) bw_start_stage((uint8_t)(bw_game.stage + 1u));
            else bw_game.scene = BW_SCENE_TITLE;
        }
        return;
    }

    if (edge_pressed(mask, 0x80u)) {
        bw_game.scene = BW_SCENE_TITLE;
        return;
    }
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
    if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x10u) || edge_pressed(mask, 0x20u)) {
        if (bw_load_password(bw_game.password)) {
            bw_game.run_mode = BW_MODE_MAIN_MISSION;
            bw_game.score = 0u;
            bw_game.password_mode = 0u;
            bw_start_stage(bw_game.highest_stage);
        } else {
            bw_game.password_error_timer = 60u;
            set_sfx(BW_SFX_WARNING);
        }
    }
}

void bw_update(const BWInput *input) BW_BANKED {
    uint8_t mask;
    mask = input_mask(input);
    bw_game.last_sfx = BW_SFX_NONE;
    if (bw_game.scene == BW_SCENE_TITLE) update_title(mask);
    else if (bw_game.scene == BW_SCENE_OPTIONS) update_options(mask);
    else if (bw_game.scene == BW_SCENE_STAGE_SELECT) update_stage_select(mask);
    else if (bw_game.scene == BW_SCENE_STAGE_INTRO) {
        if (bw_game.intro_timer) bw_game.intro_timer--;
        if (bw_game.intro_timer == 0u || edge_pressed(mask, 0x40u)) bw_game.scene = BW_SCENE_PLAY;
    } else if (bw_game.scene == BW_SCENE_PLAY) update_play(mask);
    else if (bw_game.scene == BW_SCENE_PAUSE) {
        if (edge_pressed(mask, 0x40u)) bw_game.scene = BW_SCENE_PLAY;
        if ((mask & 0xc0u) == 0xc0u) bw_game.scene = BW_SCENE_TITLE;
    } else if (bw_game.scene == BW_SCENE_STAGE_CLEAR) {
        if (bw_game.clear_timer) bw_game.clear_timer--;
        if (bw_game.clear_timer == 0u || edge_pressed(mask, 0x40u)) bw_start_stage((uint8_t)(bw_game.stage + 1u));
    } else if (bw_game.scene == BW_SCENE_PASSWORD) update_password(mask);
    else if (bw_game.scene == BW_SCENE_GAME_OVER) update_game_over(mask);
    else if (bw_game.scene == BW_SCENE_ENDING) {
        if (edge_pressed(mask, 0x40u) || edge_pressed(mask, 0x10u) || edge_pressed(mask, 0x20u)) bw_game.scene = BW_SCENE_TITLE;
    }
    bw_game.last_input_mask = mask;
}

#ifndef __SDCC
uint8_t bw_live_objects(void) BW_BANKED {
    return (uint8_t)bw_world.live_count;
}

static uint8_t count_objects_matching(uint8_t type, uint8_t subtype, uint8_t match_subtype) {
    cecs_query query;
    uint8_t count;
    count = 0u;
    cecs_query_init(&query, &bw_world);
    cecs_query_require(&query, BWObject_component_id);
    while (cecs_query_next(&query)) {
        BWObject *o = CECS_QUERY_GET(&query, BWObject);
        if (o != 0 && o->type == type && (!match_subtype || o->subtype == subtype)) count++;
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
    if (x < -8 || x > 168 || y < -16 || y > 160) return;
    out[*count].tile = tile;
    out[*count].x = (uint8_t)x;
    out[*count].y = (uint8_t)y;
    out[*count].flags = flags;
    (*count)++;
}

static uint8_t explosion_render_tile(uint16_t timer) {
    if (timer > 13u) return 22u;
    if (timer > 8u) return 19u;
    if (timer > 4u) return 18u;
    return 16u;
}

static uint8_t pod_render_tile(void) {
    if (bw_game.pod_state == BW_POD_DISABLED) return 16u;
    if (bw_game.pod_state == BW_POD_LAUNCHED ||
        bw_game.pod_state == BW_POD_DETACHED ||
        bw_game.pod_state == BW_POD_RETURNING) {
        return (bw_game.frame & 8u) ? 7u : 8u;
    }
    if (bw_game.pod_upgrade != BW_POD_CORE_NONE) return 21u;
    return 8u;
}

uint8_t bw_collect_sprites(BWSpriteEntry *out, uint8_t max_count) BW_BANKED {
    cecs_query query;
    uint8_t count;
    count = 0u;
    if (out == 0 || max_count == 0u) return 0u;
    cecs_query_init(&query, &bw_world);
    cecs_query_require(&query, BWObject_component_id);
    cecs_query_require(&query, BWPosition_component_id);
    cecs_query_require(&query, BWRender_component_id);
    while (cecs_query_next(&query)) {
        BWObject *o = CECS_QUERY_GET(&query, BWObject);
        BWPosition *p = CECS_QUERY_GET(&query, BWPosition);
        BWRender *r = CECS_QUERY_GET(&query, BWRender);
        int16_t x;
        int16_t y;
        if (o == 0 || p == 0 || r == 0) continue;
        if (o->type == BW_OBJ_PLAYER && bw_game.player_dead) continue;
        if (o->type == BW_OBJ_PLAYER && bw_game.invuln_timer && (bw_game.invuln_timer & 4u)) continue;
        x = (int16_t)((p->x >> BW_FP_SHIFT) - 4);
        y = (int16_t)((p->y >> BW_FP_SHIFT) - 4);
        if (o->type == BW_OBJ_PLAYER) {
            x = (int16_t)(fix_to_render_px(p->x) - 4);
            y = (int16_t)(fix_to_render_px(p->y) - 4);
            add_sprite_entry(out, &count, max_count, (bw_game.shield && !(bw_game.frame & 8u)) ? 21u : 1u, x, y, 0u);
            add_sprite_entry(out, &count, max_count, 2u, (int16_t)(x + 8), y, 0u);
            add_sprite_entry(out, &count, max_count, 3u, x, (int16_t)(y + 8), 0u);
            add_sprite_entry(out, &count, max_count, 4u, (int16_t)(x + 8), (int16_t)(y + 8), 0u);
            if (bw_game.frame & 4u) add_sprite_entry(out, &count, max_count, 5u, (int16_t)(x + 4), (int16_t)(y + 11), 0u);
        } else if (o->type == BW_OBJ_POD) {
            add_sprite_entry(out, &count, max_count, pod_render_tile(), x, y, r->flags);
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
            add_sprite_entry(out, &count, max_count, r->tile, x, y, r->flags);
        }
    }
    if (bw_game.charge_frames >= 20u && count < max_count &&
        (bw_game.charge_frames < BW_CHARGE_FULL || !(bw_game.frame & 8u))) {
        BWPosition *p = pos_of(bw_game.player);
        if (p != 0) {
            uint8_t tile = (bw_game.charge_frames >= BW_CHARGE_FULL) ? 17u : 16u;
            add_sprite_entry(out, &count, max_count, tile, (int16_t)(fix_to_render_px(p->x) + 9), (int16_t)(fix_to_render_px(p->y) - 2), 0u);
        }
    }
    return count;
}

static void build_bg_rows(uint8_t *out, uint8_t rows) {
    uint8_t x;
    uint8_t y;
    uint16_t row;
    if (out == 0) return;
    for (y = 0u; y < rows; y++) {
        for (x = 0u; x < BW_SCREEN_TILES_W; x++) {
            if (y < BW_HUD_TILES_H) out[(uint16_t)y * BW_SCREEN_TILES_W + x] = BW_TILE_UI_DARK;
            else {
                row = (uint16_t)((bw_game.scroll_y >> 3) + (uint16_t)(y - BW_HUD_TILES_H));
                out[(uint16_t)y * BW_SCREEN_TILES_W + x] = stage_tile_at(bw_game.stage, x, row);
            }
        }
    }
    if (bw_game.boss_spawned && !bw_game.boss_defeated) {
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
    if (out_20_chars == 0) return;
    memset(out_20_chars, ' ', 20u);
    out_20_chars[0] = 'L';
    out_20_chars[1] = 'X';
    out_20_chars[2] = (char)('0' + bw_game.lives);
    out_20_chars[4] = 'P';
    out_20_chars[5] = (char)('0' + bw_game.weapon_power);
    out_20_chars[7] = 'S';
    out_20_chars[8] = 'P';
    out_20_chars[9] = 'D';
    out_20_chars[10] = (char)('0' + bw_game.speed_level);
    bw_format_score_6(&out_20_chars[14], bw_game.score);
}

uint8_t bw_boss_health_segments(void) BW_BANKED {
    if (!bw_game.boss_spawned || bw_game.boss_defeated || bw_game.boss_max_hp == 0u) return 0u;
    return (uint8_t)((bw_game.boss_hp * 8u + bw_game.boss_max_hp - 1u) / bw_game.boss_max_hp);
}

#ifndef __SDCC
uint8_t bw_current_music_track(void) BW_BANKED {
    if (bw_game.scene == BW_SCENE_TITLE || bw_game.scene == BW_SCENE_OPTIONS ||
        bw_game.scene == BW_SCENE_PASSWORD || bw_game.scene == BW_SCENE_STAGE_SELECT) return 1u;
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

const char *bw_pod_upgrade_name(uint8_t upgrade) BW_BANKED {
    return upgrade <= BW_POD_CORE_CHAIN ? pod_upgrade_names[upgrade] : "";
}
#endif
