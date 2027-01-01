#include "shields.h"

#include <string.h>

#include "render.h"
#include "sprites.h" /* spr_shield_template_data */

void shields_init_template(ShieldBank bank)
{
    for (int bunker = 0; bunker < 4; bunker++) {
        memcpy(bank + bunker * SHIELDS_BYTES_PER_BUNKER, spr_shield_template_data,
               SHIELDS_BYTES_PER_BUNKER);
    }
}

void shields_remember(uint8_t *vram, ShieldBank bank)
{
    uint16_t hl = SHIELD_SCREEN_HL;
    for (int bunker = 0; bunker < 4; bunker++) {
        uint8_t screen_h = (uint8_t)(hl >> 8);
        uint8_t screen_l = (uint8_t)(hl & 0xFF);
        int idx = vram_index_screen(screen_h, screen_l);
        uint8_t *dest = bank + bunker * SHIELDS_BYTES_PER_BUNKER;
        if (idx < 0) {
            hl = (uint16_t)(hl + SHIELD_SCREEN_STEP);
            continue;
        }
        int src = 0;
        for (int row = 0; row < SHIELD_ROWS; row++) {
            int row_idx = idx + row * VRAM_STRIDE;
            for (int col = 0; col < SHIELD_BYTES_PER_ROW; col++) {
                int at = row_idx + col;
                if (at >= 0 && at < VRAM_SIZE) {
                    dest[src] = vram[at];
                } else {
                    dest[src] = 0;
                }
                src++;
            }
        }
        hl = (uint16_t)(hl + SHIELD_SCREEN_STEP);
    }
}

void shields_restore(uint8_t *vram, const ShieldBank bank)
{
    uint16_t hl = SHIELD_SCREEN_HL;
    for (int bunker = 0; bunker < 4; bunker++) {
        const uint8_t *data = bank + bunker * SHIELDS_BYTES_PER_BUNKER;
        vram_blit_simple(vram, hl, data, SHIELD_ROWS, SHIELD_BYTES_PER_ROW, 1);
        hl = (uint16_t)(hl + SHIELD_SCREEN_STEP);
    }
}