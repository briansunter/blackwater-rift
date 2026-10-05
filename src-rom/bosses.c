#include <stdint.h>

#include "game-logic.h"
#include "game-logic-internal.h"

static void update_boss_default_attack(BWObject *o, int16_t x, int16_t y) {
    uint8_t gate = (uint8_t)(bw_game.boss_phase ? 31u : 55u);
    if ((o->timer & gate) != 0u) return;
    if (bw_game.boss_phase == 1u) x = (int16_t)(x + ((o->timer & 32u) ? -18 : 18));
    fire_enemy_shot(x, (int16_t)(y + 10),
        bw_game.boss_phase == 1u ? ((o->timer & 32u) ? BW_FIX(1) : (int16_t)-BW_FIX(1)) : 0,
        difficulty_bullet_speed(),
        (uint8_t)(bw_game.boss_phase == 2u));
}

static void update_boss_dockmaw(BWObject *o, BWVelocity *v, int16_t x, int16_t y, uint8_t phase_changed) {
    (void)v; (void)phase_changed;
    update_boss_default_attack(o, x, y);
}

static void update_boss_mirror_manta(BWObject *o, BWVelocity *v, int16_t x, int16_t y, uint8_t phase_changed) {
    (void)v; (void)phase_changed;
    if (bw_game.boss_phase == 1u) {
        if ((o->timer & 39u) == 0u) {
            fire_enemy_shot(x, y, BW_FIX(2), BW_FIX(1), 0u);
            fire_enemy_shot(x, y, (int16_t)-BW_FIX(2), BW_FIX(1), 0u);
        }
    } else {
        update_boss_default_attack(o, x, y);
    }
}

static void update_boss_lockjaw(BWObject *o, BWVelocity *v, int16_t x, int16_t y, uint8_t phase_changed) {
    uint8_t gate;
    (void)v; (void)phase_changed;
    if (bw_game.boss_phase == 2u) {
        BWPosition *pp = pos_of(bw_game.player);
        if (pp != 0 && (int16_t)(pp->y >> BW_FP_SHIFT) > BW_PLAYER_MIN_Y) pp->y -= BW_FIX(1) / 2;
        return;
    }
    gate = (uint8_t)(bw_game.boss_phase ? 31u : 55u);
    if ((o->timer & gate) == 0u) spawn_laser_column(x, (int16_t)(y + 14), 1u);
    update_boss_default_attack(o, x, y);
}

static uint8_t spawn_cinder_guard(int16_t x, int16_t y, int8_t pattern) {
    BWHandle e = spawn_enemy(BW_ENEMY_GATE_WALKER, x, y, pattern);
    if (BW_HANDLE_IS_NULL(e)) return 0u;
    mark_boss_guard(e);
    return 1u;
}

static void update_boss_cinder_tread(BWObject *o, BWVelocity *v, int16_t x, int16_t y, uint8_t phase_changed) {
    uint8_t spawned;
    (void)v;
    if (phase_changed && bw_game.boss_phase == 1u) {
        spawned = 0u;
        spawned += spawn_cinder_guard(40, 12, -1);
        spawned += spawn_cinder_guard(64, 14, -1);
        spawned += spawn_cinder_guard(96, 14, 1);
        spawned += spawn_cinder_guard(120, 12, 1);
        bw_game.boss_guard = spawned;
    }
    if (bw_game.boss_phase == 2u) {
        if ((o->timer & 63u) == 48u) spawn_laser_column(x, (int16_t)(y + 14), 0u);
        else if ((o->timer & 63u) == 0u) spawn_laser_column(x, (int16_t)(y + 14), 1u);
    }
    if ((o->timer & 47u) == 0u) fire_enemy_shot(x, (int16_t)(y + 12), 0, difficulty_bullet_speed(), 1u);
}

static void update_boss_storm_wraith(BWObject *o, BWVelocity *v, int16_t x, int16_t y, uint8_t phase_changed) {
    (void)v;
    if (phase_changed && bw_game.boss_phase == 1u) {
        spawn_laser_column(52, y, 0u);
        spawn_laser_column(108, y, 0u);
    }
    if (bw_game.boss_phase == 2u) {
        if ((o->timer & 63u) == 48u) spawn_laser_column((o->timer & 64u) ? 52 : 108, (int16_t)(y + 14), 0u);
        else if ((o->timer & 63u) == 0u) spawn_laser_column((o->timer & 64u) ? 52 : 108, (int16_t)(y + 14), 1u);
    } else if ((o->timer & 31u) == 0u) {
        fire_enemy_shot(x, (int16_t)(y + 10), (o->timer & 64u) ? BW_FIX(1) : (int16_t)-BW_FIX(1), difficulty_bullet_speed(), 0u);
    }
}

static void update_boss_blackwater_core(BWObject *o, BWVelocity *v, int16_t x, int16_t y, uint8_t phase_changed) {
    if (phase_changed && bw_game.boss_phase == 2u) v->x = BW_FIX(2);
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
            int16_t vx = BW_FIX(1);
            if (pp != 0 && (int16_t)(pp->x >> BW_FP_SHIFT) < x) vx = (int16_t)-BW_FIX(1);
            fire_enemy_shot(x, y, vx, difficulty_bullet_speed(), 1u);
        }
    } else if (bw_game.boss_phase == 2u) {
        if (bw_game.scroll_y < BW_STAGE_SCROLL_START) bw_game.scroll_y++;
        if ((o->timer & 23u) == 0u) fire_enemy_shot(x, y, 0, difficulty_bullet_speed(), 0u);
    }
}

void update_boss(BWObject *o, BWPosition *p, BWVelocity *v) {
    int16_t x, y;
    uint16_t phase_third;
    uint8_t phase_changed;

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

    phase_changed = (uint8_t)(o->state != bw_game.boss_phase);
    if (phase_changed) o->state = bw_game.boss_phase;

    switch (bw_game.stage) {
        case BW_BOSS_DOCKMAW:         update_boss_dockmaw(o, v, x, y, phase_changed); break;
        case BW_BOSS_MIRROR_MANTA:    update_boss_mirror_manta(o, v, x, y, phase_changed); break;
        case BW_BOSS_LOCKJAW:         update_boss_lockjaw(o, v, x, y, phase_changed); break;
        case BW_BOSS_CINDER_TREAD:    update_boss_cinder_tread(o, v, x, y, phase_changed); break;
        case BW_BOSS_STORM_WRAITH:    update_boss_storm_wraith(o, v, x, y, phase_changed); break;
        case BW_BOSS_BLACKWATER_CORE: update_boss_blackwater_core(o, v, x, y, phase_changed); break;
        default:                      update_boss_default_attack(o, x, y); break;
    }

    if (bw_game.boss_hp == 0u) {
        bw_game.boss_defeated = 1u;
        bw_game.clear_timer = 90u;
        bw_clear_enemy_bullets();
        if (bw_game.invuln_timer < 150u) bw_game.invuln_timer = 150u;
        bw_game.score += 10000u;
        bw_game.score += (uint32_t)bw_game.lives * 5000u;
        bw_game.score += boss_time_bonus();
        if (bw_game.shield) bw_game.score += 3000u;
        if (bw_game.medals & (uint8_t)(1u << bw_game.stage)) bw_game.score += 5000u;
        spawn_explosion(x, y);
        bw_pool_despawn(bw_game.boss);
    }
}
