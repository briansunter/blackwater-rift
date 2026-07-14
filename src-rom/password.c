#include <stdint.h>
#include "game-logic.h"
#include "game-logic-internal.h"

static const char password_chars[] = "0123456789ABCDEFGHIJKLMNOPQRSTUV";
static const char weapon_code_chars[] = "NFDMS";

static char pass_digit(uint8_t v) {
    return password_chars[v & 31u];
}

static uint8_t pass_value(char c) {
    uint8_t i;
    for (i = 0u; i < 32u; i++) {
        if (password_chars[i] == c) return i;
    }
    return 0xffu;
}

static uint8_t password_editable_at(uint8_t cursor) {
    return (uint8_t)(cursor == 5u || cursor == 6u || cursor == 7u || cursor == 9u || cursor == 10u || cursor == 11u);
}

uint8_t bw_password_next_cursor(uint8_t cursor, int8_t dir) BW_PASSWORD_BANKED {
    uint8_t guard;
    guard = 0u;
    do {
        cursor = (dir < 0) ? (uint8_t)(cursor ? cursor - 1u : BW_PASSWORD_LEN - 1u) : (uint8_t)((cursor + 1u) % BW_PASSWORD_LEN);
        guard++;
    } while (!password_editable_at(cursor) && guard < BW_PASSWORD_LEN);
    return cursor;
}

char bw_password_cycle_char(char c, int8_t dir, uint8_t weapon_only) BW_PASSWORD_BANKED {
    uint8_t i;
    if (weapon_only) {
        for (i = 0u; i < 5u; i++) {
            if (weapon_code_chars[i] == c) {
                return weapon_code_chars[(dir < 0) ? (uint8_t)((i + 4u) % 5u) : (uint8_t)((i + 1u) % 5u)];
            }
        }
        return 'N';
    }
    i = pass_value(c);
    if (i == 0xffu) i = 0u;
    return pass_digit((dir < 0) ? (uint8_t)((i + 31u) & 31u) : (uint8_t)((i + 1u) & 31u));
}

uint8_t bw_load_password(const char *password) BW_PASSWORD_BANKED {
    uint8_t stage;
    uint8_t diff;
    uint8_t weapon;
    uint8_t medal;
    uint8_t sum;
    uint8_t expected;
    uint8_t c0;
    uint8_t c1;
    uint8_t c2;
    uint8_t c3;
    uint8_t lives;
    uint8_t power;
    uint8_t speed;
    if (password == 0) return 0u;
    if (password[0] != 'W' || password[1] != 'I' || password[2] != 'S' || password[3] != 'P') return 0u;
    if (password[4] != '-' || password[8] != '-') return 0u;
    c0 = pass_value(password[5]);
    c1 = pass_value(password[6]);
    c2 = pass_value(password[7]);
    c3 = pass_value(password[9]);
    expected = pass_value(password[11]);
    if (c0 == 0xffu || c1 == 0xffu || c2 == 0xffu || c3 == 0xffu || expected == 0xffu) return 0u;
    stage = (uint8_t)(c0 >> 2u);
    diff = (uint8_t)(c0 & 3u);
    if (stage >= BW_STAGE_COUNT || diff > BW_DIFFICULTY_ACE) return 0u;
    lives = (uint8_t)(c1 >> 1u);
    weapon = 0xffu;
    for (sum = 0u; sum < BW_WEAPON_COUNT; sum++) {
        if (weapon_code_chars[sum] == password[10]) weapon = sum;
    }
    if (weapon >= BW_WEAPON_COUNT) return 0u;
    if ((c1 & 1u) != ((weapon >> 2u) & 1u)) return 0u;
    power = (uint8_t)((c2 >> 3u) & 3u);
    speed = (uint8_t)((c2 >> 1u) & 3u);
    medal = (uint8_t)(((c2 & 1u) << 5u) | (c3 & 31u));
    sum = (uint8_t)((uint32_t)stage ^ ((uint32_t)diff << 3u) ^ ((uint32_t)lives << 1u) ^ ((uint32_t)weapon << 2u) ^ ((uint32_t)power << 4u) ^ ((uint32_t)speed << 5u) ^ (uint32_t)medal ^ 0x2au);
    if (expected != (sum & 31u)) return 0u;
    bw_game.difficulty = diff;
    bw_game.highest_stage = stage;
    bw_game.weapon = weapon;
    bw_game.weapon_power = power;
    if (bw_game.weapon_power == 0u) bw_game.weapon_power = 1u;
    bw_game.speed_level = speed;
    bw_game.medals = (uint8_t)(medal & 0x3fu);
    /* These are run-state fields, not password fields. Never leak a shield or
     * bomb stock from the session that entered the password. */
    bw_game.shield = 0u;
    bw_game.bombs = 3u;
    bw_game.score = 0u;
    if (lives > BW_MAX_LIVES) lives = BW_MAX_LIVES;
    bw_game.lives = lives ? lives : difficulty_lives(diff);
    bw_game.continues_left = (diff == BW_DIFFICULTY_ACE) ? 1u : difficulty_lives(diff);
    bw_game.practice_unlocked = (uint8_t)(stage >= 2u);
    return 1u;
}

void bw_make_password(char *out_password) BW_PASSWORD_BANKED {
    uint8_t stage;
    uint8_t diff;
    uint8_t medal;
    uint8_t sum;
    uint8_t power;
    uint8_t speed;
    uint8_t lives;
    if (out_password == 0) return;
    stage = (uint8_t)((bw_game.highest_stage > bw_game.stage ? bw_game.highest_stage : bw_game.stage) + 1u);
    if (stage > BW_STAGE_COUNT) stage = BW_STAGE_COUNT;
    diff = bw_game.difficulty;
    medal = bw_game.medals & 0x3fu;
    power = bw_game.weapon_power > 3u ? 3u : bw_game.weapon_power;
    speed = bw_game.speed_level > 3u ? 3u : bw_game.speed_level;
    lives = bw_game.lives > BW_MAX_LIVES ? BW_MAX_LIVES : bw_game.lives;
    sum = (uint8_t)((uint32_t)(stage - 1u) ^ ((uint32_t)diff << 3u) ^ ((uint32_t)lives << 1u) ^ ((uint32_t)bw_game.weapon << 2u) ^ ((uint32_t)power << 4u) ^ ((uint32_t)speed << 5u) ^ (uint32_t)medal ^ 0x2au);
    out_password[0] = 'W';
    out_password[1] = 'I';
    out_password[2] = 'S';
    out_password[3] = 'P';
    out_password[4] = '-';
    out_password[5] = pass_digit((uint8_t)(((stage - 1u) << 2u) | (diff & 3u)));
    out_password[6] = pass_digit((uint8_t)(((uint32_t)lives << 1u) | ((bw_game.weapon >> 2u) & 1u)));
    out_password[7] = pass_digit((uint8_t)(((uint32_t)power << 3u) | ((uint32_t)speed << 1u) | ((medal >> 5u) & 1u)));
    out_password[8] = '-';
    out_password[9] = pass_digit(medal & 31u);
    out_password[10] = weapon_code_chars[bw_game.weapon % BW_WEAPON_COUNT];
    out_password[11] = pass_digit(sum);
    out_password[12] = 0;
}
