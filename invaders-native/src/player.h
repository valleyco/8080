#pragma once

#include <stdint.h>

#include "screen.h"

/* ROM mirror 1B10: timer 2010=00/2011=80, handler GameObj0, alive FF,
 * sprite 1C60, pix L 20, pix H 30, 16 rows. */
typedef struct {
    uint8_t timer_lo; /* 2010 */
    uint8_t timer_hi; /* 2011 */
    uint8_t alive;    /* 2015, FF while the ship can move */
    uint8_t pix_l;    /* 201A */
    uint8_t pix_h;    /* 201B */
    uint8_t rows;     /* 201C */
    uint8_t shots_ok; /* 2069, set after 206A counts down from 30 */
    uint8_t fire_delay; /* 206A, mirror 1B6A = 30 */
    uint8_t lives;    /* 21FF stash for player 1 in play slice */
    uint8_t die_timer; /* frames of DrawPlayerDie before RemoveShip / respawn */
    uint8_t die_toggle; /* 2015 bit0 while dying: PlrBlowupSprites frame */
    uint8_t invasion_death; /* L_16E6: RemoveShip must not respawn before L_16C9 */
} Player;

#define PLAYER_ALIVE_OK 0xFF /* 2015 while the ship can move */
#define PLAYER_LIVES_DEFAULT 3
#define PLAYER_DEATH_TICKS 0x30 /* L_0A3C isrDelay half-second hold uses 0x30 */

void player_init(Player *player);

/* HandleAlienShot: VRAM hit with 1E <= shot L < 27 clears 2015 (SUB A / STA 2015). */
int player_shot_l_in_kill_band(uint8_t shot_pix_l);

void player_hit_by_alien_shot(Player *player, uint8_t *vram);

/* 21FF reserve count for DrawNumShips (active ship is not shown in the hold). */
int player_lives_reserve_count(const Player *player);

/* DrawNumShips reserve column; count is stash (lives minus active ship). */
void player_draw_lives_hold_count(uint8_t *vram, int reserve_count);

/* Redraw side ship icons from RemoveShip / DrawNumShips. */
void player_draw_lives_hold(uint8_t *vram, const Player *player);

/* One ScanLine224 player-object visit. right/left are port 1 bits 6 and 5. */
void player_tick(Player *player, uint8_t *vram, int right, int left);
