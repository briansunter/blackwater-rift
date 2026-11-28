#ifndef BW_ASSETS_H
#define BW_ASSETS_H

#include <gb/gb.h>
#include <stdint.h>

BANKREF_EXTERN(bg_tiles)
BANKREF_EXTERN(font_tiles)
BANKREF_EXTERN(sprite_tiles)
BANKREF_EXTERN(music_notes)
BANKREF_EXTERN(title_logo_tiles)
BANKREF_EXTERN(title_deco_tiles)

extern const uint8_t bg_tiles[];
extern const uint8_t stage_terrain_tiles[];
extern const uint8_t active_vent_tile[];
extern const uint8_t font_tiles[];
extern const uint8_t sprite_tiles[];
extern const uint16_t music_notes[11][8];
extern const uint8_t title_logo_tiles[];
extern const uint8_t title_deco_tiles[];

#endif
