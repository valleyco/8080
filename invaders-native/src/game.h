#pragma once

#include <stdint.h>

#include "alien_shot.h"
#include "player.h"
#include "rack.h"
#include "saucer.h"
#include "score.h"
#include "shields.h"
#include "shot.h"

/* ROM 20EF: 0 = attract/demo, nonzero = play. */
#define GAME_MODE_ATTRACT 0
#define GAME_MODE_PLAY    1

#define GAME_CREDITS_MAX 0x99

/* IN 01 (emu port 1): bit0=coin, bit1=P2 start, bit2=P1 start. */
#define GAME_PORT1_COIN 0x01
#define GAME_PORT1_P2_START 0x02
#define GAME_PORT1_P1_START 0x04

/* L_16C9 TwoSecDelay before ClearPlayField (60 Hz). */
#define GAME_OVER_HOLD_FRAMES 120

typedef struct Game {
    uint8_t mode;
    uint8_t credits; /* 20EB BCD */
    uint8_t two_players; /* 20CE */
    uint8_t active_player; /* 2067: 0x21 = P1, 0x22 = P2 */
    uint8_t invasion_applied;
    uint8_t over_active;
    uint8_t over_timer;
    ShieldBank shields_p1; /* RAM 2142 */
    ShieldBank shields_p2; /* RAM 2242 */
} Game;

typedef struct GameBoot {
    Player *player;
    Rack *rack;
    Saucer *saucer;
    Shot *shot;
    AlienShots *alien_shots;
    GameScore *score;
    uint8_t *vram;
} GameBoot;

void game_init(Game *game);

int game_play_active(const Game *game);

int game_attract_active(const Game *game);

/* Coin / start while 20EF=0 (demo ISR splash not implemented). */
void game_attract_input(Game *game, const GameBoot *boot, int port1, int port1_prev);

void game_start_new_game(Game *game, const GameBoot *boot, int two_player);

/* RestoreShields1/2 for the active player (L_0804). */
void game_restore_active_shields(const Game *game, uint8_t *vram);

/* Round end + attract hold; attract_input runs when mode is attract. */
void game_tick(Game *game, const GameBoot *boot, Shot *shot);

/* Harness: bump 20EB like coin insert (DAA, cap 99). */
void game_add_credit(Game *game, const GameBoot *boot);