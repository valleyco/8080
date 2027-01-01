#pragma once

#include <stdint.h>

#include "screen.h"

/* ROM mirror 1B00: wait 1, index 0, frame 0, delta 2008=2, ref 3878. */
#define RACK_INDEX_WRAP 0x37 /* CursorNextAlien CPI 0x37 */
#define RACK_DOWN_DELTA 0xF8 /* ROM mirror 1B0E, added to 2009 on a bump */
#define RACK_INVASION_L 0x28 /* CursorNextAlien CPI 0x28 / JC */
/* Full-row uint8 wrap when column 10 is live (GetAlienCoords ref_h + 0xA0). */
#define RACK_REF_H_FULL_ROW_MAX 0x5F
#define RACK_REF_H_FULL_ROW_MIN 0x18
/* Narrow fleet: bump when ref_h + min/max live column reaches playfield edge. */
#define RACK_REF_H_RIGHT_EDGE 0xD8
#define RACK_REF_H_LEFT_EDGE 0x38

typedef struct {
    uint8_t alive[55];
    uint8_t drawn[55];
    uint8_t drawn_h[55];
    uint8_t drawn_l[55];
    uint8_t ref_l;     /* 2009 */
    uint8_t ref_h;     /* 200A */
    uint8_t delta_l;   /* 2007, consumed by MoveRefAlien */
    uint8_t delta_h;   /* 2008 */
    uint8_t direction; /* 200D: 0 right, 1 left */
    uint8_t index;     /* 2006 */
    uint8_t frame;     /* 2005 */
    uint8_t row;       /* 2004 */
    uint8_t wait;      /* 2000 */
    uint8_t pos_l;     /* 200B */
    uint8_t pos_h;     /* 200C */
    uint8_t player_ok; /* 2068 */
    uint8_t invaded;
    uint8_t live_count; /* 2082 */
    uint8_t alien_exploding;   /* 2002: MovePlyShot collision gate for PlayerShotHit */
    uint8_t explode_timer;     /* 2003 */
    uint8_t explode_pix_h;     /* 2064 */
    uint8_t explode_pix_l;
} Rack;

void rack_init(Rack *rack);

/* ScanLine96: advance cursor when waitOnDraw is clear (exported for harness). */
void rack_cursor_next(Rack *rack);

/* ScanLine224 DrawAlien; returns 1 when expAlienTimer finished (L_1545). */
int rack_draw_alien(Rack *rack, uint8_t *vram);

/* One 1/60 s: cursor_next, draw_alien, CountAliens. */
int rack_tick(Rack *rack, uint8_t *vram);

/* PlyrShotAndBump: probe edge columns 0x3EA4 / 0x2524 (L_15C5), set 2007/2008/200D. */
void rack_bump(Rack *rack, const uint8_t *vram);

/* Clear one rack row and erase those aliens at the HL where they were last drawn. */
void rack_remove_row(Rack *rack, uint8_t *vram, int row);

int rack_live_count(const Rack *rack);

/* FindRow / FindColumn / GetAlienStatPtr (col is 1-based). */
int rack_find_row(const Rack *rack, uint8_t target_pix_l);
int rack_find_column_1based(const Rack *rack, uint8_t target_pix_h);
int rack_alien_index_from_grid(int row, int col_1based);

void rack_alien_coords(const Rack *rack, int index, uint8_t *pix_h, uint8_t *pix_l);

void rack_kill_alien(Rack *rack, uint8_t *vram, int index);

void rack_clear_hit_gate(Rack *rack);

void rack_erase_explosion_sprite(Rack *rack, uint8_t *vram);

/* After scene_attract_draw_rack: mark every live slot drawn at GetAlienCoords HL. */
void rack_note_scene_drawn(Rack *rack);
