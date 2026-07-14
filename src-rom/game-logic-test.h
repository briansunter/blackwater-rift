#ifndef BLACKWATER_GAME_LOGIC_TEST_H
#define BLACKWATER_GAME_LOGIC_TEST_H

#ifndef __SDCC

#include <stdint.h>

#include "game-logic.h"

uint8_t bw_current_music_track(void) BW_BANKED;
const char *bw_stage_name(uint8_t stage) BW_BANKED;
const char *bw_difficulty_name(uint8_t difficulty) BW_BANKED;
uint8_t bw_live_objects(void) BW_BANKED;
uint8_t bw_count_objects(uint8_t type) BW_BANKED;
uint8_t bw_count_objects_of(uint8_t type, uint8_t subtype) BW_BANKED;
void bw_build_bg(uint8_t *out_20x18) BW_BANKED;
void bw_test_collect_pickup(uint8_t pickup);
void bw_test_award_score(uint16_t points);
void bw_test_spawn_enemy_shot(int16_t x, int16_t y, uint8_t heavy);
void bw_test_spawn_enemy(uint8_t type, int16_t x, int16_t y);
void bw_test_spawn_player_shot(int16_t x, int16_t y, uint8_t power);
int16_t bw_test_enemy_hp(uint8_t type);
void bw_test_set_object_position(uint8_t type, uint8_t subtype, int16_t x, int16_t y);
int16_t bw_test_player_vy(void);

#endif /* !__SDCC */

#endif /* BLACKWATER_GAME_LOGIC_TEST_H */
