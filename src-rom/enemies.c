#include <stdint.h>

#include "game-logic.h"
#include "game-logic-internal.h"

static void update_miniboss_flag(BWObject *o, int16_t x, int16_t y) {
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

static void update_iron_leech(BWObject *o, BWVelocity *v, int16_t x, int16_t y) {
    BWPosition *pp;
    (void)o; (void)y;
    pp = pos_of(bw_game.player);
    if (pp != 0) {
        int16_t px = (int16_t)(pp->x >> BW_FP_SHIFT);
        if (px < x) v->x = (int16_t)-BW_FIX(1);
        else if (px > x) v->x = BW_FIX(1);
    }
}

static void update_rift_larva(BWObject *o, BWVelocity *v, int16_t x, int16_t y) {
    update_iron_leech(o, v, x, y);
}

static void update_mud_crawler(BWObject *o, BWVelocity *v, int16_t x, int16_t y) {
    if ((o->timer & 63u) == 0u) {
        v->x = (int16_t)-v->x;
        fire_enemy_shot(x, y, v->x > 0 ? BW_FIX(2) : (int16_t)-BW_FIX(2), 0, 0u);
    }
}

static void update_split_gull(BWObject *o, BWVelocity *v, int16_t x, int16_t y) {
    (void)v;
    if (o->timer == 36u) fire_enemy_shot(x, y, 0, BW_FIX(1), 0u);
}

static void update_reef_turret(BWObject *o, BWVelocity *v, int16_t x, int16_t y) {
    int16_t speed;
    BWPosition *pp;
    (void)v;
    if (o->cooldown != 0u) return;
    speed = difficulty_bullet_speed();
    if (bw_game.stage == 3u) {
        fire_enemy_shot(x, y, (o->timer & 1u) ? BW_FIX(1) : (int16_t)-BW_FIX(1), speed, 1u);
    } else {
        pp = pos_of(bw_game.player);
        if (pp != 0) {
            int16_t px = (int16_t)(pp->x >> BW_FP_SHIFT);
            fire_enemy_shot(x, y, (px < x) ? (int16_t)-BW_FIX(1) : (px > x) ? BW_FIX(1) : 0, speed, 0u);
        } else {
            fire_enemy_shot(x, y, 0, speed, 0u);
        }
    }
    o->cooldown = 56u;
}

static void update_core_eye(BWObject *o, BWVelocity *v, int16_t x, int16_t y) {
    (void)v;
    if (o->cooldown == 18u) spawn_laser_column(x, (int16_t)(y + 14), 0u);
    if (o->cooldown == 0u) {
        spawn_laser_column(x, (int16_t)(y + 14), 1u);
        o->cooldown = 82u;
    }
}

static void update_shellback(BWObject *o, BWVelocity *v, int16_t x, int16_t y) {
    (void)v;
    if (o->cooldown != 0u) return;
    fire_enemy_shot(x, y, 0, difficulty_bullet_speed(), 0u);
    o->cooldown = 90u;
}

static void update_gate_walker(BWObject *o, BWVelocity *v, int16_t x, int16_t y) {
    (void)v;
    if (o->cooldown != 0u) return;
    fire_enemy_shot(x, y, (o->timer & 1u) ? BW_FIX(1) : (int16_t)-BW_FIX(1), difficulty_bullet_speed(), 0u);
    o->cooldown = 44u;
}

static void update_signal_wasp(BWObject *o, BWVelocity *v, int16_t x, int16_t y) {
    if (o->cooldown != 0u) return;
    fire_enemy_shot(x, y, v->x, difficulty_bullet_speed(), 0u);
    o->cooldown = 48u;
}

/* Returns non-zero if the entity self-despawned. */
static uint8_t update_chain_mine(BWHandle entity, BWObject *o, BWVelocity *v, int16_t x, int16_t y) {
    (void)v;
    /* Regular mines are a timed hazard; minibosses fight until killed (or
     * until they drift off the bottom like any other enemy). */
    if (o->hp > 0 && (((o->flags & BW_FLAG_MINIBOSS) != 0u) || o->timer <= 120u)) return 0u;
    fire_enemy_shot(x, y, BW_FIX(1), BW_FIX(1), 1u);
    fire_enemy_shot(x, y, (int16_t)-BW_FIX(1), BW_FIX(1), 1u);
    spawn_explosion(x, y);
    bw_pool_despawn(entity);
    return 1u;
}

void update_enemy(BWHandle entity, BWObject *o, BWPosition *p, BWVelocity *v) {
    int16_t x;
    int16_t y;

    o->timer++;
    if (o->cooldown) o->cooldown--;
    x = (int16_t)(p->x >> BW_FP_SHIFT);
    y = (int16_t)(p->y >> BW_FP_SHIFT);

    if (o->flags & BW_FLAG_MINIBOSS) update_miniboss_flag(o, x, y);

    switch (o->subtype) {
        case BW_ENEMY_IRON_LEECH:  update_iron_leech(o, v, x, y); break;
        case BW_ENEMY_RIFT_LARVA:  update_rift_larva(o, v, x, y); break;
        case BW_ENEMY_MUD_CRAWLER: update_mud_crawler(o, v, x, y); break;
        case BW_ENEMY_SPLIT_GULL:  update_split_gull(o, v, x, y); break;
        case BW_ENEMY_REEF_TURRET: update_reef_turret(o, v, x, y); break;
        case BW_ENEMY_CORE_EYE:    update_core_eye(o, v, x, y); break;
        case BW_ENEMY_SHELLBACK:   update_shellback(o, v, x, y); break;
        case BW_ENEMY_GATE_WALKER: update_gate_walker(o, v, x, y); break;
        case BW_ENEMY_SIGNAL_WASP: update_signal_wasp(o, v, x, y); break;
        case BW_ENEMY_CHAIN_MINE:
            if (update_chain_mine(entity, o, v, x, y)) return;
            break;
        default: break;
    }

    move_downscreen_object(p, v);
    x = (int16_t)(p->x >> BW_FP_SHIFT);
    y = (int16_t)(p->y >> BW_FP_SHIFT);
    if (x < 4 || x > 156) v->x = (int16_t)-v->x;
    if (y > 156) {
        cinder_tread_removed(o);
        bw_pool_despawn(entity);
    }
}
