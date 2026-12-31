#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "display.h"
#include "gtk_view.h"
#include "rack.h"
#include "render.h"
#include "saucer.h"
#include "scene_attract.h"
#include "screen.h"

typedef struct {
    uint8_t *vram;
    uint32_t *landscape;
    uint32_t *portrait;
    Rack *rack;
    Saucer *saucer;
} Anim;

static void anim_tick(void *user)
{
    Anim *anim = user;
    rack_tick(anim->rack, anim->vram);
    saucer_tick(anim->saucer, anim->rack, anim->vram);
    vram_write_rgb(anim->vram, anim->landscape);
    /* Display only: same rotate and color bands as invaders/src/display.c. */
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

    scene_attract_draw_base(vram);
    rack_init(&rack);
    saucer_init(&saucer);
    vram_write_rgb(vram, landscape);

    if (vram_lit_count(vram) <= 0) {
        fprintf(stderr, "playfield drew no lit pixels\n");
        return 1;
    }

    display_compose_frame(landscape, portrait);

    Anim anim = {
        .vram = vram,
        .landscape = landscape,
        .portrait = portrait,
        .rack = &rack,
        .saucer = &saucer,
    };
    char *gtk_argv[] = { argv[0], NULL };
    return gtk_view_show(1, gtk_argv, portrait, PORTRAIT_WIDTH, PORTRAIT_HEIGHT, 2,
                         snapshot_path, anim_tick, &anim);
}
