#pragma once

#include <stdint.h>

#include "screen.h"

/* Same walk as invaders/src/display.c rotate(). */
void frame_rotate_portrait(const uint32_t *landscape, uint32_t *portrait);

/* Host color overlay; portrait coords, same rects as the GTK emulator. */
void display_apply_color_bands(uint32_t *portrait);

/* Rotate then bands. */
void display_compose_frame(const uint32_t *landscape, uint32_t *portrait);
