#pragma once

#include <stdint.h>

#include "player.h"
#include "shot.h"

typedef struct Game Game;

/* ROM 20C1 ISRSplTasks bit0: SplashDemo → silent L_0B71 play while 20EF=0. */
#define ISR_SPLASH_TASK_DEMO 0x01

/* DemoCommands @ 1F74; pointer walks 1F74..1F7E then wraps to 1F74. */
#define DEMO_CMD_COUNT 12

/* Attract with numCoins=0: MessageCoin (L_0B89) then L_0B4A demo after splash (splash ISR deferred). */
#define GAME_ATTRACT_INSERT_COIN 0
#define GAME_ATTRACT_DEMO_PLAY   1

/* Frames on INSERT COIN before L_0B4A (no L_0AEA title animation yet). */
#define GAME_ATTRACT_DEMO_DELAY_FRAMES 120

void demo_reset_cmd_ptr(Game *game);

/* PlrFireOrDemo L_1652: 2025=1; advance 20ED and set 201D for GameObj0. */
void demo_plr_fire(Game *game, Shot *shot, const Player *player);

/* GameObj0 when gameMode=0: decode 201D — 01 right, 02 left, 00 hold. */
void demo_player_inputs(const Game *game, int *right, int *left);