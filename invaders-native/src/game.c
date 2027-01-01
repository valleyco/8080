#include "game.h"

#include "player.h"
#include "rack.h"
#include "scene_attract.h"
#include "shot.h"

void game_init(Game *game)
{
    game->mode = GAME_MODE_PLAY;
    game->invasion_applied = 0;
    game->over_active = 0;
    game->over_timer = 0;
}

int game_play_active(const Game *game)
{
    return game->mode == GAME_MODE_PLAY && !game->over_active;
}

static void game_begin_over(Game *game, Player *player, Rack *rack, uint8_t *vram)
{
    (void)game;
    rack->player_ok = 0;
    game->over_active = 1;
    game->over_timer = GAME_OVER_HOLD_FRAMES;
    player->lives = 0;
    player_draw_lives_hold(vram, player);
    scene_draw_game_over(vram);
}

static void game_finish_to_attract(Game *game, Player *player, Rack *rack, uint8_t *vram)
{
    scene_clear_playfield(vram);
    game->mode = GAME_MODE_ATTRACT;
    game->over_active = 0;
    game->over_timer = 0;
    game->invasion_applied = 0;
    rack->invaded = 0;
    player->invasion_death = 0;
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

void game_tick(Game *game, Player *player, Rack *rack, Shot *shot, uint8_t *vram)
{
    if (game->over_active) {
        if (game->over_timer > 0) {
            game->over_timer--;
        }
        if (game->over_timer == 0) {
            game_finish_to_attract(game, player, rack, vram);
        }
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