// main/dark_sprites.h
// Full-color 16x16 indexed pixel-art sprites for D-ARK 25th COLOR EVOLUTION (Takato Ver.)
#pragma once

#include "dark_model.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DARK_SPRITE_SIZE 16

typedef struct {
    const char *rows[DARK_SPRITE_SIZE]; // 16 ASCII color-key chars per row
} dark_csprite16_t;

typedef enum {
    DARK_PROP_BREAD = 0,
    DARK_PROP_BLUE_CARD,
    DARK_PROP_RED_CARD,
    DARK_PROP_FIREBALL,
    DARK_PROP_ROYAL_LANCE,
    DARK_PROP_COUNT,
} dark_prop_t;

// Map a sprite palette character to 24-bit RGB (returns 0xFFFFFFFF for transparent '.')
uint32_t dark_sprite_color_rgb(char key);

const dark_csprite16_t *dark_form_sprite(dark_form_t form, uint8_t frame);
const dark_csprite16_t *dark_enemy_sprite(dark_enemy_t enemy, uint8_t frame);
const dark_csprite16_t *dark_prop_sprite(dark_prop_t prop);

#ifdef __cplusplus
}
#endif
