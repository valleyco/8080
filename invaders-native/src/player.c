#include "player.h"

#include <string.h>

#include "render.h"
#include "scene_attract.h"
#include "sprites.h"

/* DrawSimpSprite after ReadDesc(2018) and ConvToScr. One byte per row. */
static void erase_player(const Player *player, uint8_t *vram)
{
    int idx = vram_index_pixel(player->pix_h, player->pix_l);
    if (idx < 0) {
        return;
    }
    for (int row = 0; row < player->rows; row++) {
        int dest = idx + row * VRAM_STRIDE;
        if (dest >= 0 && dest < VRAM_SIZE) {
            vram[dest] = 0;
        }
    }
}

static void draw_player(const Player *player, uint8_t *vram)
{
    int idx = vram_index_pixel(player->pix_h, player->pix_l);
    if (idx < 0) {
        return;
    }
    vram_blit_simple(vram, (uint16_t)(VRAM_BASE + idx), spr_player_ship_data, player->rows, 1, 0);
}

int player_shot_l_in_kill_band(uint8_t shot_pix_l)
{
    return shot_pix_l >= 0x1E && shot_pix_l < 0x27;
}

static void erase_player_sprite(const Player *player, uint8_t *vram, int rows)
{
    int idx = vram_index_pixel(player->pix_h, player->pix_l);
    if (idx < 0) {
        return;
    }
    for (int row = 0; row < rows; row++) {
        int dest = idx + row * VRAM_STRIDE;
        if (dest >= 0 && dest < VRAM_SIZE) {
            vram[dest] = 0;
        }
    }
}

static void draw_player_die(const Player *player, uint8_t *vram)
{
    int idx = vram_index_pixel(player->pix_h, player->pix_l);
    if (idx < 0) {
        return;
    }
    vram_blit_simple(vram, (uint16_t)(VRAM_BASE + idx), spr_player_explode_data,
                     player->rows, 1, 0);
}

static void respawn_player(Player *player, uint8_t *vram)
{
    player->alive = PLAYER_ALIVE_OK;
    player->die_timer = 0;
    player->die_toggle = 0;
    player->pix_l = 0x20;
    player->pix_h = 0x30;
    player->timer_lo = 0x00;
    player->timer_hi = 0x80;
    player->shots_ok = 0;
    player->fire_delay = 0x30;
    draw_player(player, vram);
    player_draw_lives_hold(vram, player);
}

static void clear_lives_hold_slot(uint8_t *vram, uint16_t screen_hl)
{
    int idx = vram_index_screen((uint8_t)(screen_hl >> 8), (uint8_t)(screen_hl & 0xFF));
    if (idx < 0) {
        return;
    }
    for (int row = 0; row < SHIPS_HOLD_ROWS; row++) {
        int at = idx + row * VRAM_STRIDE;
        if (at >= 0 && at < VRAM_SIZE) {
            vram[at] = 0;
        }
    }
}

int player_lives_reserve_count(const Player *player)
{
    if (player->lives <= 1) {
        return 0;
    }
    return (int)player->lives - 1;
}

void player_draw_lives_hold_count(uint8_t *vram, int reserve_count)
{
    if (reserve_count < 0) {
        reserve_count = 0;
    }
    uint16_t hl = SHIPS_HOLD_SCREEN_HL;
    while ((hl >> 8) < SHIPS_HOLD_SCREEN_H_END) {
        clear_lives_hold_slot(vram, hl);
        hl = (uint16_t)(hl + SHIPS_HOLD_SCREEN_STEP);
    }
    hl = SHIPS_HOLD_SCREEN_HL;
    for (int i = 0; i < reserve_count; i++) {
        vram_blit_simple(vram, hl, spr_player_ship_data, SHIPS_HOLD_ROWS, 1, 0);
        hl = (uint16_t)(hl + SHIPS_HOLD_SCREEN_STEP);
    }
}

void player_draw_lives_hold(uint8_t *vram, const Player *player)
{
    player_draw_lives_hold_count(vram, player_lives_reserve_count(player));
}

static void finish_player_death(Player *player, uint8_t *vram)
{
    /* RemoveShip: decrement stash, then respawn or stay dead. */
    erase_player_sprite(player, vram, player->rows);
    if (player->invasion_death) {
        player->lives = 0;
        player->alive = 0x00;
        player_draw_lives_hold(vram, player);
        return;
    }
    if (player->lives > 0) {
        player->lives--;
    }
    if (player->lives == 0) {
        player->alive = 0x00;
        player_draw_lives_hold(vram, player);
        return;
    }
    respawn_player(player, vram);
}

static void player_death_tick(Player *player, uint8_t *vram)
{
    erase_player_sprite(player, vram, player->rows);
    player->die_toggle = (uint8_t)((player->die_toggle + 1) & 1);
    if (player->die_toggle) {
        draw_player_die(player, vram);
    }
    player->die_timer--;
    if (player->die_timer == 0) {
        finish_player_death(player, vram);
    }
}

/* HandleAlienShot clears 2015; GameObj0 runs DrawPlayerDie until RemoveShip. */
void player_hit_by_alien_shot(Player *player, uint8_t *vram)
{
    if (player->alive != PLAYER_ALIVE_OK) {
        return;
    }
    erase_player(player, vram);
    player->alive = 0x00;
    player->die_timer = PLAYER_DEATH_TICKS;
    player->die_toggle = 0;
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
    player->alive = PLAYER_ALIVE_OK;
    player->pix_l = 0x20;
    player->pix_h = 0x30;
    player->rows = 0x10;
    /* Mirror 1B68/1B69/1B6A: 2068=01, 2069=00, 206A=30. */
    player->shots_ok = 0x00;
    player->fire_delay = 0x30;
    player->lives = PLAYER_LIVES_DEFAULT;
    player->die_timer = 0;
    player->die_toggle = 0;
}

void player_tick(Player *player, uint8_t *vram, int right, int left)
{
    if (player->alive != PLAYER_ALIVE_OK) {
        if (player->die_timer > 0) {
            player_death_tick(player, vram);
        }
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
