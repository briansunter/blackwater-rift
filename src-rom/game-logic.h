#ifndef BLACKWATER_GAME_LOGIC_H
#define BLACKWATER_GAME_LOGIC_H

#include <stdint.h>

#ifndef BW_BANKED
#define BW_BANKED
#endif

#ifndef BW_PASSWORD_BANKED
#ifdef __SDCC
#include <gb/gb.h>
#define BW_PASSWORD_BANKED BANKED
#else
#define BW_PASSWORD_BANKED
#endif
#endif

#define BW_SCREEN_W 160u
#define BW_SCREEN_H 144u
#define BW_SCREEN_TILES_W 20u
#define BW_SCREEN_TILES_H 18u
#define BW_HUD_TILES_H 2u
#define BW_STAGE_COUNT 6u
#define BW_WEAPON_COUNT 5u
#define BW_ENEMY_TYPE_COUNT 12u
#define BW_BOSS_COUNT 6u
#define BW_FP_SHIFT 8u
#define BW_PASSWORD_LEN 12u
#define BW_MAX_RENDER_SPRITES 40u
#define BW_CHARGE_FULL 90u
#define BW_FIX(v) ((int32_t)(v) << BW_FP_SHIFT)

typedef struct BWInput {
    uint8_t up;
    uint8_t down;
    uint8_t left;
    uint8_t right;
    uint8_t a;
    uint8_t b;
    uint8_t start;
    uint8_t select;
} BWInput;

enum BWScene {
    BW_SCENE_TITLE = 0,
    BW_SCENE_STAGE_INTRO,
    BW_SCENE_PLAY,
    BW_SCENE_PAUSE,
    BW_SCENE_STAGE_CLEAR,
    BW_SCENE_PASSWORD,
    BW_SCENE_STAGE_SELECT,
    BW_SCENE_OPTIONS,
    BW_SCENE_GAME_OVER,
    BW_SCENE_ENDING
};

enum BWRunMode {
    BW_MODE_MAIN_MISSION = 0,
    BW_MODE_PRACTICE,
    BW_MODE_BOSS_TRIAL
};

enum BWDifficulty {
    BW_DIFFICULTY_CADET = 0,
    BW_DIFFICULTY_PILOT,
    BW_DIFFICULTY_ACE
};

enum BWButtonLayout {
    BW_LAYOUT_DEFAULT = 0,
    BW_LAYOUT_ALTERNATE
};

enum BWWeapon {
    BW_WEAPON_NEEDLE = 0,
    BW_WEAPON_FAN,
    BW_WEAPON_DRILL,
    BW_WEAPON_MINE,
    BW_WEAPON_SPARK
};

enum BWPodState {
    BW_POD_ATTACHED_FRONT = 0,
    BW_POD_ATTACHED_REAR,
    BW_POD_LAUNCHED,
    BW_POD_DETACHED,
    BW_POD_RETURNING,
    BW_POD_DISABLED
};

enum BWPodUpgrade {
    BW_POD_CORE_NONE = 0,
    BW_POD_CORE_SPIKE,
    BW_POD_CORE_LENS,
    BW_POD_CORE_GUARD,
    BW_POD_CORE_PULSE,
    BW_POD_CORE_CHAIN
};

enum BWPickupType {
    BW_PICKUP_WEAPON_N = 0,
    BW_PICKUP_WEAPON_F,
    BW_PICKUP_WEAPON_D,
    BW_PICKUP_WEAPON_M,
    BW_PICKUP_WEAPON_S,
    BW_PICKUP_POWER,
    BW_PICKUP_SPEED,
    BW_PICKUP_SCORE,
    BW_PICKUP_SHIELD,
    BW_PICKUP_POD_CORE,
    BW_PICKUP_1UP,
    BW_PICKUP_RIFT_MEDAL
};

enum BWEnemyType {
    BW_ENEMY_SKIM_DART = 0,
    BW_ENEMY_SPLIT_GULL,
    BW_ENEMY_MUD_CRAWLER,
    BW_ENEMY_REEF_TURRET,
    BW_ENEMY_IRON_LEECH,
    BW_ENEMY_SHELLBACK,
    BW_ENEMY_SPORE_POD,
    BW_ENEMY_CHAIN_MINE,
    BW_ENEMY_SIGNAL_WASP,
    BW_ENEMY_GATE_WALKER,
    BW_ENEMY_RIFT_LARVA,
    BW_ENEMY_CORE_EYE
};

enum BWBossType {
    BW_BOSS_DOCKMAW = 0,
    BW_BOSS_MIRROR_MANTA,
    BW_BOSS_LOCKJAW,
    BW_BOSS_CINDER_TREAD,
    BW_BOSS_STORM_WRAITH,
    BW_BOSS_BLACKWATER_CORE
};

enum BWTile {
    BW_TILE_EMPTY = 0,
    BW_TILE_WATER,
    BW_TILE_GROUND,
    BW_TILE_WALL,
    BW_TILE_LOW_OBSTACLE,
    BW_TILE_DESTRUCTIBLE,
    BW_TILE_HAZARD,
    BW_TILE_TURRET_MOUNT,
    BW_TILE_GATE,
    BW_TILE_BLACK_POOL,
    BW_TILE_CRYSTAL,
    BW_TILE_VENT_WARN,
    BW_TILE_BOSS_BODY,
    BW_TILE_UI_DARK,
    BW_TILE_COUNT
};

enum BWObjectType {
    BW_OBJ_PLAYER = 1,
    BW_OBJ_POD,
    BW_OBJ_PLAYER_SHOT,
    BW_OBJ_ENEMY,
    BW_OBJ_ENEMY_SHOT,
    BW_OBJ_PICKUP,
    BW_OBJ_EXPLOSION,
    BW_OBJ_BOSS_PART,
    BW_OBJ_HAZARD
};

enum BWSfx {
    BW_SFX_NONE = 0,
    BW_SFX_PLAYER_SHOT,
    BW_SFX_CHARGE_START,
    BW_SFX_CHARGE_FULL,
    BW_SFX_POD_LAUNCH,
    BW_SFX_POD_RECALL,
    BW_SFX_ENEMY_HIT,
    BW_SFX_ENEMY_DESTROYED,
    BW_SFX_PLAYER_DEATH,
    BW_SFX_BOSS_DAMAGE,
    BW_SFX_PICKUP,
    BW_SFX_WARNING
};

typedef struct BWSpriteEntry {
    uint8_t tile;
    uint8_t x;
    uint8_t y;
    uint8_t flags;
} BWSpriteEntry;

/* BWHandle is a packed {slot, generation} pair stored as uint16_t.
 * Low byte = slot index; high byte = generation. Generation 0 is the null sentinel. */
typedef uint16_t BWHandle;
#define BW_HANDLE_SLOT(h)        ((uint8_t)((h) & 0xffu))
#define BW_HANDLE_GEN(h)         ((uint8_t)(((h) >> 8) & 0xffu))
#define BW_MAKE_HANDLE(slot, gen) ((BWHandle)(((uint16_t)(uint8_t)(slot)) | ((uint16_t)(uint8_t)(gen) << 8)))
#define BW_HANDLE_NULL           ((BWHandle)0u)
#define BW_HANDLE_IS_NULL(h)     ((uint8_t)(BW_HANDLE_GEN(h) == 0u))

typedef struct BWGame {
    uint8_t scene;
    uint8_t run_mode;
    uint8_t difficulty;
    uint8_t button_layout;
    uint8_t title_choice;
    uint8_t option_choice;
    uint8_t selected_stage;
    uint8_t highest_stage;
    uint8_t practice_unlocked;
    uint8_t boss_trial_unlocked;
    uint8_t sound_test_unlocked;

    uint8_t stage;
    uint8_t lives;
    uint8_t continues_left;
    uint8_t checkpoint;
    uint8_t weapon;
    uint8_t weapon_power;
    uint8_t speed_level;
    uint8_t shield;
    uint8_t pod_state;
    uint8_t pod_mount;
    uint8_t pod_upgrade;
    uint8_t pod_disabled_timer;

    uint8_t charge_frames;
    uint8_t charge_pinged;
    uint8_t fire_cooldown;
    uint8_t invuln_timer;
    uint8_t respawn_timer;
    uint8_t player_dead;
    uint8_t chain_count;
    uint8_t chain_timer;
    uint8_t boss_spawned;
    uint8_t boss_defeated;
    uint8_t boss_phase;
    uint8_t boss_guard;
    uint8_t boss_trial_stage;
    uint8_t clear_timer;
    uint8_t intro_timer;
    uint8_t last_sfx;
    uint8_t medal_spawned;
    uint8_t midboss_spawned;
    uint8_t password_mode;
    uint8_t password_cursor;
    uint8_t password_error_timer;
    uint8_t terrain_version;

    uint16_t scroll_y;
    uint16_t stage_timer;
    uint16_t frame;
    uint16_t next_wave;
    uint16_t boss_hp;
    uint16_t boss_max_hp;
    uint16_t boss_timer;
    uint32_t score;
    uint8_t medals;
    uint8_t last_input_mask;
    char password[BW_PASSWORD_LEN + 1u];

    BWHandle player;
    BWHandle pod;
    BWHandle boss;
} BWGame;

extern BWGame bw_game;

void bw_init(void) BW_BANKED;
void bw_start_main(uint8_t difficulty) BW_BANKED;
void bw_start_practice(uint8_t stage) BW_BANKED;
void bw_start_boss_trial(uint8_t difficulty) BW_BANKED;
void bw_start_stage(uint8_t stage) BW_BANKED;
void bw_update(const BWInput *input) BW_BANKED;

uint8_t bw_live_objects(void) BW_BANKED;
uint8_t bw_count_objects(uint8_t type) BW_BANKED;
uint8_t bw_count_objects_of(uint8_t type, uint8_t subtype) BW_BANKED;
uint8_t bw_collect_sprites(BWSpriteEntry *out, uint8_t max_count) BW_BANKED;
void bw_build_bg(uint8_t *out_20x18) BW_BANKED;
void bw_build_scrolled_bg(uint8_t *out_20x19) BW_BANKED;
void bw_format_hud(char *out_20_chars) BW_BANKED;
void bw_format_score_6(char *out_6_chars, uint32_t value) BW_BANKED;
void bw_make_password(char *out_password) BW_PASSWORD_BANKED;
uint8_t bw_load_password(const char *password) BW_PASSWORD_BANKED;
uint8_t bw_password_next_cursor(uint8_t cursor, int8_t dir) BW_PASSWORD_BANKED;
char bw_password_cycle_char(char c, int8_t dir, uint8_t weapon_only) BW_PASSWORD_BANKED;
uint8_t bw_consume_sfx(void) BW_BANKED;
uint8_t bw_player_x_px(void) BW_BANKED;
uint8_t bw_player_y_px(void) BW_BANKED;
uint8_t bw_boss_health_segments(void) BW_BANKED;

const char *bw_boss_name(uint8_t boss) BW_BANKED;
const char *bw_weapon_name(uint8_t weapon) BW_BANKED;
const char *bw_pod_upgrade_name(uint8_t upgrade) BW_BANKED;

#ifndef __SDCC
uint8_t bw_current_music_track(void) BW_BANKED;
const char *bw_stage_name(uint8_t stage) BW_BANKED;
const char *bw_difficulty_name(uint8_t difficulty) BW_BANKED;
void bw_test_collect_pickup(uint8_t pickup);
void bw_test_spawn_enemy_shot(int16_t x, int16_t y, uint8_t heavy);
void bw_test_spawn_enemy(uint8_t type, int16_t x, int16_t y);
void bw_test_spawn_player_shot(int16_t x, int16_t y, uint8_t power);
int16_t bw_test_enemy_hp(uint8_t type);
void bw_test_set_object_position(uint8_t type, uint8_t subtype, int16_t x, int16_t y);
int16_t bw_test_player_vy(void);
#endif

#endif /* BLACKWATER_GAME_LOGIC_H */
