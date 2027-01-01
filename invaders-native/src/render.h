#pragma once

#include <stddef.h>
#include <stdint.h>

#include "screen.h"

void vram_clear(uint8_t *vram);

/* ConvToScr + CnvtPixNumber index into the 7168-byte VRAM buffer. */
int vram_index_pixel(uint8_t pix_h, uint8_t pix_l);
int vram_index_screen(uint8_t screen_h, uint8_t screen_l);

/* DrawSprite path: shift = pix_l & 7 (CnvtPixNumber uses L, not H). */
void vram_blit_shifted(uint8_t *vram, uint8_t pix_h, uint8_t pix_l,
                       const uint8_t *rows, int height);

/* DrawSimpSprite / RestoreShields: unshifted copy at screen HL. */
void vram_blit_simple(uint8_t *vram, uint16_t screen_hl,
                      const uint8_t *data, int rows, int bytes_per_row, int or_bits);

/* DrawChar: 8-byte glyph at screen HL, stride 32. */
void vram_draw_glyph(uint8_t *vram, uint16_t screen_hl, const uint8_t glyph[8]);

/* Harness-only raster placement (no shifter). */
void vram_blit_landscape(uint8_t *vram, int x, int y,
                         const uint8_t *rows, int height);

void vram_write_rgb(const uint8_t *vram, uint32_t *rgb);

int vram_lit_count(const uint8_t *vram);
int sprite_lit_count(const uint8_t *data, size_t nbytes);

/* DrawSprCollision one byte: overlap → *hit; CopyShields VRAM notched like shot.c. */
void vram_collision_merge(uint8_t *vram, int dest, uint8_t mask, int *hit);
