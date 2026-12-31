#include "display.h"

static void color_rect(uint32_t *portrait, int x, int y, int w, int h, uint32_t color)
{
    /* Same addressing as invaders/src/display.c: stride = SCREEN_HEIGHT (224). */
    uint32_t *start = portrait + y * SCREEN_HEIGHT + x;
    uint32_t *end = portrait + (y + h - 1) * SCREEN_HEIGHT + x + w;
    while (start < end) {
        for (uint32_t *pos = start; pos < start + w; pos++) {
            *pos &= color;
        }
        start += SCREEN_HEIGHT;
    }
}

void frame_rotate_portrait(const uint32_t *landscape, uint32_t *portrait)
{
    const uint32_t *sl = landscape;
    uint32_t *d = portrait;
    const uint32_t *end = portrait + SCREEN_WIDTH * SCREEN_HEIGHT;
    while (d < end) {
        for (const uint32_t *el = sl + SCREEN_WIDTH - 1;
             el < landscape + SCREEN_WIDTH * SCREEN_HEIGHT;
             el += SCREEN_WIDTH) {
            *(d++) = *el;
        }
        sl--;
    }
}

void display_apply_color_bands(uint32_t *portrait)
{
    color_rect(portrait, 0, 32, 224, 32, 0xFF0000FF);   /* RED */
    color_rect(portrait, 0, 184, 224, 56, 0xFF00FF00);  /* GREEN */
    color_rect(portrait, 16, 240, 118, 16, 0xFF00FF00); /* GREEN */
}

void display_compose_frame(const uint32_t *landscape, uint32_t *portrait)
{
    frame_rotate_portrait(landscape, portrait);
    display_apply_color_bands(portrait);
}
