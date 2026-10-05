#ifndef BLACKWATER_GAME_LOGIC_INTERNAL_H
#define BLACKWATER_GAME_LOGIC_INTERNAL_H

#include <stdint.h>

#include "game-logic.h"

#define BW_PLAYER_MIN_Y 24
#define BW_STAGE_SCROLL_START 1536u

#define BW_FLAG_PIERCING 0x01u
#define BW_FLAG_HEAVY 0x02u
#define BW_FLAG_LASER 0x04u
#define BW_FLAG_MINE 0x08u
#define BW_FLAG_BOSS 0x10u
#define BW_FLAG_BLOCKABLE 0x20u
#define BW_FLAG_MINIBOSS 0x40u
#define BW_FLAG_BOSS_GUARD 0x80u

typedef struct BWPosition {
    int32_t x;
    int32_t y;
} BWPosition;

typedef struct BWVelocity {
    int16_t x;
    int16_t y;
} BWVelocity;

typedef struct BWObject {
    uint8_t type;
    uint8_t subtype;
    uint8_t state;
    uint8_t flags;
    int16_t hp;
    uint16_t timer;
    uint8_t cooldown;
} BWObject;

void bw_pool_despawn(BWHandle h);

void bw_clear_enemy_bullets(void);
void bw_push_player(int16_t dx, int16_t dy);
void bw_rescue_player(void);

BWHandle spawn_enemy(uint8_t type, int16_t x, int16_t y, int8_t pattern);
void fire_enemy_shot(int16_t x, int16_t y, int16_t vx, int16_t vy, uint8_t heavy);
void spawn_laser_column(int16_t x, int16_t y_top, uint8_t active);
void spawn_explosion(int16_t x, int16_t y);

void move_downscreen_object(BWPosition *p, BWVelocity *v);
void cinder_tread_removed(BWObject *enemy);

BWPosition *pos_of(BWHandle h);
void mark_boss_guard(BWHandle h);
int16_t difficulty_bullet_speed(void);
uint8_t difficulty_lives(uint8_t difficulty);
uint16_t boss_time_bonus(void);

void update_enemy(BWHandle entity, BWObject *o, BWPosition *p, BWVelocity *v);
void update_boss(BWObject *o, BWPosition *p, BWVelocity *v);

#endif /* BLACKWATER_GAME_LOGIC_INTERNAL_H */
