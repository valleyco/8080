#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "alien_shot.h"
#include "display.h"
#include "emu-keyboard.h"
#include "demo.h"
#include "game.h"
#include "gtk_view.h"
#include "keyboard.h"
#include "player.h"
#include "rack.h"
#include "render.h"
#include "saucer.h"
#include "scene_attract.h"
#include "screen.h"
#include "score.h"
#include "shot.h"

typedef struct {
    uint8_t *vram;
    uint32_t *landscape;
    uint32_t *portrait;
    Rack *rack;
    Saucer *saucer;
    Player *player;
    Shot *shot;
    GameScore *score;
    AlienShots *alien_shots;
    Game *game;
    PortDevice *keyboard;
    KeyEvent key_handler;
    int port1_prev;
} Anim;

static void on_key(void *user, int keyval, int pressed)
{
    Anim *anim = user;
    int key = keyboard_translate(keyval);
    if (key && anim->key_handler) {
        anim->key_handler(anim->keyboard, key, pressed);
    }
}

static void anim_tick(void *user)
{
    Anim *anim = user;
    GameBoot boot = {
        .player = anim->player,
        .rack = anim->rack,
        .saucer = anim->saucer,
        .shot = anim->shot,
        .alien_shots = anim->alien_shots,
        .score = anim->score,
        .vram = anim->vram,
    };
    int port1 = anim->keyboard->read[1](anim->keyboard);

    if (game_attract_active(anim->game)) {
        game_attract_input(anim->game, &boot, port1, anim->port1_prev);
        game_attract_tick(anim->game, &boot);
    }

    if (game_demo_active(anim->game)) {
        int right = 0;
        int left = 0;
        demo_player_inputs(anim->game, &right, &left);
        player_tick(anim->player, anim->vram, right, left);
        shot_tick(anim->shot, anim->player, anim->saucer, anim->rack, anim->vram, 0, anim->score,
                  anim->game);
        if (rack_tick(anim->rack, anim->vram) && anim->shot->status == 0x05) {
            anim->shot->status = 0x04;
        }
        alien_shots_tick(anim->alien_shots, anim->saucer, anim->rack, anim->player, anim->vram);
        saucer_tick(anim->saucer, anim->rack, anim->vram);
    } else if (game_play_active(anim->game)) {
        player_tick(anim->player, anim->vram, (port1 & 0x40) != 0, (port1 & 0x20) != 0);
        shot_tick(anim->shot, anim->player, anim->saucer, anim->rack, anim->vram,
                  (port1 & 0x10) != 0, anim->score, anim->game);
        if (rack_tick(anim->rack, anim->vram) && anim->shot->status == 0x05) {
            anim->shot->status = 0x04;
        }
        alien_shots_tick(anim->alien_shots, anim->saucer, anim->rack, anim->player, anim->vram);
        saucer_tick(anim->saucer, anim->rack, anim->vram);
    }

    game_tick(anim->game, &boot, anim->shot);
    anim->port1_prev = port1;

    vram_write_rgb(anim->vram, anim->landscape);
    display_compose_frame(anim->landscape, anim->portrait);
}

int main(int argc, char **argv)
{
    const char *snapshot_path = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--snapshot") == 0 && i + 1 < argc) {
            snapshot_path = argv[++i];
        } else {
            fprintf(stderr, "usage: %s [--snapshot file.png]\n", argv[0]);
            return 2;
        }
    }

    uint8_t vram[VRAM_SIZE];
    uint32_t landscape[SCREEN_WIDTH * SCREEN_HEIGHT];
    uint32_t portrait[PORTRAIT_WIDTH * PORTRAIT_HEIGHT];
    Rack rack;
    Saucer saucer;
    Player player;
    Shot shot;
    GameScore game_score;
    AlienShots alien_shots;
    Game game;
    KeyEvent key_handler = NULL;
    PortDevice *keyboard = emu_keyboard_init(&key_handler);

    game_init(&game);
    scene_attract_draw_base(vram);
    scene_attract_draw_wait_start(vram, game.credits);
    rack_init(&rack);
    saucer_init(&saucer);
    player_init(&player);
    shot_init(&shot);
    memset(&game_score, 0, sizeof game_score);
    alien_shots_init(&alien_shots);

    vram_write_rgb(vram, landscape);
    if (vram_lit_count(vram) <= 0) {
        fprintf(stderr, "playfield drew no lit pixels\n");
        keyboard->dispose(keyboard);
        return 1;
    }

    display_compose_frame(landscape, portrait);

    Anim anim = {
        .vram = vram,
        .landscape = landscape,
        .portrait = portrait,
        .rack = &rack,
        .saucer = &saucer,
        .player = &player,
        .shot = &shot,
        .score = &game_score,
        .alien_shots = &alien_shots,
        .game = &game,
        .keyboard = keyboard,
        .key_handler = key_handler,
        .port1_prev = 0,
    };
    char *gtk_argv[] = { argv[0], NULL };
    int status = gtk_view_show(1, gtk_argv, portrait, PORTRAIT_WIDTH, PORTRAIT_HEIGHT, 2,
                               snapshot_path, anim_tick, on_key, &anim);
    keyboard->dispose(keyboard);
    return status;
}