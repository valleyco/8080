#include "demo.h"

#include "game.h"
#include "player.h"
#include "shot.h"

/* invaders.asm DemoCommands */
static const uint8_t demo_commands[DEMO_CMD_COUNT] = {
    0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x02, 0x01, 0x00, 0x02, 0x01, 0x00,
};

void demo_reset_cmd_ptr(Game *game)
{
    game->demo_cmd_idx = 0;
    game->next_demo_cmd = demo_commands[0];
}

void demo_plr_fire(Game *game, Shot *shot, const Player *player)
{
    if (player->alive != PLAYER_ALIVE_OK) {
        return;
    }
    if (player->timer_lo != 0 || player->timer_hi != 0) {
        return;
    }
    if (shot->status != 0) {
        return;
    }
    shot->status = 0x01;
    shot->fire_bounce = 0;

    uint8_t idx = (uint8_t)((game->demo_cmd_idx + 1) % DEMO_CMD_COUNT);
    game->demo_cmd_idx = idx;
    game->next_demo_cmd = demo_commands[idx];
}

void demo_player_inputs(const Game *game, int *right, int *left)
{
    int r = 0;
    int l = 0;
    uint8_t cmd = game->next_demo_cmd;
    if (cmd == 0x01) {
        r = 1;
    } else if (cmd == 0x02) {
        l = 1;
    }
    if (right) {
        *right = r;
    }
    if (left) {
        *left = l;
    }
}