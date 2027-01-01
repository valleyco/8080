#pragma once

#include <stdint.h>

#include "rack.h"
#include "score.h"
#include "screen.h"

/* ROM mirror 1B80: sprite 1D64, pix L D0, pix H 29, 18 rows, delta 02, timer 0600. */
typedef struct {
    uint8_t shot_sync;   /* 2080, copied from 2032 on ScanLine224 */
    uint8_t obj2_timer;  /* 2032 */
    uint8_t start;       /* 2083 */
    uint8_t on_screen;   /* 2084 */
    uint8_t hit;         /* 2085 */
    uint8_t blow_timer;  /* 2099 countdown while SpriteSaucerExp runs */
    uint8_t pix_l;       /* 2089 */
    uint8_t pix_h;       /* 208A */
    uint8_t rows;        /* 208B */
    uint8_t delta_h;     /* 208C */
    uint16_t timer;      /* 2091 */
    uint8_t squiggly;    /* 2056 */
} Saucer;

void saucer_init(Saucer *saucer);

/* One video frame: ScanLine96 GameObj4, ScanLine224 copy 2032→2080, GameObj4, TimeToSaucer. */
void saucer_tick(Saucer *saucer, const Rack *rack, uint8_t *vram);

/* EndOfBlowup: if 2084 is 0, odd 208F starts H 29 delta +2, even starts H E0 delta -2. */
void saucer_arm_next(Saucer *saucer, uint8_t shot_count);

/* GameObj4 saucer path. shot_sync is 2080. squiggly is 2056. */
void saucer_game_obj4(Saucer *saucer, const Rack *rack, uint8_t *vram, uint8_t beam,
                      uint8_t shot_sync, uint8_t squiggly);

void saucer_time(Saucer *saucer, const Rack *rack);

uint32_t saucer_score_points_for_index(uint8_t idx);
