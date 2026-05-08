#ifndef BW_ASSETS_H
#define BW_ASSETS_H

#include <gb/gb.h>
#include <stdint.h>

BANKREF_EXTERN(bg_tiles)
BANKREF_EXTERN(font_tiles)
BANKREF_EXTERN(sprite_tiles)
BANKREF_EXTERN(music_notes)

extern const uint8_t bg_tiles[];
extern const uint8_t font_tiles[];
extern const uint8_t sprite_tiles[];
extern const uint16_t music_notes[11][8];

#endif
