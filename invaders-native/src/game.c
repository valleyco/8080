#include "game.h"

#include <string.h>

#include "alien_shot.h"
#include "player.h"
#include "rack.h"
#include "saucer.h"
#include "render.h"
#include "demo.h"
#include "scene_attract.h"
#include "shields.h"
#include "shot.h"

static uint8_t bcd_add_one(uint8_t bcd)
{
    if (bcd >= GAME_CREDITS_MAX) {
        return GAME_CREDITS_MAX;
    }
    uint8_t lo = (uint8_t)((bcd & 0x0F) + 1);
    uint8_t hi = (uint8_t)(bcd >> 4);
    if (lo > 9) {
        lo = 0;
        hi++;
    }
    return (uint8_t)((hi << 4) | lo);
}

static uint8_t bcd_sub_one(uint8_t bcd)
{
    if (bcd == 0) {
        return 0;
    }
    uint8_t lo = (uint8_t)(bcd & 0x0F);
    uint8_t hi = (uint8_t)(bcd >> 4);
    if (lo > 0) {
        lo--;
    } else {
        lo = 9;
        hi--;
    }
    return (uint8_t)((hi << 4) | lo);
}

void game_init(Game *game)
{
    game->mode = GAME_MODE_ATTRACT;
    game->credits = 0;
    game->two_players = 0;
    game->active_player = 0;
    game->attract_phase = GAME_ATTRACT_INSERT_COIN;
    game->splash_isr_task = 0;
    game->attract_timer = 0;
    demo_reset_cmd_ptr(game);
    game->invasion_applied = 0;
    game->over_active = 0;
    game->over_timer = 0;
}

int game_play_active(const Game *game)
{
    return game->mode == GAME_MODE_PLAY && !game->over_active;
}

int game_attract_active(const Game *game)
{
    return game->mode == GAME_MODE_ATTRACT && !game->over_active;
}

int game_demo_active(const Game *game)
{
    return game_attract_active(game) && game->credits == 0 &&
           game->attract_phase == GAME_ATTRACT_DEMO_PLAY &&
           (game->splash_isr_task & ISR_SPLASH_TASK_DEMO) != 0;
}

static void game_demo_begin(Game *game, const GameBoot *boot)
{
    if (!boot->vram || !boot->player || !boot->rack) {
        return;
    }

    scene_attract_draw_status_credits(boot->vram, game->credits);
    scene_clear_playfield(boot->vram);
    scene_attract_draw_bottom_line(boot->vram);

    rack_init(boot->rack);
    boot->rack->player_ok = 1;
    if (boot->saucer) {
        saucer_init(boot->saucer);
    }
    player_init(boot->player);
    boot->player->lives = 1;
    if (boot->shot) {
        shot_init(boot->shot);
        boot->shot->shot_count = 0;
    }
    if (boot->alien_shots) {
        alien_shots_init(boot->alien_shots);
    }

    shields_init_template(game->shields_p1);
    shields_init_template(game->shields_p2);
    game_restore_active_shields(game, boot->vram);
    scene_attract_draw_player(boot->vram);
    scene_attract_draw_rack(boot->vram);
    rack_note_scene_drawn(boot->rack);
    player_draw_lives_hold(boot->vram, boot->player);

    demo_reset_cmd_ptr(game);
    game->splash_isr_task = ISR_SPLASH_TASK_DEMO;
    game->attract_phase = GAME_ATTRACT_DEMO_PLAY;
    game->invasion_applied = 0;
    boot->rack->invaded = 0;
}

static void game_demo_end(Game *game, const GameBoot *boot)
{
    game->splash_isr_task = 0;
    game->attract_phase = GAME_ATTRACT_INSERT_COIN;
    game->attract_timer = 0;
    demo_reset_cmd_ptr(game);
    if (boot->vram) {
        scene_attract_draw_wait_start(boot->vram, game->credits);
    }
}

void game_attract_tick(Game *game, const GameBoot *boot)
{
    if (!game_attract_active(game) || game->credits != 0) {
        if (game->attract_phase == GAME_ATTRACT_DEMO_PLAY) {
            game_demo_end(game, boot);
        }
        return;
    }

    if (game_demo_active(game)) {
        Player *player = boot->player;
        if (player && player->alive != PLAYER_ALIVE_OK && player->die_timer == 0) {
            game_demo_end(game, boot);
        }
        return;
    }

    if (game->attract_phase != GAME_ATTRACT_INSERT_COIN) {
        return;
    }

    if (game->attract_timer < GAME_ATTRACT_DEMO_DELAY_FRAMES) {
        game->attract_timer++;
        return;
    }
    game_demo_begin(game, boot);
}

static void game_redraw_attract(const Game *game, const GameBoot *boot)
{
    scene_attract_draw_status_credits(boot->vram, game->credits);
    scene_attract_draw_shields(boot->vram);
    scene_attract_draw_player(boot->vram);
    scene_attract_draw_wait_start(boot->vram, game->credits);
}

void game_add_credit(Game *game, const GameBoot *boot)
{
    if (game_demo_active(game)) {
        game_demo_end(game, boot);
    }
    game->credits = bcd_add_one(game->credits);
    if (boot->vram) {
        scene_attract_draw_credit_count(boot->vram, game->credits);
        scene_attract_draw_wait_start(boot->vram, game->credits);
    }
}

static int port_edge(int port1, int port1_prev, int mask)
{
    return (port1 & mask) != 0 && (port1_prev & mask) == 0;
}

void game_attract_input(Game *game, const GameBoot *boot, int port1, int port1_prev)
{
    if (!game_attract_active(game)) {
        return;
    }

    if (port_edge(port1, port1_prev, GAME_PORT1_COIN)) {
        game_add_credit(game, boot);
    }

    if (game->credits == 0) {
        return;
    }

    if (port_edge(port1, port1_prev, GAME_PORT1_P1_START)) {
        game_start_new_game(game, boot, 0);
        return;
    }

    if (game->credits >= 0x02 && port_edge(port1, port1_prev, GAME_PORT1_P2_START)) {
        game_start_new_game(game, boot, 1);
    }
}

void game_start_new_game(Game *game, const GameBoot *boot, int two_player)
{
    if (game->credits == 0) {
        return;
    }

    game->credits = bcd_sub_one(game->credits);
    game->two_players = (uint8_t)(two_player ? 1 : 0);
    game->active_player = 0;
    game->mode = GAME_MODE_PLAY;
    game->invasion_applied = 0;
    game->over_active = 0;
    game->over_timer = 0;
    game->attract_phase = GAME_ATTRACT_INSERT_COIN;
    game->splash_isr_task = 0;
    game->attract_timer = 0;

    if (boot->score) {
        memset(boot->score, 0, sizeof(*boot->score));
    }
    rack_init(boot->rack);
    if (boot->saucer) {
        saucer_init(boot->saucer);
    }
    player_init(boot->player);
    shot_init(boot->shot);
    boot->shot->shot_count = 0;
    if (boot->alien_shots) {
        alien_shots_init(boot->alien_shots);
    }

    shields_init_template(game->shields_p1);
    shields_init_template(game->shields_p2);

    vram_clear(boot->vram);
    scene_attract_draw_status_credits(boot->vram, game->credits);
    scene_attract_draw_bottom_line(boot->vram);
    game_restore_active_shields(game, boot->vram);
    scene_attract_draw_player(boot->vram);
    scene_attract_draw_rack(boot->vram);
    rack_note_scene_drawn(boot->rack);
    player_draw_lives_hold(boot->vram, boot->player);
}

void game_restore_active_shields(const Game *game, uint8_t *vram)
{
    if (game->active_player == 0) {
        shields_restore(vram, game->shields_p1);
    } else {
        shields_restore(vram, game->shields_p2);
    }
}

static void game_begin_over(Game *game, Player *player, Rack *rack, uint8_t *vram)
{
    rack->player_ok = 0;
    game->over_active = 1;
    game->over_timer = GAME_OVER_HOLD_FRAMES;
    player->lives = 0;
    player_draw_lives_hold(vram, player);
    scene_draw_game_over(vram);
}

static void game_finish_to_attract(Game *game, const GameBoot *boot)
{
    Player *player = boot->player;
    Rack *rack = boot->rack;

    scene_clear_playfield(boot->vram);
    game->mode = GAME_MODE_ATTRACT;
    game->over_active = 0;
    game->over_timer = 0;
    game->invasion_applied = 0;
    game->attract_phase = GAME_ATTRACT_INSERT_COIN;
    game->splash_isr_task = 0;
    game->attract_timer = 0;
    demo_reset_cmd_ptr(game);
    rack->invaded = 0;
    player->invasion_death = 0;
    game_redraw_attract(game, boot);
}

static int player_death_sequence_done(const Player *player)
{
    return player->alive != PLAYER_ALIVE_OK && player->die_timer == 0;
}

static void game_try_round_over(Game *game, Player *player, Rack *rack, uint8_t *vram)
{
    if (game->over_active || !player_death_sequence_done(player)) {
        return;
    }
    if (rack->invaded || player->lives == 0) {
        game_begin_over(game, player, rack, vram);
    }
}

void game_tick(Game *game, const GameBoot *boot, Shot *shot)
{
    Player *player = boot->player;
    Rack *rack = boot->rack;
    uint8_t *vram = boot->vram;

    if (game->over_active) {
        if (game->over_timer > 0) {
            game->over_timer--;
        }
        if (game->over_timer == 0) {
            game_finish_to_attract(game, boot);
        }
        return;
    }

    if (game->mode != GAME_MODE_PLAY) {
        return;
    }

    if (rack->invaded && !game->invasion_applied) {
        game->invasion_applied = 1;
        rack->player_ok = 0;
        if (player->alive == PLAYER_ALIVE_OK) {
            player->invasion_death = 1;
            shot_cancel_for_player_hit(shot, vram);
            player_hit_by_alien_shot(player, vram);
        }
    }

    game_try_round_over(game, player, rack, vram);
}