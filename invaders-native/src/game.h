#pragma once

#include <stdint.h>

#include "player.h"
#include "rack.h"
#include "shot.h"

/* ROM 20EF: 0 = attract/demo, nonzero = play. */
#define GAME_MODE_ATTRACT 0
#define GAME_MODE_PLAY    1

/* L_16C9 TwoSecDelay before ClearPlayField (60 Hz). */
#define GAME_OVER_HOLD_FRAMES 120

typedef struct Game {
    uint8_t mode;
    uint8_t invasion_applied;
    uint8_t over_active;
    uint8_t over_timer;
} Game;

void game_init(Game *game);

int game_play_active(const Game *game);

/* Round end: invasion (206D) or RemoveShip with lives=0 → L_16C9 banner, then attract (20EF=0). */
void game_tick(Game *game, Player *player, Rack *rack, Shot *shot, uint8_t *vram);