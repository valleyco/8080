#pragma once

#include <stdint.h>

#include "player.h"
#include "rack.h"
#include "saucer.h"
#include "score.h"
#include "screen.h"

struct Game;

/* ROM mirror 1B20: timer 00 00, handler GameObj1, status 2025=00,
 * sprite 1C90, pix L 28, pix H 30, 1 row, delta 04, fire bounce 00. */
typedef struct Shot {
    uint8_t status;     /* 2025 */
    uint8_t blow_timer; /* 2026 */
    uint8_t pix_l;      /* 2029 */
    uint8_t pix_h;      /* 202A */
    uint8_t rows;       /* 202B */
    uint8_t delta_l;    /* 202C */
    uint8_t fire_bounce;/* 202D */
    uint8_t shot_count; /* 208F low byte */
    uint8_t saucer_scr_idx; /* 208D index into SaucerScrTab (wrap at 15) */
    uint8_t exploding;  /* sprite 1C91 after status 3 draws ShotExploding */
    uint8_t hit_pending;/* 2002 after DrawSprCollision in MovePlyShot */
} Shot;

void saucer_on_player_shot_hit(Saucer *saucer, const Shot *shot, GameScore *score);

void shot_init(Shot *shot);

/* One 60 Hz frame: GameObj1×2 (CompYToBeam), PlrFireOrDemo, PlayerShotHit (L_081F). */
void shot_tick(Shot *shot, const Player *player, Saucer *saucer, Rack *rack, uint8_t *vram,
              int fire, GameScore *score, struct Game *game);

/* Clear in-flight player shot when 2015 is not FF (DESC death clears shots). */
void shot_cancel_for_player_hit(Shot *shot, uint8_t *vram);
