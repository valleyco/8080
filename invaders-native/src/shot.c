#include "shot.h"

#include <string.h>

#include "rack.h"
#include "render.h"
#include "saucer.h"
#include "scene_attract.h"
#include "sprites.h"

static const Sprite *sprite_by_id(const char *want)
{
    for (size_t i = 0; i < sprite_catalog_count; i++) {
        if (strcmp(sprite_catalog[i].id, want) == 0) {
            return &sprite_catalog[i];
        }
    }
    return NULL;
}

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

/* Rack cell under the shot (PlayerShotHit adds 6 to L before FindRow). Returns -1 if outside. */
static int shot_rack_index(const Rack *rack, uint8_t shot_l, uint8_t shot_h)
{
    uint8_t adj_l = (uint8_t)(shot_l + 0x06);
    if (rack->ref_l < 0x90 && rack->ref_l >= adj_l) {
        return -1;
    }
    int row = rack_find_row(rack, adj_l);
    int col = rack_find_column_1based(rack, shot_h);
    if (row < 0 || col < 1) {
        return -1;
    }
    return rack_alien_index_from_grid(row, col);
}

static void collision_byte(uint8_t *vram, int dest, uint8_t mask, int *hit)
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

/* MovePlyShot → DrawSprCollision (invaders.asm): overlap → 2061, then STA 2002.
 * ROM ORA M always; CopyShields VRAM also notched here for visible bunker damage. */
static int draw_shot_collision(const Shot *shot, uint8_t *vram)
{
    uint8_t shift_amount = (uint8_t)(shot->pix_l & 7);
    int idx = vram_index_pixel(shot->pix_h, shot->pix_l);
    const uint8_t *rows = shot_sprite(shot);
    int hit = 0;
    if (idx < 0) {
        return 0;
    }
    uint16_t reg = 0;
    for (int row = 0; row < shot->rows; row++) {
        int dest = idx + row * VRAM_STRIDE;
        reg = (uint16_t)((reg >> 8) | ((uint16_t)rows[row] << 8));
        uint8_t b0 = (uint8_t)(reg >> (8 - shift_amount));
        reg = (uint16_t)(reg >> 8);
        uint8_t b1 = (uint8_t)(reg >> (8 - shift_amount));
        collision_byte(vram, dest, b0, &hit);
        collision_byte(vram, dest + 1, b1, &hit);
    }
    return hit;
}

static void erase_shot(const Shot *shot, uint8_t *vram)
{
    erase_shifted(vram, shot->pix_h, shot->pix_l, shot_sprite(shot), shot->rows);
}

static void advance_saucer_score_tab(Shot *shot)
{
    shot->saucer_scr_idx++;
    if (shot->saucer_scr_idx >= 15) {
        shot->saucer_scr_idx = 0;
    }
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
    advance_saucer_score_tab(shot);
    saucer_arm_next(saucer, shot->shot_count);
}

/* GameObj1. CompYToBeam lets this object run once per frame on the matching ISR. */
static void game_obj1(Shot *shot, const Player *player, Saucer *saucer, Rack *rack, uint8_t *vram)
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
        /* MovePlyShot: erase, 2029 += 202C, DrawSprCollision; STA 2002 if 2061 set. */
        erase_shot(shot, vram);
        shot->pix_l = (uint8_t)(shot->pix_l + shot->delta_l);
        int overlap = draw_shot_collision(shot, vram);
        int index = shot_rack_index(rack, shot->pix_l, shot->pix_h);
        int grid = index >= 0 && rack->alive[index] && rack->drawn[index];
        if (overlap || grid) {
            shot->hit_pending = 1;
            rack->alien_exploding = 1;
        }
        return;
    }
    if (shot->status == 0x05) {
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

static void shot_hit_other(Shot *shot, Rack *rack)
{
    shot->status = 0x03;
    rack_clear_hit_gate(rack);
    shot->hit_pending = 0;
}

/* PlayerShotHit: miss at top, saucer band, rack grid, alien kill + explosion timer. */
static void player_shot_hit(Shot *shot, Rack *rack, Saucer *saucer, uint8_t *vram, GameScore *score)
{
    if (shot->status == 0x05) {
        return;
    }
    if (shot->status != 0x02) {
        return;
    }

    uint8_t yr = shot->pix_l;
    if (yr >= 0xD8) {
        shot_hit_other(shot, rack);
        return;
    }
    if (!rack->alien_exploding) {
        return;
    }

    /* L_1579: needs 2002; 2029 >= CE → 2085=1, L_1545 status 04 (not L_1530 blow-up). */
    if (yr >= 0xCE) {
        saucer_on_player_shot_hit(saucer, shot, score);
        erase_shot(shot, vram);
        shot->status = 0x04;
        rack_clear_hit_gate(rack);
        shot->hit_pending = 0;
        return;
    }

    uint8_t adj_l = (uint8_t)(yr + 0x06);
    if (rack->ref_l < 0x90) {
        if (rack->ref_l >= adj_l) {
            shot_hit_other(shot, rack);
            return;
        }
    }

    int row = rack_find_row(rack, adj_l);
    int col = rack_find_column_1based(rack, shot->pix_h);
    int index = rack_alien_index_from_grid(row, col);

    if (row < 0 || col < 1 || index < 0 || !rack->alive[index]) {
        shot_hit_other(shot, rack);
        return;
    }

    uint8_t pix_h, pix_l;
    rack_alien_coords(rack, index, &pix_h, &pix_l);

    shot->status = 0x05;
    rack_kill_alien(rack, vram, index);
    rack->explode_pix_h = pix_h;
    rack->explode_pix_l = pix_l;
    rack->explode_timer = 0x10;

    const Sprite *boom = sprite_by_id("alien_explode");
    if (boom) {
        vram_blit_shifted(vram, pix_h, pix_l, boom->data, boom->height_px);
    }
    erase_shot(shot, vram);
}

static void alien_explosion_tick(Shot *shot, Rack *rack, uint8_t *vram)
{
    if (rack->explode_timer == 0) {
        return;
    }
    rack->explode_timer--;
    if (rack->explode_timer != 0) {
        return;
    }
    rack_erase_explosion_sprite(rack, vram);
    rack_clear_hit_gate(rack);
    if (shot->status == 0x05) {
        shot->status = 0x04;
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
    shot->hit_pending = 0;
}

void shot_cancel_for_player_hit(Shot *shot, uint8_t *vram)
{
    if (shot->status == 0x00) {
        return;
    }
    if (shot->status == 0x02 || shot->status == 0x03 || shot->status == 0x05) {
        erase_shot(shot, vram);
    }
    uint8_t count = shot->shot_count;
    shot_init(shot);
    shot->shot_count = count;
}

void shot_tick(Shot *shot, const Player *player, Saucer *saucer, Rack *rack, uint8_t *vram, int fire,
              GameScore *score)
{
    if (player->alive != PLAYER_ALIVE_OK) {
        shot_cancel_for_player_hit(shot, vram);
        rack_clear_hit_gate(rack);
        return;
    }
    game_obj1(shot, player, saucer, rack, vram);
    plr_fire(shot, player, fire);
    player_shot_hit(shot, rack, saucer, vram, score);
    alien_explosion_tick(shot, rack, vram);
}
