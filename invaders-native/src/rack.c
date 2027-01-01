#include "rack.h"

#include <string.h>

#include "alien_sprite.h"
#include "render.h"

/* Cnt16s / WrapRef: count 16 px steps from ref toward target (invaders.asm). */
static uint8_t rack_cnt16s(uint8_t ref, uint8_t target, uint8_t *ref_out)
{
    uint8_t count = 0;
    if (ref >= target) {
        count++;
        ref = (uint8_t)(ref + 0x10);
        while (ref & 0x80) {
            count++;
            ref = (uint8_t)(ref + 0x10);
        }
    }
    for (;;) {
        if (ref >= target) {
            break;
        }
        ref = (uint8_t)(ref + 0x10);
        count++;
    }
    *ref_out = ref;
    return count;
}

int rack_find_row(const Rack *rack, uint8_t target_pix_l)
{
    uint8_t ref = rack->ref_l;
    uint8_t c = rack_cnt16s(ref, target_pix_l, &ref);
    if (c == 0) {
        return -1;
    }
    return (int)c - 1;
}

int rack_find_column_1based(const Rack *rack, uint8_t target_pix_h)
{
    uint8_t ref = rack->ref_h;
    return (int)rack_cnt16s(ref, target_pix_h, &ref);
}

int rack_alien_index_from_grid(int row, int col_1based)
{
    if (row < 0 || row > 4 || col_1based < 1 || col_1based > 11) {
        return -1;
    }
    return row * 11 + (col_1based - 1);
}

void rack_clear_hit_gate(Rack *rack)
{
    rack->alien_exploding = 0;
}

/* GetAlienCoords: L = 2009 + row*16, H = 200A + col*16, row = index/11. */
static void alien_coords(const Rack *rack, uint8_t index, uint8_t *pix_h, uint8_t *pix_l, uint8_t *row)
{
    uint8_t r = (uint8_t)(index / 11);
    uint8_t col = (uint8_t)(index % 11);
    *row = r;
    *pix_l = (uint8_t)(rack->ref_l + r * 0x10);
    *pix_h = (uint8_t)(rack->ref_h + col * 0x10);
}

void rack_alien_coords(const Rack *rack, int index, uint8_t *pix_h, uint8_t *pix_l)
{
    uint8_t row;
    alien_coords(rack, (uint8_t)index, pix_h, pix_l, &row);
    (void)row;
}

/* EraseSimpleSprite: CnvtPixNumber, then clear two VRAM bytes for 16 rows. */
static void erase_alien(uint8_t *vram, uint8_t pix_h, uint8_t pix_l)
{
    int idx = vram_index_pixel(pix_h, pix_l);
    if (idx < 0) {
        return;
    }
    for (int row = 0; row < 16; row++) {
        int dest = idx + row * VRAM_STRIDE;
        if (dest >= 0 && dest < VRAM_SIZE) {
            vram[dest] = 0;
        }
        if (dest + 1 >= 0 && dest + 1 < VRAM_SIZE) {
            vram[dest + 1] = 0;
        }
    }
}

static void count_aliens(Rack *rack)
{
    uint8_t n = 0;
    for (int i = 0; i < 55; i++) {
        if (rack->alive[i]) {
            n++;
        }
    }
    rack->live_count = n;
}

/* MoveRefAlien. Returns 0 when D reaches 0 and CursorNextAlien must unwind. */
static int move_ref_alien(Rack *rack, uint8_t *d)
{
    *d = (uint8_t)(*d - 1);
    if (*d == 0) {
        return 0;
    }
    rack->index = 0;
    uint8_t drop = rack->delta_l;
    rack->delta_l = 0;
    rack->ref_l = (uint8_t)(rack->ref_l + drop);
    rack->ref_h = (uint8_t)(rack->ref_h + rack->delta_h);
    rack->frame = (uint8_t)((rack->frame + 1) & 1);
    return 1;
}

/* AExplodeTime: DCR 2003; RNZ without clearing 2000. Timer 0 → erase 2064, L_154A clears 2002. */
static int draw_alien(Rack *rack, uint8_t *vram)
{
    if (rack->explode_timer > 0) {
        rack->explode_timer--;
        if (rack->explode_timer > 0) {
            return 0;
        }
        rack_erase_explosion_sprite(rack, vram);
        rack->alien_exploding = 0;
        return 1;
    }

    if (rack->alive[rack->index] == 1) {
        const Sprite *spr = alien_sprite_for_row(rack->row, rack->frame);
        if (spr) {
            vram_blit_shifted(vram, rack->pos_h, rack->pos_l, spr->data, spr->height_px);
            rack->drawn[rack->index] = 1;
            rack->drawn_h[rack->index] = rack->pos_h;
            rack->drawn_l[rack->index] = rack->pos_l;
        }
    }
    rack->wait = 0;
    return 0;
}

/* CursorNextAlien: skip dead slots, wrap at 0x37, store the next live HL. */
void rack_cursor_next(Rack *rack)
{
    if (!rack->player_ok || rack->wait) {
        return;
    }

    uint8_t d = 2; /* MVI D,0x02: two empty wraps abort the cursor */
    uint8_t a = rack->index;
    for (;;) {
        a = (uint8_t)(a + 1);
        if (a == RACK_INDEX_WRAP) {
            if (!move_ref_alien(rack, &d)) {
                return;
            }
            a = 0;
        }
        if (rack->alive[a] == 1) {
            uint8_t pix_h, pix_l, row;
            rack->index = a;
            alien_coords(rack, a, &pix_h, &pix_l, &row);
            rack->pos_h = pix_h;
            rack->pos_l = pix_l;
            if (pix_l < RACK_INVASION_L) {
                rack->invaded = 1;
                rack->player_ok = 0;
                rack->wait = 0;
                return;
            }
            rack->row = row;
            rack->wait = 1;
            return;
        }
    }
}

/* Extents of live grid columns (0..10). Used when bunker probes miss eroded edges. */
static int rack_min_live_col(const Rack *rack)
{
    int min_c = 11;
    for (int i = 0; i < 55; i++) {
        if (rack->alive[i]) {
            int c = i % 11;
            if (c < min_c) {
                min_c = c;
            }
        }
    }
    return min_c <= 10 ? min_c : -1;
}

static int rack_max_live_col(const Rack *rack)
{
    int max_c = -1;
    for (int i = 0; i < 55; i++) {
        if (rack->alive[i]) {
            int c = i % 11;
            if (c > max_c) {
                max_c = c;
            }
        }
    }
    return max_c;
}

/* ROM has only L_15C5 probes; fallback when bunkers no longer hit. Full 11 columns keep the
 * ref_h > 0x5F uint8 wrap guard; narrow fleets use rightmost live column vs playfield edge. */
static int ref_h_past_right_extent(const Rack *rack)
{
    int max_c = rack_max_live_col(rack);
    if (max_c < 0) {
        return 0;
    }
    if (max_c >= 10) {
        return rack->ref_h > RACK_REF_H_FULL_ROW_MAX;
    }
    unsigned right_edge = (unsigned)rack->ref_h + (unsigned)(max_c * 0x10) + 8;
    return right_edge >= RACK_REF_H_RIGHT_EDGE;
}

static int ref_h_past_left_extent(const Rack *rack)
{
    int min_c = rack_min_live_col(rack);
    if (min_c < 0) {
        return 0;
    }
    if (min_c <= 0) {
        return rack->ref_h < RACK_REF_H_FULL_ROW_MIN;
    }
    unsigned left_edge = (unsigned)rack->ref_h + (unsigned)(min_c * 0x10);
    return left_edge <= RACK_REF_H_LEFT_EDGE;
}

/* RackBump L_15C5: 23 VRAM bytes, carry set if any byte is nonzero. */
static int edge_hit(const uint8_t *vram, uint16_t screen_hl)
{
    for (int i = 0; i < 0x17; i++) {
        uint16_t hl = (uint16_t)(screen_hl + i);
        int idx = vram_index_screen((uint8_t)(hl >> 8), (uint8_t)(hl & 0xFF));
        if (idx >= 0 && vram[idx] != 0) {
            return 1;
        }
    }
    return 0;
}

void rack_bump(Rack *rack, const uint8_t *vram)
{
    if (rack->direction == 0) {
        if (!edge_hit(vram, 0x3EA4) && !ref_h_past_right_extent(rack)) {
            return;
        }
        rack->delta_h = 0xFE;
        rack->direction = 1;
    } else {
        if (!edge_hit(vram, 0x2524) && !ref_h_past_left_extent(rack)) {
            return;
        }
        rack->delta_h = (rack->live_count == 1) ? 0x03 : 0x02;
        rack->direction = 0;
    }
    rack->delta_l = RACK_DOWN_DELTA;
}

void rack_init(Rack *rack)
{
    memset(rack, 0, sizeof *rack);
    for (int i = 0; i < 55; i++) {
        rack->alive[i] = 1;
    }
    /* CopyRAMMirror 1B00 and InitRack / NewGame HL 0x3878. */
    rack->wait = 1;
    rack->ref_l = 0x78;
    rack->ref_h = 0x38;
    rack->pos_l = 0x78;
    rack->pos_h = 0x38;
    rack->delta_h = 0x02;
    rack->player_ok = 1;
    count_aliens(rack);
}

int rack_draw_alien(Rack *rack, uint8_t *vram)
{
    return draw_alien(rack, vram);
}

int rack_tick(Rack *rack, uint8_t *vram)
{
    /* One 1/60 s frame: ScanLine96 cursor, ScanLine224 DrawAlien (game-core §1). */
    rack_cursor_next(rack);
    int explosion_done = draw_alien(rack, vram);
    count_aliens(rack);
    return explosion_done;
}

void rack_remove_row(Rack *rack, uint8_t *vram, int row)
{
    if (row < 0 || row > 4) {
        return;
    }
    for (int col = 0; col < 11; col++) {
        int idx = row * 11 + col;
        rack->alive[idx] = 0;
        if (rack->drawn[idx]) {
            erase_alien(vram, rack->drawn_h[idx], rack->drawn_l[idx]);
            rack->drawn[idx] = 0;
        }
    }
    count_aliens(rack);
}

int rack_live_count(const Rack *rack)
{
    return rack->live_count;
}

void rack_kill_alien(Rack *rack, uint8_t *vram, int index)
{
    if (index < 0 || index >= 55) {
        return;
    }
    rack->alive[index] = 0;
    if (rack->drawn[index]) {
        erase_alien(vram, rack->drawn_h[index], rack->drawn_l[index]);
        rack->drawn[index] = 0;
    } else {
        uint8_t pix_h, pix_l;
        rack_alien_coords(rack, index, &pix_h, &pix_l);
        erase_alien(vram, pix_h, pix_l);
    }
    count_aliens(rack);
}

void rack_note_scene_drawn(Rack *rack)
{
    for (int i = 0; i < 55; i++) {
        if (rack->alive[i]) {
            rack->drawn[i] = 1;
            rack_alien_coords(rack, i, &rack->drawn_h[i], &rack->drawn_l[i]);
        }
    }
}

void rack_erase_explosion_sprite(Rack *rack, uint8_t *vram)
{
    int idx = vram_index_pixel(rack->explode_pix_h, rack->explode_pix_l);
    if (idx < 0) {
        return;
    }
    for (int row = 0; row < 0x10; row++) {
        int dest = idx + row * VRAM_STRIDE;
        if (dest >= 0 && dest < VRAM_SIZE) {
            vram[dest] = 0;
        }
        if (dest + 1 >= 0 && dest + 1 < VRAM_SIZE) {
            vram[dest + 1] = 0;
        }
    }
}
