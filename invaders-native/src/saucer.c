#include "saucer.h"

#include <string.h>

#include "render.h"
#include "shot.h"
#include "sprites.h"

/* SaucerScrTab at ROM 1D54; EndOfBlowup wraps after 15 entries (16th unused). */
static const uint8_t SAUCER_SCR_TAB[16] = {
    0x10, 0x05, 0x05, 0x10, 0x15, 0x10, 0x10, 0x05,
    0x30, 0x10, 0x10, 0x10, 0x05, 0x15, 0x10, 0x05,
};

#define SAUCER_SCR_TAB_USED 15
#define SAUCER_HIT_BLOW_TICKS 0x1F

uint32_t saucer_score_points_for_index(uint8_t idx)
{
    uint8_t entry = SAUCER_SCR_TAB[idx % SAUCER_SCR_TAB_USED];
    return (uint32_t)entry * 10u;
}

void saucer_on_player_shot_hit(Saucer *saucer, const Shot *shot, GameScore *score)
{
    saucer->hit = 1;
    saucer->blow_timer = SAUCER_HIT_BLOW_TICKS;
    game_score_add(score, saucer_score_points_for_index(shot->saucer_scr_idx));
}

/* DrawSimpSprite at ReadDesc(2087): one byte per row, B = 208B. */
static void draw_saucer(const Saucer *saucer, uint8_t *vram)
{
    int idx = vram_index_pixel(saucer->pix_h, saucer->pix_l);
    if (idx < 0) {
        return;
    }
    vram_blit_simple(vram, (uint16_t)(VRAM_BASE + idx), spr_ufo_data, saucer->rows, 1, 0);
}

/* ClearSmallSprite: B rows, one zero byte, stride 32. */
static void draw_saucer_explode(const Saucer *saucer, uint8_t *vram)
{
    int idx = vram_index_pixel(saucer->pix_h, saucer->pix_l);
    if (idx < 0) {
        return;
    }
    vram_blit_simple(vram, (uint16_t)(VRAM_BASE + idx), spr_ufo_explode_data, saucer->rows, 1, 0);
}

static void erase_saucer(const Saucer *saucer, uint8_t *vram)
{
    int idx = vram_index_pixel(saucer->pix_h, saucer->pix_l);
    if (idx < 0) {
        return;
    }
    for (int row = 0; row < saucer->rows; row++) {
        int dest = idx + row * VRAM_STRIDE;
        if (dest >= 0 && dest < VRAM_SIZE) {
            vram[dest] = 0;
        }
    }
}

/* GameObj2: LDA 1B32 / STA 2032 reloads the byte timer to 2. */
static void visit_obj2(Saucer *saucer)
{
    if (saucer->obj2_timer) {
        saucer->obj2_timer--;
    } else {
        saucer->obj2_timer = 0x02;
    }
}

/* CompYToBeam: run when (208A & 80) equals the ISR beam flag. */
static int beam_matches(const Saucer *saucer, uint8_t beam)
{
    return ((saucer->pix_h & 0x80) == beam);
}

static void reset_saucer_slot(Saucer *saucer)
{
    /* Exit copies 0x0A bytes from mirror 1B83. */
    saucer->start = 0;
    saucer->on_screen = 0;
    saucer->hit = 0;
    saucer->blow_timer = 0;
    saucer->pix_l = 0xD0;
    saucer->pix_h = 0x29;
    saucer->rows = 0x18;
    saucer->delta_h = 0x02;
}

static void saucer_hit_explode_tick(Saucer *saucer, uint8_t *vram)
{
    if (!saucer->on_screen || !saucer->hit) {
        return;
    }
    erase_saucer(saucer, vram);
    if (saucer->blow_timer == 0) {
        reset_saucer_slot(saucer);
        return;
    }
    draw_saucer_explode(saucer, vram);
    saucer->blow_timer--;
    if (saucer->blow_timer == 0) {
        erase_saucer(saucer, vram);
        reset_saucer_slot(saucer);
    }
}

/* GameObj4 saucer path. Squiggly stays idle while 2056 is 0. */
static void game_obj4(Saucer *saucer, const Rack *rack, uint8_t *vram, uint8_t beam)
{
    if (saucer->shot_sync != 0x02) {
        return;
    }
    if (!saucer->start || saucer->squiggly) {
        return;
    }
    if (!saucer->on_screen) {
        if (rack->live_count < 8) {
            return;
        }
        saucer->on_screen = 1;
        draw_saucer(saucer, vram);
    }
    if (!beam_matches(saucer, beam)) {
        return;
    }
    if (saucer->hit) {
        return;
    }
    saucer->pix_h = (uint8_t)(saucer->pix_h + saucer->delta_h);
    draw_saucer(saucer, vram);
    if (saucer->pix_h < 0x28 || saucer->pix_h >= 0xE1) {
        erase_saucer(saucer, vram);
        reset_saucer_slot(saucer);
    }
}

/* TimeToSaucer: timer runs only after ref pixel L drops below 78. */
static void time_to_saucer(Saucer *saucer, const Rack *rack)
{
    if (rack->ref_l >= 0x78) {
        return;
    }
    if (saucer->timer == 0) {
        saucer->timer = 0x0600;
        saucer->start = 1;
    }
    saucer->timer--;
}

void saucer_init(Saucer *saucer)
{
    memset(saucer, 0, sizeof *saucer);
    /* CopyRAMMirror 1B80 and object 2 timer 1B32. */
    saucer->shot_sync = 0x01;
    saucer->obj2_timer = 0x02;
    saucer->pix_l = 0xD0;
    saucer->pix_h = 0x29;
    saucer->rows = 0x18;
    saucer->delta_h = 0x02;
    saucer->timer = 0x0600;
}

void saucer_arm_next(Saucer *saucer, uint8_t shot_count)
{
    if (saucer->on_screen) {
        return;
    }
    if (shot_count & 1) {
        saucer->pix_h = 0x29;
        saucer->delta_h = 0x02;
    } else {
        saucer->pix_h = 0xE0;
        saucer->delta_h = 0xFE;
    }
}

void saucer_game_obj4(Saucer *saucer, const Rack *rack, uint8_t *vram, uint8_t beam,
                      uint8_t shot_sync, uint8_t squiggly)
{
    saucer->shot_sync = shot_sync;
    saucer->squiggly = squiggly;
    game_obj4(saucer, rack, vram, beam);
}

void saucer_time(Saucer *saucer, const Rack *rack)
{
    time_to_saucer(saucer, rack);
}

void saucer_tick(Saucer *saucer, const Rack *rack, uint8_t *vram)
{
    if (saucer->hit && saucer->on_screen) {
        saucer_hit_explode_tick(saucer, vram);
        visit_obj2(saucer);
        saucer->shot_sync = saucer->obj2_timer;
        visit_obj2(saucer);
        time_to_saucer(saucer, rack);
        return;
    }

    /* ScanLine96: beam flag 0, objects from 2020, then the object-2 timer visit. */
    game_obj4(saucer, rack, vram, 0x00);
    visit_obj2(saucer);

    /* ScanLine224: copy 2032 to 2080, then GameObj4 and TimeToSaucer. */
    saucer->shot_sync = saucer->obj2_timer;
    game_obj4(saucer, rack, vram, 0x80);
    visit_obj2(saucer);
    time_to_saucer(saucer, rack);
}
