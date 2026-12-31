#pragma once

#include <stdint.h>

#include "sprites.h"

#define DEMO_SCALE 4
#define DEMO_FONT_COLS 8
#define DEMO_FONT_ROWS 8
#define DEMO_CELL_GAP 8
#define DEMO_MARGIN 8

#define DEMO_FONT_CELL (8 * DEMO_SCALE + DEMO_CELL_GAP)
#define DEMO_FONT_WIDTH (DEMO_MARGIN * 2 + DEMO_FONT_COLS * DEMO_FONT_CELL)
#define DEMO_FONT_HEIGHT (DEMO_MARGIN * 2 + DEMO_FONT_ROWS * DEMO_FONT_CELL)

#define DEMO_SPRITE_COLS 6
#define DEMO_SPRITE_CELL_W (16 * DEMO_SCALE + DEMO_CELL_GAP)
#define DEMO_SPRITE_CELL_H (24 * DEMO_SCALE + DEMO_CELL_GAP)
#define DEMO_SPRITE_ROWS 4
#define DEMO_SPRITE_SHEET_WIDTH (DEMO_MARGIN * 2 + DEMO_SPRITE_COLS * DEMO_SPRITE_CELL_W)
#define DEMO_SPRITE_SHEET_HEIGHT (DEMO_MARGIN * 2 + DEMO_SPRITE_ROWS * DEMO_SPRITE_CELL_H)

#define DEMO_SPRITE_IMAGE_SCALE 6
#define DEMO_SPRITE_IMAGE_MAX_W (16 * DEMO_SPRITE_IMAGE_SCALE + DEMO_MARGIN * 2)
#define DEMO_SPRITE_IMAGE_MAX_H (24 * DEMO_SPRITE_IMAGE_SCALE + DEMO_MARGIN * 2)

/* LSB = left, same bit order as vram_write_rgb. Bits at or past width_px are not drawn. */
int demo_sprite_visible_lit(const Sprite *spr);
int demo_glyph_lit(const uint8_t glyph[8]);

void demo_draw_font_sheet(uint32_t *rgb);
void demo_draw_sprite_sheet(uint32_t *rgb);
void demo_draw_sprite_image(const Sprite *spr, uint32_t *rgb, int *w, int *h);
