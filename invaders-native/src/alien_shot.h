#pragma once

#include <stdint.h>

#include "player.h"
#include "rack.h"
#include "saucer.h"
#include "screen.h"

/* One alien-shot object. Status bit 7 is active, bit 0 is blowing up. */
typedef struct {
    uint8_t status;    /* 2035 / 2045 / 2055 */
    uint8_t steps;     /* 2036 / 2046 / 2056 */
    uint8_t use_table; /* 2037 / 2047 / 2057 */
    uint16_t skip_or_ptr; /* 2038 rolling skip, or column pointer */
    uint8_t blow;      /* xx0A, mirror 04 */
    uint8_t spr_lo;    /* sprite pointer low */
    uint8_t spr_hi;
    uint8_t pix_l;
    uint8_t pix_h;
    uint8_t rows;
    uint8_t spr_end;   /* last sprite byte, written to 207F */
    const uint8_t *frames; /* 4 frames × 3 rows */
} AlienShotObj;

typedef struct {
    uint8_t obj2_timer; /* 2032 */
    uint8_t shot_sync;  /* 2080 */
    uint8_t reload;     /* 20CF */
    uint8_t delta_l;    /* 207E, mirror FC */
    uint8_t one_alien;  /* 206E */
    uint16_t plunger_ptr; /* 2048 */
    uint16_t squiggly_ptr; /* 2058 */
    AlienShotObj roll;
    AlienShotObj plunger;
    AlienShotObj squiggly;
} AlienShots;

void alien_shots_init(AlienShots *shots);

/* One video frame: ScanLine96 and ScanLine224 object visits, then TimeToSaucer. */
void alien_shots_tick(AlienShots *shots, Saucer *saucer, const Rack *rack, Player *player,
                      uint8_t *vram);

/* DrawSprCollision + HandleAlienShot outcome for an already-positioned active shot. */
void alien_shot_collide_at(AlienShotObj *shot, Player *player, uint8_t *vram);
