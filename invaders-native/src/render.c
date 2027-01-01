#include "render.h"

#include <string.h>

#include "scene_attract.h"

void vram_clear(uint8_t *vram)
{
    memset(vram, 0, VRAM_SIZE);
}

int vram_index_screen(uint8_t screen_h, uint8_t screen_l)
{
    if (screen_h < 0x24 || screen_h > 0x3F) {
        return -1;
    }
    int idx = ((screen_h - 0x24) << 8) | screen_l;
    if (idx < 0 || idx >= VRAM_SIZE) {
        return -1;
    }
    return idx;
}

int vram_index_pixel(uint8_t pix_h, uint8_t pix_l)
{
    /* ConvToScr: HL >>= 3; H = (H & 0x3F) | 0x20. CnvtPixNumber ANI clears carry. */
    uint16_t hl = (uint16_t)((pix_h << 8) | pix_l);
    hl = (uint16_t)(hl >> 3);
    uint8_t screen_h = (uint8_t)(((hl >> 8) & 0x3F) | 0x20);
    uint8_t screen_l = (uint8_t)(hl & 0xFF);
    return vram_index_screen(screen_h, screen_l);
}

static void shifter_write(uint16_t *reg, uint8_t value)
{
    *reg = (uint16_t)((*reg >> 8) | (value << 8));
}

static uint8_t shifter_read(uint16_t reg, uint8_t shift_amount)
{
    return (uint8_t)(reg >> (8 - (shift_amount & 7)));
}

void vram_blit_shifted(uint8_t *vram, uint8_t pix_h, uint8_t pix_l,
                       const uint8_t *rows, int height)
{
    /* CnvtPixNumber: shift_amount = L & 7, then ConvToScr. */
    uint8_t shift_amount = (uint8_t)(pix_l & 7);
    int idx = vram_index_pixel(pix_h, pix_l);
    if (idx < 0) {
        return;
    }

    uint16_t reg = 0;
    for (int row = 0; row < height; row++) {
        int dest = idx + row * VRAM_STRIDE;
        shifter_write(&reg, rows[row]);
        uint8_t b0 = shifter_read(reg, shift_amount);
        shifter_write(&reg, 0);
        uint8_t b1 = shifter_read(reg, shift_amount);
        if (dest >= 0 && dest < VRAM_SIZE) {
            vram[dest] = b0; /* DrawSprite MOV M,A */
        }
        if (dest + 1 >= 0 && dest + 1 < VRAM_SIZE) {
            vram[dest + 1] = b1;
        }
    }
}

void vram_blit_simple(uint8_t *vram, uint16_t screen_hl,
                      const uint8_t *data, int rows, int bytes_per_row, int or_bits)
{
    uint8_t screen_h = (uint8_t)(screen_hl >> 8);
    uint8_t screen_l = (uint8_t)(screen_hl & 0xFF);
    int idx = vram_index_screen(screen_h, screen_l);
    if (idx < 0) {
        return;
    }
    int src = 0;
    for (int row = 0; row < rows; row++) {
        int dest = idx + row * VRAM_STRIDE;
        for (int col = 0; col < bytes_per_row; col++) {
            int at = dest + col;
            if (at < 0 || at >= VRAM_SIZE) {
                src++;
                continue;
            }
            if (or_bits) {
                vram[at] |= data[src];
            } else {
                vram[at] = data[src];
            }
            src++;
        }
    }
}

void vram_draw_glyph(uint8_t *vram, uint16_t screen_hl, const uint8_t glyph[8])
{
    vram_blit_simple(vram, screen_hl, glyph, 8, 1, 0);
}

void vram_blit_landscape(uint8_t *vram, int x, int y,
                         const uint8_t *rows, int height)
{
    for (int row = 0; row < height; row++) {
        int py = y + row;
        if (py < 0 || py >= SCREEN_HEIGHT) {
            continue;
        }
        uint8_t bits = rows[row];
        for (int bit = 0; bit < 8; bit++) {
            int px = x + bit;
            if (px < 0 || px >= SCREEN_WIDTH) {
                continue;
            }
            if (bits & (1u << bit)) {
                vram[py * VRAM_STRIDE + (px >> 3)] |= (uint8_t)(1u << (px & 7));
            }
        }
    }
}

void vram_collision_merge(uint8_t *vram, int dest, uint8_t mask, int *hit)
{
    if (dest < 0 || dest >= VRAM_SIZE || mask == 0) {
        return;
    }
    if (vram[dest] & mask) {
        *hit = 1;
    }
    if (scene_shield_vram_contains(dest)) {
        if (vram[dest] & mask) {
            vram[dest] = (uint8_t)(vram[dest] & (uint8_t)~mask);
        } else {
            vram[dest] |= mask;
        }
        return;
    }
    vram[dest] |= mask;
}

void vram_write_rgb(const uint8_t *vram, uint32_t *rgb)
{
    /* LSB = left, same unpack as emu-machine/src/emu-screen.c */
    for (int i = 0; i < VRAM_SIZE; i++) {
        uint8_t byte = vram[i];
        for (int bit = 1; bit < 256; bit <<= 1) {
            *rgb++ = (byte & bit) ? PIXEL_WHITE : PIXEL_BLACK;
        }
    }
}

int sprite_lit_count(const uint8_t *data, size_t nbytes)
{
    int n = 0;
    for (size_t i = 0; i < nbytes; i++) {
        uint8_t b = data[i];
        while (b) {
            n += b & 1;
            b = (uint8_t)(b >> 1);
        }
    }
    return n;
}

int vram_lit_count(const uint8_t *vram)
{
    return sprite_lit_count(vram, VRAM_SIZE);
}
