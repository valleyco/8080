#include "player.h"

#include <string.h>

#include "render.h"
#include "sprites.h"

/* DrawSimpSprite after ReadDesc(2018) and ConvToScr. One byte per row. */
static void draw_player(const Player *player, uint8_t *vram)
{
    int idx = vram_index_pixel(player->pix_h, player->pix_l);
    if (idx < 0) {
        return;
    }
    vram_blit_simple(vram, (uint16_t)(VRAM_BASE + idx), spr_player_ship_data, player->rows, 1, 0);
}

/* RunGameObjs L_0277: decrement the word at 2010/2011. 2011 is the high byte. */
static int timer_pending(Player *player)
{
    if (player->timer_lo == 0 && player->timer_hi == 0) {
        return 0;
    }
    if (player->timer_hi) {
        player->timer_hi--;
    } else {
        player->timer_lo--;
        player->timer_hi = 0xFF;
    }
    return 1;
}

void player_init(Player *player)
{
    memset(player, 0, sizeof *player);
    /* CopyRAMMirror 1B10. */
    player->timer_lo = 0x00;
    player->timer_hi = 0x80;
    player->alive = 0xFF;
    player->pix_l = 0x20;
    player->pix_h = 0x30;
    player->rows = 0x10;
    /* Mirror 1B68/1B69/1B6A: 2068=01, 2069=00, 206A=30. */
    player->shots_ok = 0x00;
    player->fire_delay = 0x30;
}

void player_tick(Player *player, uint8_t *vram, int right, int left)
{
    if (player->alive != 0xFF) {
        return;
    }
    if (timer_pending(player)) {
        return;
    }

    /* GameObj0: while 2069 is 0, DCR 206A. When 206A reaches 0, 2069 becomes 1. */
    if (!player->shots_ok) {
        player->fire_delay--;
        if (player->fire_delay == 0) {
            player->shots_ok = 1;
        }
    }

    /* GameObj0: two RLC then right, one more RLC then left. Right wins if both are set. */
    if (right) {
        if (player->pix_h != 0xD9) {
            player->pix_h++;
        }
    } else if (left) {
        if (player->pix_h != 0x30) {
            player->pix_h--;
        }
    }

    draw_player(player, vram);
}
