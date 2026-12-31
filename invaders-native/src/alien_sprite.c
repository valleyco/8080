#include "alien_sprite.h"

#include <stddef.h>
#include <string.h>

static uint8_t draw_alien_type_offset(int row)
{
    /* DrawAlien: ANI 0xFE; RLC; RLC; RLC. Opcode wins over the comment. */
    uint8_t a = (uint8_t)(row & 0xFE);
    for (int i = 0; i < 3; i++) {
        uint8_t carry = (uint8_t)((a & 0x80) ? 1 : 0);
        a = (uint8_t)((a << 1) | carry);
    }
    return a;
}

static const Sprite *sprite_by_id(const char *want)
{
    for (size_t i = 0; i < sprite_catalog_count; i++) {
        if (strcmp(sprite_catalog[i].id, want) == 0) {
            return &sprite_catalog[i];
        }
    }
    return NULL;
}

const Sprite *alien_sprite_for_row(int row, int frame)
{
    uint8_t offset = draw_alien_type_offset(row);
    /* AlienSprA + offset; frame 1 adds 0x30 → AlienSprB bank (L_013B). */
    const char *want;
    if (offset == 0) {
        want = frame ? "alien_type_a_frame1" : "alien_type_a_frame0";
    } else if (offset == 16) {
        want = frame ? "alien_type_b_frame1" : "alien_type_b_frame0";
    } else {
        want = frame ? "alien_type_c_frame1" : "alien_type_c_frame0";
    }
    const Sprite *spr = sprite_by_id(want);
    return spr ? spr : sprite_by_id("alien_type_a_frame0");
}
