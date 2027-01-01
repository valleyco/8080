#include "alien_shot.h"

#include <string.h>

#include "render.h"
#include "sprites.h"

/* RollShot 1CEE, PlungerShot 1CE2, SquiglyShot 1CD0. Four frames, 3 rows each. */
static const uint8_t ROLL_FRAMES[12] = {
    0x00, 0xFE, 0x00, 0x24, 0xFE, 0x12, 0x00, 0xFE, 0x00, 0x48, 0xFE, 0x90,
};
static const uint8_t PLUNGER_FRAMES[12] = {
    0x04, 0xFC, 0x04, 0x10, 0xFC, 0x10, 0x20, 0xFC, 0x20, 0x80, 0xFC, 0x80,
};
static const uint8_t SQUIGGLY_FRAMES[12] = {
    0x44, 0xAA, 0x10, 0x88, 0x54, 0x22, 0x10, 0xAA, 0x44, 0x22, 0x54, 0x88,
};

/* ColFireTable 1D00. Plunger uses 00-0F, squiggly uses 06-14. */
static const uint8_t COL_FIRE[21] = {
    0x01, 0x07, 0x01, 0x01, 0x01, 0x04, 0x0B, 0x01, 0x06, 0x03, 0x01,
    0x01, 0x0B, 0x09, 0x02, 0x08, 0x02, 0x0B, 0x04, 0x07, 0x0A,
};

static const uint8_t *shot_rows(const AlienShotObj *shot)
{
    if (shot->rows == 0x06) {
        return spr_alien_shot_explode_data;
    }
    uint8_t start = (shot->frames == ROLL_FRAMES) ? 0xEE :
                    (shot->frames == PLUNGER_FRAMES) ? 0xE2 : 0xD0;
    return shot->frames + (shot->spr_lo - start);
}

static void shift_pair(uint8_t pix_l, uint8_t row, uint8_t *b0, uint8_t *b1)
{
    uint8_t shift = (uint8_t)(pix_l & 7);
    uint16_t reg = (uint16_t)(row << 8);
    *b0 = (uint8_t)(reg >> (8 - shift));
    reg = (uint16_t)(reg >> 8);
    *b1 = (uint8_t)(reg >> (8 - shift));
}

static void erase_shot(const AlienShotObj *shot, uint8_t *vram)
{
    const uint8_t *rows = shot_rows(shot);
    int idx = vram_index_pixel(shot->pix_h, shot->pix_l);
    if (idx < 0) {
        return;
    }
    for (int row = 0; row < shot->rows; row++) {
        uint8_t b0, b1;
        int dest = idx + row * VRAM_STRIDE;
        shift_pair(shot->pix_l, rows[row], &b0, &b1);
        if (dest >= 0 && dest < VRAM_SIZE) {
            vram[dest] = (uint8_t)(vram[dest] & (uint8_t)~b0);
        }
        if (dest + 1 >= 0 && dest + 1 < VRAM_SIZE) {
            vram[dest + 1] = (uint8_t)(vram[dest + 1] & (uint8_t)~b1);
        }
    }
}

/* DrawSprCollision: OR the sprite and report whether any lit bit overlapped. */
static int draw_collision(const AlienShotObj *shot, uint8_t *vram)
{
    const uint8_t *rows = shot_rows(shot);
    int idx = vram_index_pixel(shot->pix_h, shot->pix_l);
    int hit = 0;
    if (idx < 0) {
        return 0;
    }
    for (int row = 0; row < shot->rows; row++) {
        uint8_t b0, b1;
        int dest = idx + row * VRAM_STRIDE;
        shift_pair(shot->pix_l, rows[row], &b0, &b1);
        if (dest >= 0 && dest < VRAM_SIZE) {
            if (vram[dest] & b0) {
                hit = 1;
            }
            vram[dest] |= b0;
        }
        if (dest + 1 >= 0 && dest + 1 < VRAM_SIZE) {
            if (vram[dest + 1] & b1) {
                hit = 1;
            }
            vram[dest + 1] |= b1;
        }
    }
    return hit;
}

static void alien_coords(const Rack *rack, uint8_t index, uint8_t *pix_h, uint8_t *pix_l)
{
    uint8_t row = (uint8_t)(index / 11);
    uint8_t col = (uint8_t)(index % 11);
    *pix_l = (uint8_t)(rack->ref_l + row * 0x10);
    *pix_h = (uint8_t)(rack->ref_h + col * 0x10);
}

/* FindInColumn: lowest live alien in column 1-11. */
static int find_in_column(const Rack *rack, uint8_t column, uint8_t *index)
{
    uint8_t col = (uint8_t)(column - 1);
    for (uint8_t row = 0; row < 5; row++) {
        uint8_t at = (uint8_t)(col + row * 11);
        if (rack->alive[at]) {
            *index = at;
            return 1;
        }
    }
    return 0;
}

/* FindColumn / Cnt16s: column of player pix H+8 against rack ref 200A. */
static uint8_t find_column(const Rack *rack, uint8_t target_h)
{
    uint8_t ref = rack->ref_h;
    uint8_t count = 0;
    if (ref >= target_h) {
        count++;
        ref = (uint8_t)(ref + 0x10);
        while (ref & 0x80) {
            count++;
            ref = (uint8_t)(ref + 0x10);
        }
    }
    while (ref < target_h) {
        ref = (uint8_t)(ref + 0x10);
        count++;
    }
    return count;
}

static void reset_roll(AlienShotObj *shot)
{
    shot->status = 0;
    shot->steps = 0;
    shot->use_table = 0;
    shot->skip_or_ptr = 0;
    shot->blow = 0x04;
    shot->spr_lo = 0xEE;
    shot->spr_hi = 0x1C;
    shot->pix_l = 0;
    shot->pix_h = 0;
    shot->rows = 0x03;
    shot->spr_end = 0xF9;
    shot->frames = ROLL_FRAMES;
}

static void reset_plunger(AlienShotObj *shot, uint16_t ptr)
{
    shot->status = 0;
    shot->steps = 0;
    shot->use_table = 0x01;
    shot->skip_or_ptr = ptr;
    shot->blow = 0x04;
    shot->spr_lo = 0xE2;
    shot->spr_hi = 0x1C;
    shot->pix_l = 0;
    shot->pix_h = 0;
    shot->rows = 0x03;
    shot->spr_end = 0xED;
    shot->frames = PLUNGER_FRAMES;
}

static void reset_squiggly(AlienShotObj *shot, uint16_t ptr)
{
    shot->status = 0;
    shot->steps = 0;
    shot->use_table = 0x01;
    shot->skip_or_ptr = ptr;
    shot->blow = 0x04;
    shot->spr_lo = 0xD0;
    shot->spr_hi = 0x1C;
    shot->pix_l = 0;
    shot->pix_h = 0;
    shot->rows = 0x03;
    shot->spr_end = 0xDB;
    shot->frames = SQUIGGLY_FRAMES;
}

static void blow_up(AlienShotObj *shot, uint8_t *vram)
{
    shot->blow--;
    if (shot->blow == 0) {
        erase_shot(shot, vram);
        return;
    }
    if (shot->blow != 0x03) {
        return;
    }
    erase_shot(shot, vram);
    shot->spr_lo = 0xDC;
    shot->spr_hi = 0x1C;
    shot->pix_h = (uint8_t)(shot->pix_h - 2);
    shot->pix_l = (uint8_t)(shot->pix_l - 2);
    shot->rows = 0x06;
    draw_collision(shot, vram);
}

static void alien_shot_end_on_hit(AlienShotObj *shot, Player *player, uint8_t *vram, int vram_hit)
{
    if (shot->pix_l < 0x15) {
        shot->status |= 0x01;
        return;
    }
    if (!vram_hit) {
        return;
    }
    if (shot->pix_l < 0x1E) {
        shot->status |= 0x01;
        return;
    }
    if (player_shot_l_in_kill_band(shot->pix_l)) {
        player_hit_by_alien_shot(player, vram);
    }
    shot->status |= 0x01;
}

void alien_shot_collide_at(AlienShotObj *shot, Player *player, uint8_t *vram)
{
    int hit = draw_collision(shot, vram);
    alien_shot_end_on_hit(shot, player, vram, hit);
}

/* HandleAlienShot after DrawSprCollision (2061) and pix L band tests. */
static void handle_alien_shot(AlienShotObj *shot, AlienShots *shots, const Rack *rack,
                              Player *player, uint8_t other_a, uint8_t other_b, uint8_t beam,
                              uint8_t *vram)
{
    if (shot->status & 0x80) {
        if ((shot->pix_h & 0x80) != beam) {
            return;
        }
        if (shot->status & 0x01) {
            blow_up(shot, vram);
            return;
        }
        shot->steps++;
        erase_shot(shot, vram);
        shot->spr_lo = (uint8_t)(shot->spr_lo + 3);
        if (shot->spr_lo >= shot->spr_end) {
            shot->spr_lo = (uint8_t)(shot->spr_lo - 0x0C);
        }
        shot->pix_l = (uint8_t)(shot->pix_l + shots->delta_l);
        int hit = draw_collision(shot, vram);
        alien_shot_end_on_hit(shot, player, vram, hit);
        return;
    }

    if (!player->shots_ok) {
        return;
    }
    shot->steps = 0;
    if (other_a && shots->reload >= other_a) {
        return;
    }
    if (other_b && shots->reload >= other_b) {
        return;
    }

    uint8_t column;
    if (!shot->use_table) {
        column = find_column(rack, (uint8_t)(player->pix_h + 8));
        if (column >= 0x0C) {
            column = 0x0B;
        }
    } else {
        uint8_t idx = (uint8_t)(shot->skip_or_ptr - 0x1D00);
        column = COL_FIRE[idx];
        shot->skip_or_ptr++;
    }

    uint8_t alien = 0;
    if (!find_in_column(rack, column, &alien)) {
        return;
    }
    uint8_t pix_h, pix_l;
    alien_coords(rack, alien, &pix_h, &pix_l);
    shot->pix_h = (uint8_t)(pix_h + 7);
    shot->pix_l = (uint8_t)(pix_l - 0x0A);
    shot->status |= 0x80;
    shot->steps++;
}

static void game_obj2(AlienShots *shots, const Rack *rack, Player *player, uint8_t beam,
                      uint8_t *vram)
{
    shots->obj2_timer = 0x02;
    if (shots->roll.skip_or_ptr == 0) {
        shots->roll.skip_or_ptr = 0xFFFF;
        return;
    }
    shots->roll.spr_end = 0xF9;
    handle_alien_shot(&shots->roll, shots, rack, player, shots->plunger.steps,
                      shots->squiggly.steps, beam, vram);
    if (shots->roll.blow) {
        return;
    }
    reset_roll(&shots->roll);
}

static void game_obj3(AlienShots *shots, const Rack *rack, Player *player,
                      uint8_t beam, uint8_t *vram)
{
    if (shots->one_alien || shots->shot_sync != 0x01) {
        return;
    }
    shots->plunger.spr_end = 0xED;
    shots->plunger.skip_or_ptr = shots->plunger_ptr;
    handle_alien_shot(&shots->plunger, shots, rack, player, shots->roll.steps,
                      shots->squiggly.steps, beam, vram);
    shots->plunger_ptr = shots->plunger.skip_or_ptr;
    if ((shots->plunger_ptr & 0xFF) >= 0x10) {
        shots->plunger_ptr = (uint16_t)((shots->plunger_ptr & 0xFF00) | 0x00);
        shots->plunger.skip_or_ptr = shots->plunger_ptr;
    }
    if (shots->plunger.blow) {
        return;
    }
    reset_plunger(&shots->plunger, shots->plunger_ptr);
    if (rack->live_count == 1) {
        shots->one_alien = 1;
    }
}

static void game_obj4_squiggly(AlienShots *shots, const Rack *rack, Player *player,
                               uint8_t beam, uint8_t *vram)
{
    shots->squiggly.spr_end = 0xDB;
    shots->squiggly.skip_or_ptr = shots->squiggly_ptr;
    handle_alien_shot(&shots->squiggly, shots, rack, player, shots->plunger.steps,
                      shots->roll.steps, beam, vram);
    shots->squiggly_ptr = shots->squiggly.skip_or_ptr;
    if ((shots->squiggly_ptr & 0xFF) >= 0x15) {
        shots->squiggly_ptr = (uint16_t)((shots->squiggly_ptr & 0xFF00) | 0x06);
        shots->squiggly.skip_or_ptr = shots->squiggly_ptr;
    }
    if (shots->squiggly.blow) {
        return;
    }
    reset_squiggly(&shots->squiggly, shots->squiggly_ptr);
}

static void visit_objects(AlienShots *shots, Saucer *saucer, const Rack *rack, Player *player,
                          uint8_t beam, uint8_t *vram)
{
    if (shots->obj2_timer) {
        shots->obj2_timer--;
    } else {
        game_obj2(shots, rack, player, beam, vram);
    }
    game_obj3(shots, rack, player, beam, vram);
    /* GameObj4: saucer only when 2083 is set, 2056 is 0, and the saucer can fly. */
    if (shots->shot_sync == 0x02 && saucer->start && shots->squiggly.steps == 0 &&
        (saucer->on_screen || rack->live_count >= 8)) {
        saucer_game_obj4(saucer, rack, vram, beam, shots->shot_sync, shots->squiggly.steps);
    } else if (shots->shot_sync == 0x02) {
        game_obj4_squiggly(shots, rack, player, beam, vram);
    }
}

void alien_shots_init(AlienShots *shots)
{
    memset(shots, 0, sizeof *shots);
    shots->obj2_timer = 0x02;
    shots->shot_sync = 0x01;
    shots->reload = 0x30; /* AShotReloadRate at score 0 */
    shots->delta_l = 0xFC; /* mirror 1B7E */
    shots->plunger_ptr = 0x1D00;
    shots->squiggly_ptr = 0x1D06;
    reset_roll(&shots->roll);
    reset_plunger(&shots->plunger, shots->plunger_ptr);
    reset_squiggly(&shots->squiggly, shots->squiggly_ptr);
}

void alien_shots_tick(AlienShots *shots, Saucer *saucer, const Rack *rack, Player *player,
                      uint8_t *vram)
{
    /* ScanLine96: beam 0, objects from 2020. 2080 still holds the previous copy. */
    visit_objects(shots, saucer, rack, player, 0x00, vram);

    /* ScanLine224: copy 2032 to 2080, then the same objects, then TimeToSaucer. */
    shots->shot_sync = shots->obj2_timer;
    visit_objects(shots, saucer, rack, player, 0x80, vram);
    saucer_time(saucer, rack);

    if (rack->live_count < 9) {
        shots->delta_l = 0xFB;
    }
}
