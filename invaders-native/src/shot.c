#include "shot.h"

#include <string.h>

#include "render.h"
#include "sprites.h"

/* DrawShiftedSprite: CnvtPixNumber, then OR the shifted byte and its remainder. */
static void draw_shifted_or(uint8_t *vram, uint8_t pix_h, uint8_t pix_l,
                            const uint8_t *rows, int height)
{
    uint8_t shift_amount = (uint8_t)(pix_l & 7);
    int idx = vram_index_pixel(pix_h, pix_l);
    if (idx < 0) {
        return;
    }
    uint16_t reg = 0;
    for (int row = 0; row < height; row++) {
        int dest = idx + row * VRAM_STRIDE;
        reg = (uint16_t)((reg >> 8) | ((uint16_t)rows[row] << 8));
        uint8_t b0 = (uint8_t)(reg >> (8 - shift_amount));
        reg = (uint16_t)(reg >> 8);
        uint8_t b1 = (uint8_t)(reg >> (8 - shift_amount));
        if (dest >= 0 && dest < VRAM_SIZE) {
            vram[dest] |= b0;
        }
        if (dest + 1 >= 0 && dest + 1 < VRAM_SIZE) {
            vram[dest + 1] |= b1;
        }
    }
}

/* EraseShifted: AND each shifted byte with the complement of the sprite bits. */
static void erase_shifted(uint8_t *vram, uint8_t pix_h, uint8_t pix_l,
                          const uint8_t *rows, int height)
{
    uint8_t shift_amount = (uint8_t)(pix_l & 7);
    int idx = vram_index_pixel(pix_h, pix_l);
    if (idx < 0) {
        return;
    }
    uint16_t reg = 0;
    for (int row = 0; row < height; row++) {
        int dest = idx + row * VRAM_STRIDE;
        reg = (uint16_t)((reg >> 8) | ((uint16_t)rows[row] << 8));
        uint8_t b0 = (uint8_t)(reg >> (8 - shift_amount));
        reg = (uint16_t)(reg >> 8);
        uint8_t b1 = (uint8_t)(reg >> (8 - shift_amount));
        if (dest >= 0 && dest < VRAM_SIZE) {
            vram[dest] = (uint8_t)(vram[dest] & (uint8_t)~b0);
        }
        if (dest + 1 >= 0 && dest + 1 < VRAM_SIZE) {
            vram[dest + 1] = (uint8_t)(vram[dest + 1] & (uint8_t)~b1);
        }
    }
}

static const uint8_t *shot_sprite(const Shot *shot)
{
    return shot->exploding ? spr_player_shot_explode_data : spr_player_shot_data;
}

static void draw_shot(const Shot *shot, uint8_t *vram)
{
    draw_shifted_or(vram, shot->pix_h, shot->pix_l, shot_sprite(shot), shot->rows);
}

static void erase_shot(const Shot *shot, uint8_t *vram)
{
    erase_shifted(vram, shot->pix_h, shot->pix_l, shot_sprite(shot), shot->rows);
}

/* EndOfBlowup: restore 1B25-1B2B, bump 208F, and set the next saucer start. */
static void end_of_blowup(Shot *shot, Saucer *saucer, uint8_t *vram)
{
    erase_shot(shot, vram);
    shot->status = 0x00;
    shot->blow_timer = 0x10;
    shot->pix_l = 0x28;
    shot->pix_h = 0x30;
    shot->rows = 0x01;
    shot->exploding = 0;
    shot->shot_count++;
    saucer_arm_next(saucer, shot->shot_count);
}

/* GameObj1. CompYToBeam lets this object run once per frame on the matching ISR. */
static void game_obj1(Shot *shot, const Player *player, Saucer *saucer, uint8_t *vram)
{
    if (shot->status == 0x00) {
        return;
    }
    if (shot->status == 0x01) {
        /* InitPlyShot: status 02, 202A = 201B+8, DrawShiftedSprite. */
        shot->status = 0x02;
        shot->pix_h = (uint8_t)(player->pix_h + 8);
        draw_shot(shot, vram);
        return;
    }
    if (shot->status == 0x02) {
        /* MovePlyShot: erase, 2029 += 202C, draw. Collision flag stays for a later slice. */
        erase_shot(shot, vram);
        shot->pix_l = (uint8_t)(shot->pix_l + shot->delta_l);
        draw_shot(shot, vram);
        return;
    }
    if (shot->status == 0x03) {
        shot->blow_timer--;
        if (shot->blow_timer == 0) {
            end_of_blowup(shot, saucer, vram);
            return;
        }
        if (shot->blow_timer != 0x0F) {
            return;
        }
        erase_shot(shot, vram);
        shot->exploding = 1;
        shot->pix_l = (uint8_t)(shot->pix_l - 2);
        shot->pix_h = (uint8_t)(shot->pix_h - 3);
        shot->rows = 0x08;
        draw_shot(shot, vram);
        return;
    }
    if (shot->status == 0x04) {
        end_of_blowup(shot, saucer, vram);
    }
}

/* PlrFireOrDemo in game mode. Port 1 bit 4 is the shot key. */
static void plr_fire(Shot *shot, const Player *player, int fire)
{
    if (player->alive != 0xFF) {
        return;
    }
    if (player->timer_lo != 0 || player->timer_hi != 0) {
        return;
    }
    if (shot->status != 0) {
        return;
    }
    if (shot->fire_bounce) {
        if (!fire) {
            shot->fire_bounce = 0;
        }
        return;
    }
    if (!fire) {
        return;
    }
    shot->status = 0x01;
    shot->fire_bounce = 0x01;
}

/* PlayerShotHit miss path only: status 02 and 2029 >= D8. */
static void player_shot_miss(Shot *shot)
{
    if (shot->status != 0x02) {
        return;
    }
    if (shot->pix_l >= 0xD8) {
        shot->status = 0x03;
    }
}

void shot_init(Shot *shot)
{
    memset(shot, 0, sizeof *shot);
    /* CopyRAMMirror 1B20. */
    shot->status = 0x00;
    shot->blow_timer = 0x10;
    shot->pix_l = 0x28;
    shot->pix_h = 0x30;
    shot->rows = 0x01;
    shot->delta_l = 0x04;
    shot->fire_bounce = 0x00;
}

void shot_tick(Shot *shot, const Player *player, Saucer *saucer, uint8_t *vram, int fire)
{
    game_obj1(shot, player, saucer, vram);
    plr_fire(shot, player, fire);
    player_shot_miss(shot);
}
