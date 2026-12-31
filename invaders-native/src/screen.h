#pragma once

#include <stdint.h>

/* Landscape VRAM: 256×224, 1 bpp, 32 bytes/scanline, base 0x2400. */
#define SCREEN_WIDTH 256
#define SCREEN_HEIGHT 224
#define VRAM_STRIDE 32
#define VRAM_SIZE (VRAM_STRIDE * SCREEN_HEIGHT)
#define VRAM_BASE 0x2400

/* Portrait pixmap after frame_rotate_portrait (invaders/src/display.c). */
#define PORTRAIT_WIDTH SCREEN_HEIGHT
#define PORTRAIT_HEIGHT SCREEN_WIDTH

#define PIXEL_WHITE 0xFFFFFFFFu
#define PIXEL_BLACK 0xFF000000u
