#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "alien_shot.h"
#include "alien_sprite.h"
#include "render.h"
#include "display.h"
#include "font_rom.h"
#include "demo.h"
#include "game.h"
#include "player.h"
#include "score.h"
#include "rack.h"
#include "saucer.h"
#include "scene_attract.h"
#include "shields.h"
#include "shot.h"
#include "scene_demo.h"
#include "screen.h"
#include "sprites.h"

#ifdef HAVE_GTK
#include <gtk/gtk.h>
#endif

static int g_fails;

/* PlyrShotAndBump without a player shot: bump then ISR cursor/draw. */
static void rack_sim_frame(Rack *rack, uint8_t *vram)
{
    rack_bump(rack, vram);
    rack_tick(rack, vram);
}

static void fail(const char *name, const char *detail)
{
    fprintf(stderr, "FAIL %s: %s\n", name, detail);
    g_fails++;
}

static void pass(const char *name)
{
    printf("PASS %s\n", name);
}

static int mkdir_p(const char *path)
{
    if (mkdir(path, 0755) == 0 || errno == EEXIST) {
        return 0;
    }
    perror(path);
    return -1;
}

static int write_ppm(const char *path, const uint32_t *pixels, int w, int h)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        perror(path);
        return -1;
    }
    fprintf(fp, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++) {
        uint32_t p = pixels[i];
        unsigned char rgb[3] = {
            (unsigned char)(p & 0xFF),
            (unsigned char)((p >> 8) & 0xFF),
            (unsigned char)((p >> 16) & 0xFF),
        };
        if (fwrite(rgb, 1, 3, fp) != 3) {
            fclose(fp);
            return -1;
        }
    }
    fclose(fp);
    return 0;
}

static void landscape_centroid(const uint32_t *land, int *cx, int *cy, int *n)
{
    long sx = 0, sy = 0;
    int count = 0;
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            uint32_t p = land[y * SCREEN_WIDTH + x];
            if ((p & 0x00FFFFFF) != 0) {
                sx += x;
                sy += y;
                count++;
            }
        }
    }
    *n = count;
    if (count == 0) {
        *cx = *cy = -1;
        return;
    }
    *cx = (int)(sx / count);
    *cy = (int)(sy / count);
}

static int dump_landscape(const char *out_dir, const char *name,
                          void (*draw)(uint8_t *), uint32_t *land)
{
    uint8_t vram[VRAM_SIZE];
    vram_clear(vram);
    draw(vram);
    vram_write_rgb(vram, land);
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", out_dir, name);
    if (write_ppm(path, land, SCREEN_WIDTH, SCREEN_HEIGHT) != 0) {
        return -1;
    }
    printf("wrote %s (%dx%d landscape, no rotate)\n", path, SCREEN_WIDTH, SCREEN_HEIGHT);
    return 0;
}

/* CnvtPixNumber: MOV A,L / ANI 0x07. pix_h=0x30 → H&7=0; pix_l=0x23 → L&7=3. */
static void check_shifter_uses_pix_l(void)
{
    uint8_t vram[VRAM_SIZE];
    vram_clear(vram);
    vram_blit_shifted(vram, 0x30, 0x23, spr_player_ship_data, 16);

    int idx = vram_index_pixel(0x30, 0x23);
    /* PlayerSprite row 2 is 0x0F. Shift 3 → first VRAM byte 0x78. H&7=0 would leave 0x0F. */
    uint8_t got = vram[idx + 2 * VRAM_STRIDE];
    if (got != 0x78) {
        char buf[96];
        snprintf(buf, sizeof buf, "row2 byte=0x%02X want 0x78 (shift=pix_l&7=3)", got);
        fail("check_shifter_uses_pix_l", buf);
        return;
    }
    pass("check_shifter_uses_pix_l");
}

static void check_player_landscape_top(void)
{
    if (PLAYER_PIX_L != 0x20 || PLAYER_PIX_H != 0x30) {
        fail("check_player_landscape_top", "player HL is not ROM mirror 1B1A (0x20/0x30)");
        return;
    }

    uint8_t vram[VRAM_SIZE];
    uint32_t land[SCREEN_WIDTH * SCREEN_HEIGHT];
    vram_clear(vram);
    scene_attract_draw_player(vram);
    vram_write_rgb(vram, land);

    int cx, cy, n;
    landscape_centroid(land, &cx, &cy, &n);
    if (n <= 0) {
        fail("check_player_landscape_top", "player drew no lit pixels");
        return;
    }
    /* HL=0x3020 → landscape y = 0x30-0x20 = 16, x = 0x20 = 32. Wrong 0x80/0xD0 lands near y=176. */
    if (cy > 40 || cx < 24 || cx > 48) {
        char buf[112];
        snprintf(buf, sizeof buf, "player centroid (%d,%d) want landscape top near (32,24)", cx, cy);
        fail("check_player_landscape_top", buf);
        return;
    }
    pass("check_player_landscape_top");
}

static void check_rack_bunkers_aliens(void)
{
    uint8_t vram[VRAM_SIZE];

    vram_clear(vram);
    scene_attract_draw_rack(vram);
    int rack_lit = vram_lit_count(vram);
    int expect_rack = 0;
    for (int row = 0; row < RACK_ROWS; row++) {
        const Sprite *spr = alien_sprite_for_row(row, 0);
        expect_rack += RACK_COLS * sprite_lit_count(spr->data, spr->byte_count);
    }
    if (rack_lit != expect_rack) {
        char buf[96];
        snprintf(buf, sizeof buf, "rack lit=%d want %d (55 aliens, shift 0)", rack_lit, expect_rack);
        fail("check_rack_bunkers_aliens", buf);
        return;
    }

    int live = 0;
    for (int idx = 0; idx < RACK_ALIEN_COUNT; idx++) {
        int row = idx / RACK_COLS;
        int col = idx % RACK_COLS;
        uint8_t pix_l = (uint8_t)(RACK_REF_PIX_L + row * RACK_STEP);
        uint8_t pix_h = (uint8_t)(RACK_REF_PIX_H + col * RACK_STEP);
        int base = vram_index_pixel(pix_h, pix_l);
        int slot_lit = 0;
        for (int r = 0; r < 16; r++) {
            slot_lit += sprite_lit_count(&vram[base + r * VRAM_STRIDE], 1);
            slot_lit += sprite_lit_count(&vram[base + r * VRAM_STRIDE + 1], 1);
        }
        if (slot_lit == 0) {
            char buf[80];
            snprintf(buf, sizeof buf, "alien index %d at HL pix_h=0x%02X pix_l=0x%02X is empty",
                     idx, pix_h, pix_l);
            fail("check_rack_bunkers_aliens", buf);
            return;
        }
        live++;
    }
    if (live != 55) {
        fail("check_rack_bunkers_aliens", "expected 55 live alien slots");
        return;
    }

    vram_clear(vram);
    scene_attract_draw_shields(vram);
    int shield_lit = vram_lit_count(vram);
    int one = sprite_lit_count(spr_shield_template_data, spr_shield_template_data_len);
    if (shield_lit != 4 * one) {
        char buf[96];
        snprintf(buf, sizeof buf, "shield lit=%d want %d (4 × template)", shield_lit, 4 * one);
        fail("check_rack_bunkers_aliens", buf);
        return;
    }

    /* Live CopyShields VRAM: first bunker y=32, then +45 rows (0x05A0). */
    for (int i = 0; i < 4; i++) {
        int y0 = 32 + i * 45;
        int lit = 0;
        for (int y = y0; y < y0 + 22; y++) {
            for (int x = 48; x < 64; x++) {
                int idx = y * VRAM_STRIDE + (x >> 3);
                if (vram[idx] & (1u << (x & 7))) {
                    lit++;
                }
            }
        }
        if (lit == 0) {
            char buf[80];
            snprintf(buf, sizeof buf, "bunker %d missing at landscape y=%d", i, y0);
            fail("check_rack_bunkers_aliens", buf);
            return;
        }
        if (i < 3) {
            int gap_lit = 0;
            for (int y = y0 + 22; y < y0 + 45; y++) {
                for (int x = 48; x < 64; x++) {
                    int idx = y * VRAM_STRIDE + (x >> 3);
                    if (vram[idx] & (1u << (x & 7))) {
                        gap_lit++;
                    }
                }
            }
            if (gap_lit != 0) {
                char buf[80];
                snprintf(buf, sizeof buf, "bunker %d gap after y=%d is not empty", i, y0 + 21);
                fail("check_rack_bunkers_aliens", buf);
                return;
            }
        }
    }

    vram_clear(vram);
    scene_attract_draw(vram);
    int full = vram_lit_count(vram);
    if (full < rack_lit + shield_lit) {
        char buf[96];
        snprintf(buf, sizeof buf, "full scene lit=%d < rack+shields %d", full, rack_lit + shield_lit);
        fail("check_rack_bunkers_aliens", buf);
        return;
    }
    pass("check_rack_bunkers_aliens");
}

static void check_font_glyphs(void)
{
    uint8_t vram[VRAM_SIZE];
    vram_clear(vram);
    scene_attract_draw_status(vram);
    /* DrawScoreHead at screen 0x241E (DrawScoreHead LXI H,0x241E). */
    int idx = vram_index_screen(0x24, 0x1E);
    int lit = 0;
    for (int i = 0; i < 28; i++) {
        for (int row = 0; row < 8; row++) {
            lit += sprite_lit_count(&vram[idx + i * 0x100 + row * VRAM_STRIDE], 1);
        }
    }
    if (lit < 20) {
        char buf[80];
        snprintf(buf, sizeof buf, "score header lit=%d; DrawChar path looks empty", lit);
        fail("check_font_glyphs", buf);
        return;
    }
    pass("check_font_glyphs");
}

static int rgb_lit_count(const uint32_t *rgb, int n)
{
    int lit = 0;
    for (int i = 0; i < n; i++) {
        if ((rgb[i] & 0x00FFFFFFu) != 0) {
            lit++;
        }
    }
    return lit;
}

static void playfield_background(uint8_t *vram)
{
    vram_clear(vram);
    scene_attract_draw_status(vram);
    scene_attract_draw_shields(vram);
    scene_attract_draw_player(vram);
}

static int alien_slot_lit(const uint8_t *vram, uint8_t pix_h, uint8_t pix_l)
{
    int base = vram_index_pixel(pix_h, pix_l);
    int slot_lit = 0;
    if (base < 0) {
        return 0;
    }
    for (int r = 0; r < 16; r++) {
        slot_lit += sprite_lit_count(&vram[base + r * VRAM_STRIDE], 1);
        slot_lit += sprite_lit_count(&vram[base + r * VRAM_STRIDE + 1], 1);
    }
    return slot_lit;
}

static void check_rack_wait_draw(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;

    playfield_background(vram);
    rack_init(&rack);
    rack_cursor_next(&rack);
    if (rack.index != 0 || rack.wait != 1) {
        fail("check_rack_wait_draw", "cursor must not advance while waitOnDraw is set at boot");
        return;
    }

    rack_draw_alien(&rack, vram);
    if (rack.wait != 0) {
        fail("check_rack_wait_draw", "DrawAlien clears 2000 after painting index 0");
        return;
    }

    rack.wait = 1;
    rack.index = 5;
    rack_cursor_next(&rack);
    rack_cursor_next(&rack);
    if (rack.index != 5) {
        fail("check_rack_wait_draw", "waitOnDraw blocks CursorNextAlien");
        return;
    }

    rack.explode_timer = 0x10;
    rack.explode_pix_h = 0x38;
    rack.explode_pix_l = 0x78;
    rack.wait = 1;
    rack.alien_exploding = 1;
    for (int i = 0; i < 15; i++) {
        if (rack_draw_alien(&rack, vram)) {
            fail("check_rack_wait_draw", "AExplodeTime must not finish before 16 DrawAlien visits");
            return;
        }
        if (rack.wait == 0) {
            fail("check_rack_wait_draw", "expAlienTimer RNZ must leave waitOnDraw set");
            return;
        }
    }
    if (!rack_draw_alien(&rack, vram) || rack.explode_timer != 0 || rack.alien_exploding != 0) {
        fail("check_rack_wait_draw", "16th AExplodeTime should erase and clear 2002");
        return;
    }

    rack_init(&rack);
    rack.wait = 1;
    rack.index = 0;
    rack.alive[0] = 0;
    rack_draw_alien(&rack, vram);
    if (rack.wait != 0) {
        fail("check_rack_wait_draw", "dead alien at cursor still clears waitOnDraw (L_0136)");
        return;
    }

    pass("check_rack_wait_draw");
}

static void check_alien_march(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;

    /* ROM DrawAlien paints one live alien per frame. Alien 0 is type A, 60 lit bits. */
    playfield_background(vram);
    rack_init(&rack);
    if (rack.wait != 1 || rack.index != 0 || rack.ref_l != 0x78 || rack.ref_h != 0x38 ||
        rack.delta_h != 0x02 || rack.frame != 0) {
        fail("check_alien_march", "rack_init does not match ROM mirror 1B00");
        return;
    }
    rack_sim_frame(&rack, vram);
    if (rack.index != 0 || rack.wait != 0 ||
        alien_slot_lit(vram, 0x38, 0x78) == 0 || alien_slot_lit(vram, 0x48, 0x78) != 0) {
        char buf[112];
        snprintf(buf, sizeof buf, "first tick index=%u wait=%u slot0=%d slot1=%d; DrawAlien paints index 0 only",
                 rack.index, rack.wait, alien_slot_lit(vram, 0x38, 0x78), alien_slot_lit(vram, 0x48, 0x78));
        fail("check_alien_march", buf);
        return;
    }

    rack_sim_frame(&rack, vram);
    if (rack.index != 1 || alien_slot_lit(vram, 0x48, 0x78) == 0) {
        char buf[96];
        snprintf(buf, sizeof buf, "second tick index=%u slot1=%d; one alien step per 1/60s",
                 rack.index, alien_slot_lit(vram, 0x48, 0x78));
        fail("check_alien_march", buf);
        return;
    }

    for (int i = 2; i < 55; i++) {
        rack_sim_frame(&rack, vram);
    }
    if (rack.index != 54 || rack.ref_h != 0x38 || rack.frame != 0 || rack_live_count(&rack) != 55) {
        char buf[112];
        snprintf(buf, sizeof buf, "after 55 ticks index=%u ref_h=%02X frame=%u live=%d",
                 rack.index, rack.ref_h, rack.frame, rack_live_count(&rack));
        fail("check_alien_march", buf);
        return;
    }

    /* CursorNextAlien CPI 0x37 → MoveRefAlien: 200A += 2, frame toggles, index 0. */
    rack_sim_frame(&rack, vram);
    if (rack.index != 0 || rack.ref_h != 0x3A || rack.ref_l != 0x78 || rack.frame != 1) {
        char buf[112];
        snprintf(buf, sizeof buf, "wrap index=%u ref=%02X%02X frame=%u want index 0 ref 3A78 frame 1",
                 rack.index, rack.ref_h, rack.ref_l, rack.frame);
        fail("check_alien_march", buf);
        return;
    }

    /* A removed row is skipped inside one CursorNextAlien, and the cycle shortens. */
    playfield_background(vram);
    rack_init(&rack);
    for (int i = 0; i < 22; i++) {
        rack_sim_frame(&rack, vram);
    }
    if (rack.index != 21) {
        char buf[64];
        snprintf(buf, sizeof buf, "setup index=%u want 21 before removing row 2", rack.index);
        fail("check_alien_march", buf);
        return;
    }
    rack_remove_row(&rack, vram, 2);
    if (rack_live_count(&rack) != 44) {
        char buf[64];
        snprintf(buf, sizeof buf, "after removing row 2 live=%d want 44", rack_live_count(&rack));
        fail("check_alien_march", buf);
        return;
    }
    rack_sim_frame(&rack, vram);
    if (rack.index != 33) {
        char buf[96];
        snprintf(buf, sizeof buf, "dead row 2 left index=%u want 33 (skip 22..32 in one cursor step)",
                 rack.index);
        fail("check_alien_march", buf);
        return;
    }
    /* Row 2 sprites must be gone: indices 22..32 were drawn before the removal. */
    for (int idx = 22; idx <= 32; idx++) {
        int row = idx / 11;
        int col = idx % 11;
        uint8_t pix_l = (uint8_t)(0x78 + row * 0x10);
        uint8_t pix_h = (uint8_t)(0x38 + col * 0x10);
        int base = vram_index_pixel(pix_h, pix_l);
        int slot_lit = 0;
        for (int r = 0; r < 16; r++) {
            slot_lit += sprite_lit_count(&vram[base + r * VRAM_STRIDE], 1);
            slot_lit += sprite_lit_count(&vram[base + r * VRAM_STRIDE + 1], 1);
        }
        if (slot_lit != 0) {
            char buf[80];
            snprintf(buf, sizeof buf, "removed row alien %d still lit (%d)", idx, slot_lit);
            fail("check_alien_march", buf);
            return;
        }
    }

    /* Whole top row gone from the start: 44 draws, then the rack steps. */
    playfield_background(vram);
    rack_init(&rack);
    rack_remove_row(&rack, vram, 4);
    for (int i = 0; i < 44; i++) {
        rack_sim_frame(&rack, vram);
    }
    if (rack.index != 43 || rack.ref_h != 0x38 || rack_live_count(&rack) != 44) {
        char buf[96];
        snprintf(buf, sizeof buf, "row 4 removed: after 44 ticks index=%u ref_h=%02X live=%d",
                 rack.index, rack.ref_h, rack_live_count(&rack));
        fail("check_alien_march", buf);
        return;
    }
    rack_sim_frame(&rack, vram);
    if (rack.ref_h != 0x3A || rack.frame != 1 || rack.index != 0) {
        char buf[96];
        snprintf(buf, sizeof buf, "row 4 removed: wrap ref_h=%02X frame=%u index=%u want 3A/1/0",
                 rack.ref_h, rack.frame, rack.index);
        fail("check_alien_march", buf);
        return;
    }

    /* RackBump: right edge 0x3EA4, then MoveRefAlien adds 200E=F8 to 2009 and FE to 200A. */
    playfield_background(vram);
    rack_init(&rack);
    int dropped = 0;
    for (int i = 0; i < 60 * 12; i++) {
        rack_sim_frame(&rack, vram);
        if (rack.ref_l != 0x78) {
            dropped = 1;
            break;
        }
    }
    if (!dropped || rack.ref_l != 0x70 || rack.direction != 1 || rack.delta_h != 0xFE) {
        char buf[112];
        snprintf(buf, sizeof buf, "drop ref_l=%02X dir=%u delta_h=%02X want L 70 dir 1 delta FE",
                 rack.ref_l, rack.direction, rack.delta_h);
        fail("check_alien_march", buf);
        return;
    }
    /* Drop tick already redrew index 0. 54 more ticks redraw the rest at L=70.
     * Shift 0: the old sprite byte is landscape x=0x78. DrawSprite's second byte clears it. */
    for (int i = 0; i < 54; i++) {
        rack_sim_frame(&rack, vram);
    }
    if (rack.ref_l != 0x70 || rack.index != 54) {
        char buf[80];
        snprintf(buf, sizeof buf, "after drop redraw ref_l=%02X index=%u want 70/54", rack.ref_l, rack.index);
        fail("check_alien_march", buf);
        return;
    }
    for (int row = 0; row < RACK_ROWS; row++) {
        for (int col = 0; col < RACK_COLS; col++) {
            uint8_t pix_h = (uint8_t)(rack.ref_h + col * RACK_STEP);
            int y0 = pix_h - 0x20;
            int old_bits = 0;
            int new_bits = 0;
            for (int y = y0; y < y0 + 16; y++) {
                old_bits += sprite_lit_count(&vram[y * VRAM_STRIDE + (0x78 + row * RACK_STEP) / 8], 1);
                new_bits += sprite_lit_count(&vram[y * VRAM_STRIDE + (0x70 + row * RACK_STEP) / 8], 1);
            }
            if (old_bits != 0 || new_bits == 0) {
                char buf[112];
                snprintf(buf, sizeof buf, "drop row %d col %d old_bits=%d new_bits=%d",
                         row, col, old_bits, new_bits);
                fail("check_alien_march", buf);
                return;
            }
        }
    }

    pass("check_alien_march");
}

static void paint_edge_column(uint8_t *vram, uint16_t screen_hl)
{
    for (int i = 0; i < 0x17; i++) {
        uint16_t hl = (uint16_t)(screen_hl + i);
        int idx = vram_index_screen((uint8_t)(hl >> 8), (uint8_t)(hl & 0xFF));
        if (idx >= 0 && idx < VRAM_SIZE) {
            vram[idx] = 0xFF;
        }
    }
}

static void check_rack_bump_one_alien(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;

    vram_clear(vram);
    rack_init(&rack);
    for (int i = 1; i < 55; i++) {
        rack.alive[i] = 0;
    }
    rack.live_count = 1;
    rack.direction = 1;
    paint_edge_column(vram, 0x2524);
    rack_bump(&rack, vram);
    if (rack.delta_h != 0x03 || rack.delta_l != RACK_DOWN_DELTA || rack.direction != 0) {
        char buf[96];
        snprintf(buf, sizeof buf, "L_18F1: delta_h=%02X delta_l=%02X dir=%u want 03/F8/0",
                 rack.delta_h, rack.delta_l, rack.direction);
        fail("check_rack_bump_one_alien", buf);
        return;
    }

    rack_init(&rack);
    rack.direction = 0;
    paint_edge_column(vram, 0x3EA4);
    rack_bump(&rack, vram);
    if (rack.delta_h != 0xFE || rack.delta_l != RACK_DOWN_DELTA || rack.direction != 1) {
        char buf[96];
        snprintf(buf, sizeof buf, "right bump: delta_h=%02X delta_l=%02X dir=%u want FE/F8/1",
                 rack.delta_h, rack.delta_l, rack.direction);
        fail("check_rack_bump_one_alien", buf);
        return;
    }

    pass("check_rack_bump_one_alien");
}

static void check_rack_pix_h_bound(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;

    vram_clear(vram);
    rack_init(&rack);
    rack.direction = 0;
    rack.ref_h = 0x60;
    rack_bump(&rack, vram);
    if (rack.direction != 1 || rack.delta_h != 0xFE || rack.delta_l != RACK_DOWN_DELTA) {
        fail("check_rack_pix_h_bound", "right march must turn when ref_h > 5F even if bunkers are gone");
        return;
    }

    vram_clear(vram);
    rack_init(&rack);
    rack.direction = 1;
    rack.ref_h = 0x17;
    rack_bump(&rack, vram);
    if (rack.direction != 0 || rack.delta_h != 0x02 || rack.delta_l != RACK_DOWN_DELTA) {
        fail("check_rack_pix_h_bound", "left march must turn when ref_h < 18 even if bunkers are gone");
        return;
    }

    rack_init(&rack);
    for (int i = 0; i < 55; i++) {
        int c = i % 11;
        rack.alive[i] = (c == 4 || c == 5) ? 1 : 0;
    }
    rack.live_count = 10;
    rack.direction = 0;
    rack.ref_h = 0x60;
    rack_bump(&rack, vram);
    if (rack.delta_l != 0 || rack.direction != 0) {
        fail("check_rack_pix_h_bound", "two middle columns must not bump on ref_h alone at 60");
        return;
    }

    pass("check_rack_pix_h_bound");
}

static int saucer_vram_matches(const uint8_t *vram, uint8_t pix_h, uint8_t pix_l)
{
    int base = vram_index_pixel(pix_h, pix_l);
    if (base < 0) {
        return 0;
    }
    for (int row = 0; row < 24; row++) {
        if (vram[base + row * VRAM_STRIDE] != spr_ufo_data[row]) {
            return 0;
        }
    }
    return 1;
}

static int saucer_vram_clear(const uint8_t *vram, uint8_t pix_h, uint8_t pix_l)
{
    int base = vram_index_pixel(pix_h, pix_l);
    if (base < 0) {
        return 0;
    }
    for (int row = 0; row < 24; row++) {
        if (vram[base + row * VRAM_STRIDE] != 0) {
            return 0;
        }
    }
    return 1;
}

static void frame_tick(Rack *rack, Saucer *saucer, AlienShots *shots, Player *player, uint8_t *vram)
{
    rack_sim_frame(rack, vram);
    alien_shots_tick(shots, saucer, rack, player, vram);
    saucer_tick(saucer, rack, vram);
}

static void check_saucer(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;
    Saucer saucer;
    AlienShots shots;
    Player player;

    playfield_background(vram);
    rack_init(&rack);
    saucer_init(&saucer);
    alien_shots_init(&shots);
    player_init(&player);
    /* Mirror 1B86: sprite 1D64 at pix L D0, pix H 29, 18 rows, delta 02, timer 0600. */
    if (saucer.pix_l != 0xD0 || saucer.pix_h != 0x29 || saucer.rows != 0x18 ||
        saucer.delta_h != 0x02 || saucer.timer != 0x0600 || saucer.on_screen ||
        saucer.obj2_timer != 0x02) {
        fail("check_saucer", "saucer_init does not match ROM mirror 1B80");
        return;
    }

    for (int i = 0; i < 30; i++) {
        frame_tick(&rack, &saucer, &shots, &player, vram);
    }
    if (rack.ref_l != 0x78 || saucer.timer != 0x0600 || saucer.on_screen) {
        char buf[96];
        snprintf(buf, sizeof buf, "before drop ref_l=%02X timer=%04X on=%u; TimeToSaucer waits while 2009>=78",
                 rack.ref_l, saucer.timer, saucer.on_screen);
        fail("check_saucer", buf);
        return;
    }

    int dropped = 0;
    for (int i = 0; i < 60 * 12; i++) {
        frame_tick(&rack, &saucer, &shots, &player, vram);
        if (rack.ref_l != 0x78) {
            dropped = 1;
            break;
        }
    }
    if (!dropped || saucer.on_screen) {
        fail("check_saucer", "saucer appeared before the rack dropped");
        return;
    }
    uint16_t timer_after_drop = saucer.timer;
    frame_tick(&rack, &saucer, &shots, &player, vram);
    if (saucer.timer != (uint16_t)(timer_after_drop - 1)) {
        char buf[80];
        snprintf(buf, sizeof buf, "after drop timer %04X then %04X; TimeToSaucer DCX each frame",
                 timer_after_drop, saucer.timer);
        fail("check_saucer", buf);
        return;
    }

    int appeared = 0;
    for (int i = 0; i < 60 * 40; i++) {
        frame_tick(&rack, &saucer, &shots, &player, vram);
        if (saucer.on_screen) {
            appeared = 1;
            break;
        }
    }
    /* GameObj4 draws at 29. CompYToBeam may leave that H until the matching ISR adds delta 02. */
    if (!appeared || (saucer.pix_h != 0x29 && saucer.pix_h != 0x2B) ||
        saucer.pix_l != 0xD0 || saucer.delta_h != 0x02) {
        char buf[112];
        snprintf(buf, sizeof buf, "spawn on=%u H=%02X L=%02X delta=%02X want on H 29 or 2B L D0 delta 02",
                 saucer.on_screen, saucer.pix_h, saucer.pix_l, saucer.delta_h);
        fail("check_saucer", buf);
        return;
    }
    if (!saucer_vram_matches(vram, saucer.pix_h, saucer.pix_l)) {
        fail("check_saucer", "DrawSimpSprite did not write SpriteSaucer at the spawn HL");
        return;
    }
    if (saucer.pix_h == 0x29) {
        int moved = 0;
        for (int i = 0; i < 4; i++) {
            frame_tick(&rack, &saucer, &shots, &player, vram);
            if (saucer.pix_h == 0x2B) {
                moved = 1;
                break;
            }
        }
        if (!moved) {
            fail("check_saucer", "saucer stayed at H 29; GameObj4 adds delta 02");
            return;
        }
    }

    /* GameObj4 runs only when 2080==2. 2032 is copied once per frame and hits 2 every third frame. */
    uint8_t held = saucer.pix_h;
    int gap = 0;
    int stepped = 0;
    for (int i = 0; i < 6; i++) {
        frame_tick(&rack, &saucer, &shots, &player, vram);
        gap++;
        if (saucer.pix_h != held) {
            if (gap != 3 || saucer.pix_h != (uint8_t)(held + 2)) {
                char buf[96];
                snprintf(buf, sizeof buf, "H %02X -> %02X after %d frames; want +2 every 3 frames",
                         held, saucer.pix_h, gap);
                fail("check_saucer", buf);
                return;
            }
            held = saucer.pix_h;
            gap = 0;
            stepped++;
        }
    }
    if (stepped < 1) {
        fail("check_saucer", "saucer H did not advance");
        return;
    }

    int left = 0;
    for (int i = 0; i < 60 * 10; i++) {
        frame_tick(&rack, &saucer, &shots, &player, vram);
        if (!saucer.on_screen) {
            left = 1;
            break;
        }
    }
    if (!left || saucer.pix_h != 0x29 || saucer.delta_h != 0x02 || saucer.start) {
        char buf[112];
        snprintf(buf, sizeof buf, "exit on=%u H=%02X delta=%02X start=%u want reset H 29 delta 02",
                 saucer.on_screen, saucer.pix_h, saucer.delta_h, saucer.start);
        fail("check_saucer", buf);
        return;
    }
    /* ClearSmallSprite uses the exit H. The flight path stays at pix L D0. */
    for (uint8_t h = 0x28; h < 0xE1; h++) {
        if (!saucer_vram_clear(vram, h, 0xD0)) {
            char buf[64];
            snprintf(buf, sizeof buf, "saucer bytes remain at pix H %02X", h);
            fail("check_saucer", buf);
            return;
        }
    }

    pass("check_saucer");
}

static int player_vram_matches(const uint8_t *vram, uint8_t pix_h, uint8_t pix_l)
{
    int base = vram_index_pixel(pix_h, pix_l);
    if (base < 0) {
        return 0;
    }
    for (int row = 0; row < 16; row++) {
        if (vram[base + row * VRAM_STRIDE] != spr_player_ship_data[row]) {
            return 0;
        }
    }
    return 1;
}

static void check_player_move(void)
{
    uint8_t vram[VRAM_SIZE];
    Player player;

    scene_attract_draw_base(vram);
    player_init(&player);
    /* Mirror 1B10: 2010=00, 2011=80, 2015=FF, 201A=20, 201B=30, 201C=10. */
    if (player.timer_lo != 0x00 || player.timer_hi != 0x80 || player.alive != 0xFF ||
        player.pix_l != 0x20 || player.pix_h != 0x30 || player.rows != 0x10) {
        fail("check_player_move", "player_init does not match ROM mirror 1B10");
        return;
    }

    /* RunGameObjs decrements the 2010/2011 word. 2011 starts at 80, so 128 visits pass first. */
    for (int i = 0; i < 128; i++) {
        player_tick(&player, vram, 1, 0);
        if (player.pix_h != 0x30) {
            fail("check_player_move", "player moved before the 2010/2011 timer reached 0");
            return;
        }
    }

    player_tick(&player, vram, 1, 0);
    if (player.pix_h != 0x31 || player.pix_l != 0x20) {
        char buf[96];
        snprintf(buf, sizeof buf, "right H=%02X L=%02X; MovePlayerRight adds 1 to 201B",
                 player.pix_h, player.pix_l);
        fail("check_player_move", buf);
        return;
    }
    if (!player_vram_matches(vram, player.pix_h, player.pix_l)) {
        fail("check_player_move", "DrawSimpSprite did not write PlayerSprite at the new HL");
        return;
    }
    /* PlayerSprite row 0 is 00, so the vacated scanline stays blank without an erase. */
    {
        int old = vram_index_pixel(0x30, 0x20);
        if (old < 0 || vram[old] != 0) {
            fail("check_player_move", "player left a trail at the previous H");
            return;
        }
    }

    player_tick(&player, vram, 0, 1);
    if (player.pix_h != 0x30 || player.pix_l != 0x20) {
        fail("check_player_move", "MovePlayerLeft subtracts 1 from 201B");
        return;
    }

    player.pix_h = 0xD9;
    player_tick(&player, vram, 1, 0);
    if (player.pix_h != 0xD9) {
        fail("check_player_move", "MovePlayerRight must stop at 201B D9");
        return;
    }

    player.pix_h = 0x30;
    player_tick(&player, vram, 0, 1);
    if (player.pix_h != 0x30) {
        fail("check_player_move", "MovePlayerLeft must stop at 201B 30");
        return;
    }

    /* GameObj0 tests right before left, so both keys move right. */
    player.pix_h = 0x40;
    player_tick(&player, vram, 1, 1);
    if (player.pix_h != 0x41) {
        fail("check_player_move", "right and left together must take MovePlayerRight");
        return;
    }

    /* ROM does not reload 2010/2011 after MovePlayerRight; timer stays 0. */
    player.timer_lo = 0;
    player.timer_hi = 0;
    player.pix_h = 0x50;
    player_tick(&player, vram, 1, 0);
    player_tick(&player, vram, 1, 0);
    if (player.pix_h != 0x52) {
        fail("check_player_move", "second step should not wait on 2010/2011 again");
        return;
    }

    pass("check_player_move");
}

static int vram_bit(const uint8_t *vram, int x, int y)
{
    if (x < 0 || x >= SCREEN_WIDTH || y < 0 || y >= SCREEN_HEIGHT) {
        return 0;
    }
    return (vram[y * VRAM_STRIDE + (x >> 3)] >> (x & 7)) & 1;
}

/* PlayerShotSpr 0x0F, shift = pix L & 7. Landscape x = pix L, y = pix H - 0x20. */
static int shot_bolt_lit(const uint8_t *vram, uint8_t pix_h, uint8_t pix_l)
{
    int y = (int)pix_h - 0x20;
    int x = pix_l;
    for (int bit = 0; bit < 4; bit++) {
        if (!vram_bit(vram, x + bit, y)) {
            return 0;
        }
    }
    return 1;
}

static void ready_player(Player *player, uint8_t *vram)
{
    player_init(player);
    for (int i = 0; i < 128; i++) {
        player_tick(player, vram, 0, 0);
    }
    player_tick(player, vram, 0, 0);
}

static void check_player_shot(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;
    Player player;
    Saucer saucer;
    Shot shot;

    scene_attract_draw_base(vram);
    rack_init(&rack);
    player_init(&player);
    saucer_init(&saucer);
    shot_init(&shot);
    /* Mirror 1B20: status 00, pix L 28, pix H 30, 1 row, delta 04, bounce 00. */
    if (shot.status != 0x00 || shot.pix_l != 0x28 || shot.pix_h != 0x30 ||
        shot.rows != 0x01 || shot.delta_l != 0x04 || shot.fire_bounce != 0x00 ||
        shot.blow_timer != 0x10) {
        fail("check_player_shot", "shot_init does not match ROM mirror 1B20");
        return;
    }

    /* PlrFireOrDemo returns while the 2010/2011 player timer is still running. */
    shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
    if (shot.status != 0x00) {
        fail("check_player_shot", "fire started a shot before the player timer reached 0");
        return;
    }

    ready_player(&player, vram);
    shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
    if (shot.status != 0x01 || shot.fire_bounce != 0x01) {
        char buf[96];
        snprintf(buf, sizeof buf, "fire status=%02X bounce=%02X; PlrFireOrDemo sets 2025=1 and 202D=1",
                 shot.status, shot.fire_bounce);
        fail("check_player_shot", buf);
        return;
    }

    /* Next GameObj1 visit: InitPlyShot INR status, 202A = 201B+8, DrawShiftedSprite. */
    shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
    if (shot.status != 0x02 || shot.pix_h != (uint8_t)(player.pix_h + 8) || shot.pix_l != 0x28) {
        char buf[112];
        snprintf(buf, sizeof buf, "init status=%02X H=%02X L=%02X; InitPlyShot uses 201B+8 and keeps L 28",
                 shot.status, shot.pix_h, shot.pix_l);
        fail("check_player_shot", buf);
        return;
    }
    if (!shot_bolt_lit(vram, shot.pix_h, shot.pix_l)) {
        fail("check_player_shot", "DrawShiftedSprite did not write PlayerShotSpr 0x0F");
        return;
    }

    /* Hold fire: 202D stays set, so a second shot does not start. */
    uint8_t held_h = shot.pix_h;
    shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
    if (shot.status != 0x02 || shot.pix_l != 0x2C || shot.pix_h != held_h) {
        char buf[112];
        snprintf(buf, sizeof buf, "move status=%02X L=%02X H=%02X; MovePlyShot adds 202C=04 to 2029",
                 shot.status, shot.pix_l, shot.pix_h);
        fail("check_player_shot", buf);
        return;
    }
    if (!shot_bolt_lit(vram, shot.pix_h, shot.pix_l)) {
        fail("check_player_shot", "moved shot is missing PlayerShotSpr at the new L");
        return;
    }
    if (shot_bolt_lit(vram, held_h, 0x28)) {
        fail("check_player_shot", "EraseShifted left PlayerShotSpr at the previous L");
        return;
    }

    /* PlayerShotHit: status 02 and 2029 >= D8 sets miss status 03. Keep fire held. */
    int missed = 0;
    for (int i = 0; i < 80; i++) {
        uint8_t before = shot.pix_l;
        shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
        if (shot.status == 0x02 && shot.pix_l != (uint8_t)(before + 4)) {
            char buf[80];
            snprintf(buf, sizeof buf, "L %02X -> %02X; MovePlyShot adds 04", before, shot.pix_l);
            fail("check_player_shot", buf);
            return;
        }
        if (shot.status == 0x03) {
            missed = 1;
            break;
        }
    }
    if (!missed || shot.pix_l < 0xD8) {
        char buf[80];
        snprintf(buf, sizeof buf, "status=%02X L=%02X; miss when 2029 >= D8", shot.status, shot.pix_l);
        fail("check_player_shot", buf);
        return;
    }

    int reset = 0;
    for (int i = 0; i < 24; i++) {
        shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
        if (shot.status == 0x00) {
            reset = 1;
            break;
        }
    }
    if (!reset || shot.pix_l != 0x28 || shot.shot_count != 0x01) {
        char buf[96];
        snprintf(buf, sizeof buf, "reset status=%02X L=%02X count=%02X; EndOfBlowup restores mirror 1B25",
                 shot.status, shot.pix_l, shot.shot_count);
        fail("check_player_shot", buf);
        return;
    }
    /* Bounce is still set until the fire key is released. */
    shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
    if (shot.status != 0x00) {
        fail("check_player_shot", "held fire restarted a shot before 202D cleared");
        return;
    }
    shot_tick(&shot, &player, &saucer, &rack, vram, 0, NULL, NULL);
    shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
    if (shot.status != 0x01) {
        fail("check_player_shot", "release then press must set 2025=1 again");
        return;
    }
    /* Odd 208F leaves the next saucer start at H 29 delta +2 while 2084 is 0. */
    if (saucer.pix_h != 0x29 || saucer.delta_h != 0x02) {
        fail("check_player_shot", "odd shot count must keep saucer start H 29 delta 02");
        return;
    }

    pass("check_player_shot");
}

static void check_player_shot_hits_alien(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;
    Player player;
    Saucer saucer;
    Shot shot;
    int before;

    vram_clear(vram);
    rack_init(&rack);
    scene_attract_draw_rack(vram);
    rack_note_scene_drawn(&rack);
    before = rack_live_count(&rack);
    if (before != 55) {
        fail("check_player_shot_hits_alien", "rack_init should leave 55 live aliens");
        return;
    }

    player_init(&player);
    saucer_init(&saucer);
    shot_init(&shot);
  /* Default player H 30 → shot 202A = 38, bottom-row alien column 0 at H 38. */
    ready_player(&player, vram);
    shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
    shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
    if (shot.status != 0x02) {
        fail("check_player_shot_hits_alien", "expected moving shot status 02 after fire");
        return;
    }

    int killed = 0;
    for (int i = 0; i < 48 && shot.status == 0x02; i++) {
        shot_tick(&shot, &player, &saucer, &rack, vram, 0, NULL, NULL);
        if (rack_live_count(&rack) < before) {
            killed = 1;
            break;
        }
    }
    if (!killed || rack_live_count(&rack) != before - 1) {
        char buf[128];
        snprintf(buf, sizeof buf,
                 "status=%02X L=%02X H=%02X gate=%u live=%d (want kill via PlayerShotHit)",
                 shot.status, shot.pix_l, shot.pix_h, rack.alien_exploding, rack_live_count(&rack));
        fail("check_player_shot_hits_alien", buf);
        return;
    }
    if (shot.status != 0x05 && shot.status != 0x03 && shot.status != 0x04) {
        fail("check_player_shot_hits_alien", "shot status should reflect alien hit or blow-up");
        return;
    }

    pass("check_player_shot_hits_alien");
}

static int popcount8(uint8_t v)
{
    int n = 0;
    while (v) {
        n += v & 1;
        v >>= 1;
    }
    return n;
}

static int shield_lit_bits(const uint8_t *vram)
{
    int total = 0;
    for (int bunker = 0; bunker < 4; bunker++) {
        uint16_t hl = (uint16_t)(SHIELD_SCREEN_HL + (unsigned)bunker * SHIELD_SCREEN_STEP);
        int idx = vram_index_screen((uint8_t)(hl >> 8), (uint8_t)(hl & 0xFF));
        if (idx < 0) {
            continue;
        }
        for (int row = 0; row < SHIELD_ROWS; row++) {
            int row_idx = idx + row * VRAM_STRIDE;
            for (int b = 0; b < SHIELD_BYTES_PER_ROW; b++) {
                int at = row_idx + b;
                if (at >= 0 && at < VRAM_SIZE) {
                    total += popcount8(vram[at]);
                }
            }
        }
    }
    return total;
}

static void check_player_shot_hits_shield(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;
    Player player;
    Saucer saucer;
    Shot shot;
    int before;

    vram_clear(vram);
    scene_attract_draw_shields(vram);
    before = shield_lit_bits(vram);
    if (before < 64) {
        fail("check_player_shot_hits_shield", "shields did not blit into VRAM");
        return;
    }

    rack_init(&rack);
    player_init(&player);
    saucer_init(&saucer);
    shot_init(&shot);
    ready_player(&player, vram);
    /* Bunker 0 ConvToScr column: shot 202A = 201B+8 → HL 0x4030 (screen 0x2806). */
    player.pix_h = 0x38;
    shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
    shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
    if (shot.status != 0x02) {
        fail("check_player_shot_hits_shield", "expected moving shot after fire");
        return;
    }

    for (int i = 0; i < 64 && shot.status == 0x02; i++) {
        shot_tick(&shot, &player, &saucer, &rack, vram, 0, NULL, NULL);
    }
    if (shot.status != 0x03) {
        char buf[96];
        snprintf(buf, sizeof buf, "status=%02X L=%02X; want L_1530 blow-up on bunker hit",
                 shot.status, shot.pix_l);
        fail("check_player_shot_hits_shield", buf);
        return;
    }
    if (shot.pix_l >= 0xCE) {
        fail("check_player_shot_hits_shield", "shot reached saucer band instead of bunker");
        return;
    }

    int after = shield_lit_bits(vram);
    if (after >= before) {
        char buf[96];
        snprintf(buf, sizeof buf, "lit %d -> %d; bunker should lose pixels on hit", before, after);
        fail("check_player_shot_hits_shield", buf);
        return;
    }

    pass("check_player_shot_hits_shield");
}

static void check_shields_remember_restore_buffer(void)
{
    uint8_t vram[VRAM_SIZE];
    ShieldBank bank;
    int idx;

    vram_clear(vram);
    scene_attract_draw_shields(vram);
    int pristine = shield_lit_bits(vram);
    if (pristine < 64) {
        fail("check_shields_remember_restore_buffer", "shields did not blit");
        return;
    }

    idx = vram_index_screen((uint8_t)(SHIELD_SCREEN_HL >> 8), (uint8_t)(SHIELD_SCREEN_HL & 0xFF));
    if (idx < 0 || idx >= VRAM_SIZE) {
        fail("check_shields_remember_restore_buffer", "bunker 0 HL index");
        return;
    }
    vram[idx] = 0;
    int after_hole = shield_lit_bits(vram);
    if (after_hole >= pristine) {
        fail("check_shields_remember_restore_buffer", "expected bunker damage on VRAM before remember");
        return;
    }

    shields_remember(vram, bank);
    vram_clear(vram);
    if (shield_lit_bits(vram) != 0) {
        fail("check_shields_remember_restore_buffer", "VRAM should be empty after clear");
        return;
    }

    shields_restore(vram, bank);
    int restored = shield_lit_bits(vram);
    if (restored != after_hole) {
        char buf[128];
        snprintf(buf, sizeof buf, "restored lit=%d want=%d (RememberShields/RestoreShields)",
                 restored, after_hole);
        fail("check_shields_remember_restore_buffer", buf);
        return;
    }

    shields_init_template(bank);
    vram_clear(vram);
    shields_restore(vram, bank);
    int fresh = shield_lit_bits(vram);
    if (fresh < 64 || fresh != pristine) {
        fail("check_shields_remember_restore_buffer", "DrawShieldPl1 template restore mismatch");
        return;
    }

    pass("check_shields_remember_restore_buffer");
}

static void check_alien_shot_hits_shield(void)
{
    uint8_t vram[VRAM_SIZE];
    Player player;
    AlienShots shots;
    AlienShotObj bolt;

    player_init(&player);
    player.alive = PLAYER_ALIVE_OK;
    player.pix_h = 0x20;
    player.pix_l = 0x30;

    alien_shots_init(&shots);
    bolt = shots.plunger;
    bolt.status = 0x80;
    /* Same bunker column as check_player_shot_hits_shield (shot 202A = 201B+8). */
    bolt.pix_h = 0x40;

    int found = 0;
    int before = 0;
    int after = 0;
    uint8_t hit_l = 0;

    for (int trial = 0x90; trial >= 0x20; trial -= 4) {
        vram_clear(vram);
        scene_attract_draw_shields(vram);
        before = shield_lit_bits(vram);
        if (before < 64) {
            fail("check_alien_shot_hits_shield", "shields did not blit into VRAM");
            return;
        }
        bolt = shots.plunger;
        bolt.status = 0x80;
        bolt.pix_h = 0x40;
        bolt.pix_l = (uint8_t)trial;
        alien_shot_collide_at(&bolt, &player, vram);
        after = shield_lit_bits(vram);
        if ((bolt.status & 0x01) && after < before) {
            found = 1;
            hit_l = (uint8_t)trial;
            break;
        }
    }
    if (!found) {
        fail("check_alien_shot_hits_shield", "no pix_l caused bunker notch + shot blow-up");
        return;
    }
    if (player_shot_l_in_kill_band(hit_l)) {
        fail("check_alien_shot_hits_shield", "picked player kill band, not bunker");
        return;
    }

    pass("check_alien_shot_hits_shield");
}

static int saucer_explode_vram_matches(const uint8_t *vram, uint8_t pix_h, uint8_t pix_l)
{
    int base = vram_index_pixel(pix_h, pix_l);
    if (base < 0) {
        return 0;
    }
    for (int row = 0; row < 24; row++) {
        if (vram[base + row * VRAM_STRIDE] != spr_ufo_explode_data[row]) {
            return 0;
        }
    }
    return 1;
}

static void check_player_shot_hits_saucer(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;
    Player player;
    Saucer saucer;
    Shot shot;
    GameScore score;

    vram_clear(vram);
    scene_attract_draw_base(vram);
    rack_init(&rack);
    player_init(&player);
    saucer_init(&saucer);
    shot_init(&shot);
    memset(&score, 0, sizeof score);
    ready_player(&player, vram);

    /* UFO on screen at mirror defaults; rack gate simulates MovePlyShot overlap (2002). */
    saucer.on_screen = 1;
    saucer.start = 1;
    saucer.pix_h = 0x2B;
    saucer.pix_l = 0xD0;
    if (!saucer_vram_matches(vram, saucer.pix_h, saucer.pix_l)) {
        /* Draw like GameObj4 without a long march countdown. */
        int idx = vram_index_pixel(saucer.pix_h, saucer.pix_l);
        if (idx >= 0) {
            for (int row = 0; row < saucer.rows; row++) {
                vram[idx + row * VRAM_STRIDE] = spr_ufo_data[row];
            }
        }
    }

    shot.status = 0x02;
    shot.pix_l = 0xCC;
    shot.pix_h = 0x38;
    rack.alien_exploding = 1;
    if (!shot_bolt_lit(vram, shot.pix_h, shot.pix_l)) {
        int base = vram_index_pixel(shot.pix_h, shot.pix_l);
        if (base >= 0) {
            vram[base] = 0x0F;
        }
    }

    /* MovePlyShot adds 4 → L>=CE; PlayerShotHit → L_1579 */
    shot_tick(&shot, &player, &saucer, &rack, vram, 0, &score, NULL);
    if (shot.status != 0x04) {
        char buf[96];
        snprintf(buf, sizeof buf, "status=%02X L=%02X; want 04 after saucer band", shot.status, shot.pix_l);
        fail("check_player_shot_hits_saucer", buf);
        return;
    }
    if (!saucer.hit) {
        fail("check_player_shot_hits_saucer", "2085 saucer hit flag not set");
        return;
    }
    if (score.p1 != saucer_score_points_for_index(0)) {
        char buf[96];
        snprintf(buf, sizeof buf, "score=%u want %u", (unsigned)score.p1,
                 (unsigned)saucer_score_points_for_index(0));
        fail("check_player_shot_hits_saucer", buf);
        return;
    }
    if (rack.alien_exploding) {
        fail("check_player_shot_hits_saucer", "2002 gate should clear after L_154A");
        return;
    }
    if (shot_bolt_lit(vram, shot.pix_h, shot.pix_l)) {
        fail("check_player_shot_hits_saucer", "player shot should be erased in saucer band");
        return;
    }

    uint8_t saver_h = saucer.pix_h;
    uint8_t saver_l = saucer.pix_l;
    saucer_tick(&saucer, &rack, vram);
    if (!saucer_explode_vram_matches(vram, saver_h, saver_l)) {
        fail("check_player_shot_hits_saucer", "SpriteSaucerExp should appear after hit");
        return;
    }
    for (int i = 0; i < 40 && saucer.on_screen; i++) {
        saucer_tick(&saucer, &rack, vram);
    }
    if (saucer.on_screen || saucer.hit) {
        fail("check_player_shot_hits_saucer", "UFO slot should clear after explode timer");
        return;
    }
    if (!saucer_vram_clear(vram, saver_h, saver_l)) {
        fail("check_player_shot_hits_saucer", "UFO VRAM should be empty after explode");
        return;
    }

    shot_tick(&shot, &player, &saucer, &rack, vram, 0, &score, NULL);
    if (shot.status != 0x00) {
        fail("check_player_shot_hits_saucer", "status 04 should EndOfBlowup to idle");
        return;
    }
    if (shot.saucer_scr_idx != 1) {
        fail("check_player_shot_hits_saucer", "208D should advance after EndOfBlowup");
        return;
    }

    pass("check_player_shot_hits_saucer");
}

static void check_alien_shot(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;
    Saucer saucer;
    Player player;
    AlienShots shots;

    scene_attract_draw_base(vram);
    rack_init(&rack);
    saucer_init(&saucer);
    player_init(&player);
    alien_shots_init(&shots);
    /* Mirror 1B32 timer 02, 1B7E is outside this check. 207E starts FC. 206A starts 30. */
    if (shots.obj2_timer != 0x02 || shots.delta_l != 0xFC || shots.roll.blow != 0x04 ||
        shots.plunger.use_table != 0x01 || shots.squiggly.spr_lo != 0xD0 ||
        player.fire_delay != 0x30 || player.shots_ok != 0) {
        fail("check_alien_shot", "alien_shots_init does not match ROM mirror shot slots");
        return;
    }

    for (int i = 0; i < 128; i++) {
        player_tick(&player, vram, 0, 0);
        alien_shots_tick(&shots, &saucer, &rack, &player, vram);
        if (shots.roll.status || shots.plunger.status || shots.squiggly.status) {
            fail("check_alien_shot", "alien shot started before the player timer reached 0");
            return;
        }
    }

    int fired = 0;
    for (int i = 0; i < 180; i++) {
        player_tick(&player, vram, 0, 0);
        alien_shots_tick(&shots, &saucer, &rack, &player, vram);
        if (shots.roll.status & 0x80 || shots.plunger.status & 0x80 || shots.squiggly.status & 0x80) {
            fired = 1;
            break;
        }
    }
    if (!player.shots_ok) {
        fail("check_alien_shot", "2069 stayed clear after 206A counted down from 30");
        return;
    }
    if (!fired) {
        fail("check_alien_shot", "no alien shot became active after 2069");
        return;
    }

    AlienShotObj *live = NULL;
    if (shots.roll.status & 0x80) {
        live = &shots.roll;
    } else if (shots.plunger.status & 0x80) {
        live = &shots.plunger;
    } else {
        live = &shots.squiggly;
    }
    uint8_t start_l = live->pix_l;
    int moved = 0;
    for (int i = 0; i < 12; i++) {
        player_tick(&player, vram, 0, 0);
        alien_shots_tick(&shots, &saucer, &rack, &player, vram);
        if (live->pix_l != start_l) {
            if (live->pix_l != (uint8_t)(start_l + shots.delta_l) &&
                live->pix_l != (uint8_t)(start_l - 4)) {
                char buf[96];
                snprintf(buf, sizeof buf, "L %02X -> %02X; alien shot adds 207E", start_l, live->pix_l);
                fail("check_alien_shot", buf);
                return;
            }
            moved = 1;
            break;
        }
    }
    if (!moved) {
        fail("check_alien_shot", "active alien shot did not step pix L");
        return;
    }
    if (live->pix_l >= start_l) {
        fail("check_alien_shot", "alien shot pix L must decrease toward the player");
        return;
    }
    {
        int idx = vram_index_pixel(live->pix_h, live->pix_l);
        int lit = 0;
        if (idx >= 0) {
            for (int row = 0; row < live->rows; row++) {
                int dest = idx + row * VRAM_STRIDE;
                if (dest >= 0 && dest < VRAM_SIZE && vram[dest]) {
                    lit = 1;
                }
                if (dest + 1 >= 0 && dest + 1 < VRAM_SIZE && vram[dest + 1]) {
                    lit = 1;
                }
            }
        }
        if (!lit) {
            fail("check_alien_shot", "DrawSprCollision did not write the alien shot sprite");
            return;
        }
    }

    pass("check_alien_shot");
}

static int player_ship_lit(const uint8_t *vram)
{
    int idx = vram_index_pixel(PLAYER_PIX_H, PLAYER_PIX_L);
    if (idx < 0) {
        return 0;
    }
    for (int row = 0; row < 16; row++) {
        int dest = idx + row * VRAM_STRIDE;
        if (dest >= 0 && dest < VRAM_SIZE && vram[dest]) {
            return 1;
        }
    }
    return 0;
}

static int ships_hold_slot_matches(const uint8_t *vram, uint16_t screen_hl)
{
    int idx = vram_index_screen((uint8_t)(screen_hl >> 8), (uint8_t)(screen_hl & 0xFF));
    if (idx < 0) {
        return 0;
    }
    for (int row = 0; row < SHIPS_HOLD_ROWS; row++) {
        int at = idx + row * VRAM_STRIDE;
        if (at < 0 || at >= VRAM_SIZE || vram[at] != spr_player_ship_data[row]) {
            return 0;
        }
    }
    return 1;
}

static int ships_hold_slot_empty(const uint8_t *vram, uint16_t screen_hl)
{
    int idx = vram_index_screen((uint8_t)(screen_hl >> 8), (uint8_t)(screen_hl & 0xFF));
    if (idx < 0) {
        return 0;
    }
    for (int row = 0; row < SHIPS_HOLD_ROWS; row++) {
        int at = idx + row * VRAM_STRIDE;
        if (at >= 0 && at < VRAM_SIZE && vram[at]) {
            return 0;
        }
    }
    return 1;
}

static void check_lives_hold_indicators(void)
{
    uint8_t vram[VRAM_SIZE];
    Player player;

    vram_clear(vram);
    player_init(&player);
    player_draw_lives_hold(vram, &player);
    if (player_lives_reserve_count(&player) != PLAYER_LIVES_DEFAULT - 1) {
        fail("check_lives_hold_indicators", "reserve count should be total minus active ship");
        return;
    }
    if (!ships_hold_slot_matches(vram, SHIPS_HOLD_SCREEN_HL) ||
        !ships_hold_slot_matches(vram, (uint16_t)(SHIPS_HOLD_SCREEN_HL + SHIPS_HOLD_SCREEN_STEP))) {
        fail("check_lives_hold_indicators", "expected two reserve ships at 0x2701 and 0x2901");
        return;
    }
    if (!ships_hold_slot_empty(vram, (uint16_t)(SHIPS_HOLD_SCREEN_HL + 2 * SHIPS_HOLD_SCREEN_STEP))) {
        fail("check_lives_hold_indicators", "third hold slot should be cleared");
        return;
    }

    vram_clear(vram);
    scene_attract_draw_status(vram);
    if (!ships_hold_slot_matches(vram, SHIPS_HOLD_SCREEN_HL) ||
        !ships_hold_slot_matches(vram, (uint16_t)(SHIPS_HOLD_SCREEN_HL + SHIPS_HOLD_SCREEN_STEP))) {
        fail("check_lives_hold_indicators", "DrawStatus should paint two reserve icons");
        return;
    }

    player.lives = 2;
    player_draw_lives_hold(vram, &player);
    if (!ships_hold_slot_matches(vram, SHIPS_HOLD_SCREEN_HL) ||
        !ships_hold_slot_empty(vram, (uint16_t)(SHIPS_HOLD_SCREEN_HL + SHIPS_HOLD_SCREEN_STEP))) {
        fail("check_lives_hold_indicators", "one reserve ship after lives=2");
        return;
    }

    pass("check_lives_hold_indicators");
}

static void check_alien_shot_kills_player(void)
{
    uint8_t vram[VRAM_SIZE];
    Player player;
    AlienShots shots;

    vram_clear(vram);
    player_init(&player);
    ready_player(&player, vram);
    scene_attract_draw_player(vram);
    if (!player_ship_lit(vram)) {
        fail("check_alien_shot_kills_player", "player ship not in VRAM");
        return;
    }

    alien_shots_init(&shots);
    AlienShotObj *bolt = &shots.plunger;
    bolt->status = 0x80;
    /* Overlap player at ROM HL; shot L in 1E<=L<27 (verified against DrawSprCollision). */
    bolt->pix_l = PLAYER_PIX_L;
    bolt->pix_h = 0x38;
    alien_shot_collide_at(bolt, &player, vram);

    if (player.alive == PLAYER_ALIVE_OK) {
        fail("check_alien_shot_kills_player",
             "VRAM overlap in band 1E<=L<27 should clear 2015");
        return;
    }
    if (!(bolt->status & 0x01)) {
        fail("check_alien_shot_kills_player", "alien shot should enter blow-up status");
        return;
    }
    if (player_ship_lit(vram)) {
        fail("check_alien_shot_kills_player", "player ship should be erased from VRAM");
        return;
    }
    if (player.die_timer != PLAYER_DEATH_TICKS) {
        fail("check_alien_shot_kills_player", "hit should start DrawPlayerDie timer");
        return;
    }

    pass("check_alien_shot_kills_player");
}

static void check_player_death_respawn(void)
{
    uint8_t vram[VRAM_SIZE];
    Player player;
    Shot shot;
    Saucer saucer;
    Rack rack;
    AlienShots shots;
    AlienShotObj *bolt;

    vram_clear(vram);
    player_init(&player);
    if (player.lives != PLAYER_LIVES_DEFAULT) {
        fail("check_player_death_respawn", "mirror stash should start at 3 ships");
        return;
    }
    ready_player(&player, vram);
    scene_attract_draw_player(vram);
    saucer_init(&saucer);
    rack_init(&rack);
    shot_init(&shot);
    shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
    shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
    if (shot.status != 0x02) {
        fail("check_player_death_respawn", "expected in-flight shot before player hit");
        return;
    }

    alien_shots_init(&shots);
    bolt = &shots.plunger;
    bolt->status = 0x80;
    bolt->pix_l = PLAYER_PIX_L;
    bolt->pix_h = 0x38;
    alien_shot_collide_at(bolt, &player, vram);
    if (player.die_timer == 0) {
        fail("check_player_death_respawn", "alien hit should start death sequence");
        return;
    }

    for (int i = 0; i < PLAYER_DEATH_TICKS; i++) {
        shot_tick(&shot, &player, &saucer, &rack, vram, 0, NULL, NULL);
        player_tick(&player, vram, 0, 0);
    }
    if (shot.status != 0x00) {
        fail("check_player_death_respawn", "player shot should cancel when 2015 is not FF");
        return;
    }
    if (player.alive != PLAYER_ALIVE_OK) {
        fail("check_player_death_respawn", "RemoveShip should respawn while lives remain");
        return;
    }
    if (player.lives != PLAYER_LIVES_DEFAULT - 1) {
        char buf[64];
        snprintf(buf, sizeof buf, "lives=%u want %u", player.lives, PLAYER_LIVES_DEFAULT - 1);
        fail("check_player_death_respawn", buf);
        return;
    }
    if (!player_ship_lit(vram)) {
        fail("check_player_death_respawn", "respawn should redraw PlayerSprite");
        return;
    }
    if (player_lives_reserve_count(&player) != 1 ||
        !ships_hold_slot_matches(vram, SHIPS_HOLD_SCREEN_HL) ||
        !ships_hold_slot_empty(vram, (uint16_t)(SHIPS_HOLD_SCREEN_HL + SHIPS_HOLD_SCREEN_STEP))) {
        fail("check_player_death_respawn", "RemoveShip should leave one reserve icon");
        return;
    }

    pass("check_player_death_respawn");
}

static void fill_game_boot(GameBoot *boot, uint8_t *vram, Player *player, Rack *rack, Shot *shot)
{
    boot->vram = vram;
    boot->player = player;
    boot->rack = rack;
    boot->shot = shot;
    boot->saucer = NULL;
    boot->alien_shots = NULL;
    boot->score = NULL;
}

static int game_over_banner_lit(const uint8_t *vram)
{
    /* L_16C9 HL 0x2D18: first letter is 8 rows with stride 32 in VRAM. */
    int idx = vram_index_screen(0x2D, 0x18);
    if (idx < 0) {
        return 0;
    }
    for (int row = 0; row < 8; row++) {
        if (vram[idx + row * VRAM_STRIDE] != 0) {
            return 1;
        }
    }
    return 0;
}

static void check_invasion_game_over(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;
    Player player;
    Shot shot;
    Game game;
    GameBoot boot;

    memset(vram, 0, sizeof vram);
    rack_init(&rack);
    player_init(&player);
    shot_init(&shot);
    game_init(&game);
    game.mode = GAME_MODE_PLAY;
    fill_game_boot(&boot, vram, &player, &rack, &shot);
    scene_attract_draw_base(vram);
    scene_attract_draw_player(vram);

    rack.invaded = 1;
    rack.player_ok = 1;

    game_tick(&game, &boot, &shot);
    if (rack.player_ok != 0) {
        fail("check_invasion_game_over", "2068 player_ok should clear on invasion");
        return;
    }
    if (player.die_timer == 0) {
        fail("check_invasion_game_over", "invasion should start L_16E6 player death");
        return;
    }

    while (player.die_timer > 0) {
        player_tick(&player, vram, 0, 0);
    }
    game_tick(&game, &boot, &shot);
    if (!game.over_active) {
        fail("check_invasion_game_over", "expected L_16C9 game-over hold after death");
        return;
    }
    if (!game_over_banner_lit(vram)) {
        fail("check_invasion_game_over", "GAME OVER banner missing at 0x2D18");
        return;
    }
    if (player.lives != 0) {
        fail("check_invasion_game_over", "invasion should zero reserve stash for attract");
        return;
    }

    game.over_timer = 1;
    game_tick(&game, &boot, &shot);
    if (game.mode != GAME_MODE_ATTRACT) {
        fail("check_invasion_game_over", "20EF should return to attract after hold");
        return;
    }

    pass("check_invasion_game_over");
}

static void check_lives_game_over(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;
    Player player;
    Shot shot;
    Game game;
    GameBoot boot;

    memset(vram, 0, sizeof vram);
    rack_init(&rack);
    player_init(&player);
    shot_init(&shot);
    game_init(&game);
    game.mode = GAME_MODE_PLAY;
    fill_game_boot(&boot, vram, &player, &rack, &shot);
    scene_attract_draw_base(vram);
    scene_attract_draw_player(vram);

    player.lives = 1;
    player_hit_by_alien_shot(&player, vram);
    while (player.die_timer > 0) {
        player_tick(&player, vram, 0, 0);
    }
    if (player.lives != 0 || player.alive == PLAYER_ALIVE_OK) {
        fail("check_lives_game_over", "RemoveShip should consume last ship before L_16C9");
        return;
    }

    game_tick(&game, &boot, &shot);
    if (!game.over_active || !game_over_banner_lit(vram)) {
        fail("check_lives_game_over", "expected L_16C9 after last ship");
        return;
    }
    if (rack.player_ok != 0) {
        fail("check_lives_game_over", "2068 should clear when round ends");
        return;
    }

    game.over_timer = 1;
    game_tick(&game, &boot, &shot);
    if (game.mode != GAME_MODE_ATTRACT) {
        fail("check_lives_game_over", "20EF should return to attract after hold");
        return;
    }

    pass("check_lives_game_over");
}

static int message_column_lit(const uint8_t *vram, uint16_t screen_hl)
{
    int idx = vram_index_screen((uint8_t)(screen_hl >> 8), (uint8_t)(screen_hl & 0xFF));
    if (idx < 0) {
        return 0;
    }
    for (int row = 0; row < 8; row++) {
        int at = idx + row * VRAM_STRIDE;
        if (at >= 0 && at < VRAM_SIZE && vram[at] != 0) {
            return 1;
        }
    }
    return 0;
}

static void check_attract_insert_coin(void)
{
    uint8_t vram[VRAM_SIZE];

    vram_clear(vram);
    scene_attract_draw_base(vram);
    scene_attract_draw_wait_start(vram, 0x00);
    if (!message_column_lit(vram, 0x2C11)) {
        fail("check_attract_insert_coin", "expected MessageCoin glyphs at 0x2C11 with no credits");
        return;
    }
    scene_attract_draw_wait_start(vram, 0x01);
    if (!message_column_lit(vram, 0x2810)) {
        fail("check_attract_insert_coin", "expected 1-player prompt at 0x2810 with one credit");
        return;
    }
    scene_attract_draw_wait_start(vram, 0x02);
    if (message_column_lit(vram, 0x2C11)) {
        fail("check_attract_insert_coin", "MessageCoin at 0x2C11 should clear when credits >= 2");
        return;
    }
    if (!message_column_lit(vram, 0x2810)) {
        fail("check_attract_insert_coin", "expected 1-or-2 prompt at 0x2810 with two credits");
        return;
    }
    pass("check_attract_insert_coin");
}

static void check_attract_demo_auto_fire(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;
    Player player;
    Saucer saucer;
    Shot shot;
    Game game;
    GameBoot boot;

    vram_clear(vram);
    rack_init(&rack);
    player_init(&player);
    saucer_init(&saucer);
    shot_init(&shot);
    game_init(&game);
    game.attract_timer = GAME_ATTRACT_DEMO_DELAY_FRAMES;
    fill_game_boot(&boot, vram, &player, &rack, &shot);
    boot.saucer = &saucer;
    scene_attract_draw_wait_start(vram, 0);

    game_attract_tick(&game, &boot);
    if (!game_demo_active(&game)) {
        fail("check_attract_demo_auto_fire", "expected L_0B4A demo after INSERT COIN delay");
        return;
    }

    ready_player(&player, vram);
    shot_tick(&shot, &player, &saucer, &rack, vram, 0, NULL, &game);
    if (shot.status != 0x01) {
        char buf[80];
        snprintf(buf, sizeof buf, "PlrFireOrDemo L_1652 want 2025=01 got %02X", shot.status);
        fail("check_attract_demo_auto_fire", buf);
        return;
    }

    int right = 0;
    int left = 0;
    demo_player_inputs(&game, &right, &left);
    if (right != 1 || left != 0) {
        fail("check_attract_demo_auto_fire", "first DemoCommands byte 0x01 should move right");
        return;
    }

    pass("check_attract_demo_auto_fire");
}

static void check_attract_credit_start(void)
{
    uint8_t vram[VRAM_SIZE];
    Rack rack;
    Player player;
    Shot shot;
    Saucer saucer;
    AlienShots alien_shots;
    GameScore score;
    Game game;
    GameBoot boot;

    vram_clear(vram);
    game_init(&game);
    rack_init(&rack);
    player_init(&player);
    shot_init(&shot);
    saucer_init(&saucer);
    alien_shots_init(&alien_shots);
    memset(&score, 0, sizeof score);
    boot = (GameBoot){
        .player = &player,
        .rack = &rack,
        .saucer = &saucer,
        .shot = &shot,
        .alien_shots = &alien_shots,
        .score = &score,
        .vram = vram,
    };

    game_add_credit(&game, &boot);
    if (game.credits != 0x01) {
        fail("check_attract_credit_start", "coin should leave one credit in 20EB");
        return;
    }

    game_start_new_game(&game, &boot, 0);
    if (game.mode != GAME_MODE_PLAY || game.credits != 0x00 || game.two_players != 0) {
        fail("check_attract_credit_start", "1P start should consume credit and enter play");
        return;
    }
    if (rack.live_count != 55) {
        fail("check_attract_credit_start", "NewGame should InitRack with 55 aliens");
        return;
    }

    game_init(&game);
    game.credits = 0x02;
    game_start_new_game(&game, &boot, 1);
    if (game.two_players != 1 || game.credits != 0x01) {
        fail("check_attract_credit_start", "2P start should set 20CE and leave one credit");
        return;
    }

    pass("check_attract_credit_start");
}

static void check_demo_all(void)
{
    if (sprite_catalog_count != 22 || FONT_GLYPH_COUNT != 64) {
        fail("check_demo_all", "catalog is not 22 sprites and 64 glyphs");
        return;
    }

    uint32_t font[DEMO_FONT_WIDTH * DEMO_FONT_HEIGHT];
    demo_draw_font_sheet(font);
    int font_expect = 0;
    for (int code = 0; code < FONT_GLYPH_COUNT; code++) {
        font_expect += demo_glyph_lit(font_glyphs[code]) * DEMO_SCALE * DEMO_SCALE;
    }
    int font_got = rgb_lit_count(font, DEMO_FONT_WIDTH * DEMO_FONT_HEIGHT);
    if (font_got != font_expect) {
        char buf[96];
        snprintf(buf, sizeof buf, "font sheet lit=%d want %d", font_got, font_expect);
        fail("check_demo_all", buf);
        return;
    }

    uint32_t sheet[DEMO_SPRITE_SHEET_WIDTH * DEMO_SPRITE_SHEET_HEIGHT];
    demo_draw_sprite_sheet(sheet);
    int sprite_expect = 0;
    for (size_t i = 0; i < sprite_catalog_count; i++) {
        int visible = demo_sprite_visible_lit(&sprite_catalog[i]);
        if (visible <= 0) {
            char buf[96];
            snprintf(buf, sizeof buf, "sprite %s has no visible bits", sprite_catalog[i].id);
            fail("check_demo_all", buf);
            return;
        }
        sprite_expect += visible * DEMO_SCALE * DEMO_SCALE;
    }
    int sprite_got = rgb_lit_count(sheet, DEMO_SPRITE_SHEET_WIDTH * DEMO_SPRITE_SHEET_HEIGHT);
    if (sprite_got != sprite_expect) {
        char buf[96];
        snprintf(buf, sizeof buf, "sprite sheet lit=%d want %d", sprite_got, sprite_expect);
        fail("check_demo_all", buf);
        return;
    }
    pass("check_demo_all");
}

static int dump_demo_images(const char *out_dir)
{
    uint32_t font[DEMO_FONT_WIDTH * DEMO_FONT_HEIGHT];
    demo_draw_font_sheet(font);
    char path[512];
    snprintf(path, sizeof path, "%s/demo_font.ppm", out_dir);
    if (write_ppm(path, font, DEMO_FONT_WIDTH, DEMO_FONT_HEIGHT) != 0) {
        return -1;
    }
    printf("wrote %s (%dx%d, %d glyphs)\n", path, DEMO_FONT_WIDTH, DEMO_FONT_HEIGHT, FONT_GLYPH_COUNT);

    uint32_t sheet[DEMO_SPRITE_SHEET_WIDTH * DEMO_SPRITE_SHEET_HEIGHT];
    demo_draw_sprite_sheet(sheet);
    snprintf(path, sizeof path, "%s/demo_sprites.ppm", out_dir);
    if (write_ppm(path, sheet, DEMO_SPRITE_SHEET_WIDTH, DEMO_SPRITE_SHEET_HEIGHT) != 0) {
        return -1;
    }
    printf("wrote %s (%dx%d, %zu sprites)\n", path, DEMO_SPRITE_SHEET_WIDTH, DEMO_SPRITE_SHEET_HEIGHT,
           sprite_catalog_count);

    uint32_t one[DEMO_SPRITE_IMAGE_MAX_W * DEMO_SPRITE_IMAGE_MAX_H];
    for (size_t i = 0; i < sprite_catalog_count; i++) {
        int w = 0;
        int h = 0;
        demo_draw_sprite_image(&sprite_catalog[i], one, &w, &h);
        snprintf(path, sizeof path, "%s/demo_sprite_%s.ppm", out_dir, sprite_catalog[i].id);
        if (write_ppm(path, one, w, h) != 0) {
            return -1;
        }
        printf("wrote %s (%dx%d)\n", path, w, h);
    }
    return 0;
}

#ifdef HAVE_GTK
static uint32_t *g_show_pixels;
static int g_show_scale = 2;

static gboolean on_draw(GtkWidget *widget, cairo_t *cr, gpointer data)
{
    (void)data;
    int w = PORTRAIT_WIDTH * g_show_scale;
    int h = PORTRAIT_HEIGHT * g_show_scale;
    gtk_widget_set_size_request(widget, w, h);
    for (int y = 0; y < PORTRAIT_HEIGHT; y++) {
        for (int x = 0; x < PORTRAIT_WIDTH; x++) {
            uint32_t p = g_show_pixels[y * PORTRAIT_WIDTH + x];
            cairo_set_source_rgb(cr,
                                 ((p >> 0) & 0xFF) / 255.0,
                                 ((p >> 8) & 0xFF) / 255.0,
                                 ((p >> 16) & 0xFF) / 255.0);
            cairo_rectangle(cr, x * g_show_scale, y * g_show_scale, g_show_scale, g_show_scale);
            cairo_fill(cr);
        }
    }
    return FALSE;
}

static void show_gtk(uint32_t *portrait)
{
    g_show_pixels = portrait;
    gtk_init(0, NULL);
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "invaders-native scene_attract");
    gtk_window_set_default_size(GTK_WINDOW(win), PORTRAIT_WIDTH * g_show_scale, PORTRAIT_HEIGHT * g_show_scale);
    GtkWidget *area = gtk_drawing_area_new();
    gtk_container_add(GTK_CONTAINER(win), area);
    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(area, "draw", G_CALLBACK(on_draw), NULL);
    gtk_widget_show_all(win);
    gtk_main();
}
#endif

int main(int argc, char **argv)
{
    const char *out_dir = ".";
    int one = 0;
    int show = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            out_dir = argv[++i];
        } else if (strcmp(argv[i], "--one") == 0) {
            one = 1;
        } else if (strcmp(argv[i], "--show") == 0) {
            show = 1;
        } else {
            fprintf(stderr, "usage: %s [-o dir] [--one] [--show]\n", argv[0]);
            return 2;
        }
    }

    if (mkdir_p(out_dir) != 0) {
        return 1;
    }

    uint32_t land[SCREEN_WIDTH * SCREEN_HEIGHT];

    if (one) {
        if (dump_landscape(out_dir, "one_alien", scene_one_alien_center, land) != 0) {
            return 1;
        }
        return 0;
    }

    check_shifter_uses_pix_l();
    check_player_landscape_top();
    check_rack_bunkers_aliens();
    check_font_glyphs();
    check_demo_all();
    check_rack_wait_draw();
    check_alien_march();
    check_rack_bump_one_alien();
    check_rack_pix_h_bound();
    check_saucer();
    check_player_move();
    check_player_shot();
    check_player_shot_hits_alien();
    check_player_shot_hits_shield();
    check_shields_remember_restore_buffer();
    check_alien_shot_hits_shield();
    check_player_shot_hits_saucer();
    check_alien_shot();
    check_alien_shot_kills_player();
    check_lives_hold_indicators();
    check_player_death_respawn();
    check_invasion_game_over();
    check_lives_game_over();
    check_attract_insert_coin();
    check_attract_demo_auto_fire();
    check_attract_credit_start();

    if (dump_landscape(out_dir, "scene_one_alien", scene_one_alien_center, land) != 0 ||
        dump_landscape(out_dir, "scene_player", scene_attract_draw_player, land) != 0 ||
        dump_landscape(out_dir, "scene_rack", scene_attract_draw_rack, land) != 0 ||
        dump_landscape(out_dir, "scene_shields", scene_attract_draw_shields, land) != 0 ||
        dump_landscape(out_dir, "scene_status", scene_attract_draw_status, land) != 0 ||
        dump_landscape(out_dir, "scene_attract", scene_attract_draw, land) != 0 ||
        dump_demo_images(out_dir) != 0) {
        return 1;
    }

    if (g_fails) {
        fprintf(stderr, "%d check(s) failed\n", g_fails);
        return 1;
    }

    /* Landscape march frame after the first rack step. PPM stays unrotated. */
    {
        uint8_t vram[VRAM_SIZE];
        Rack rack;
        scene_attract_draw_base(vram);
        rack_init(&rack);
        for (int i = 0; i < 56; i++) {
            rack_sim_frame(&rack, vram);
        }
        vram_write_rgb(vram, land);
        char path[512];
        snprintf(path, sizeof path, "%s/scene_march.ppm", out_dir);
        if (write_ppm(path, land, SCREEN_WIDTH, SCREEN_HEIGHT) != 0) {
            return 1;
        }
        printf("wrote %s (%dx%d landscape, no rotate)\n", path, SCREEN_WIDTH, SCREEN_HEIGHT);
    }

    /* Landscape saucer frame after GameObj4 first puts it on screen. PPM stays unrotated. */
    {
        uint8_t vram[VRAM_SIZE];
        Rack rack;
        Saucer saucer;
        AlienShots shots;
        Player player;
        scene_attract_draw_base(vram);
        rack_init(&rack);
        saucer_init(&saucer);
        alien_shots_init(&shots);
        player_init(&player);
        for (int i = 0; i < 60 * 50; i++) {
            frame_tick(&rack, &saucer, &shots, &player, vram);
            if (saucer.on_screen) {
                break;
            }
        }
        vram_write_rgb(vram, land);
        char path[512];
        snprintf(path, sizeof path, "%s/scene_saucer.ppm", out_dir);
        if (write_ppm(path, land, SCREEN_WIDTH, SCREEN_HEIGHT) != 0) {
            return 1;
        }
        printf("wrote %s (%dx%d landscape, no rotate)\n", path, SCREEN_WIDTH, SCREEN_HEIGHT);
    }

    /* Landscape player shot after InitPlyShot and a few MovePlyShot steps. PPM stays unrotated. */
    {
        uint8_t vram[VRAM_SIZE];
        Rack rack;
        Player player;
        Saucer saucer;
        Shot shot;
        scene_attract_draw_base(vram);
        rack_init(&rack);
        saucer_init(&saucer);
        shot_init(&shot);
        ready_player(&player, vram);
        shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
        for (int i = 0; i < 8; i++) {
            shot_tick(&shot, &player, &saucer, &rack, vram, 1, NULL, NULL);
        }
        vram_write_rgb(vram, land);
        char path[512];
        snprintf(path, sizeof path, "%s/scene_shot.ppm", out_dir);
        if (write_ppm(path, land, SCREEN_WIDTH, SCREEN_HEIGHT) != 0) {
            return 1;
        }
        printf("wrote %s (%dx%d landscape, no rotate)\n", path, SCREEN_WIDTH, SCREEN_HEIGHT);
    }

    /* Landscape alien shot after HandleAlienShot fires and steps pix L. PPM stays unrotated. */
    {
        uint8_t vram[VRAM_SIZE];
        Rack rack;
        Saucer saucer;
        Player player;
        AlienShots shots;
        scene_attract_draw_base(vram);
        rack_init(&rack);
        saucer_init(&saucer);
        player_init(&player);
        alien_shots_init(&shots);
        int shown = 0;
        for (int i = 0; i < 400; i++) {
            rack_sim_frame(&rack, vram);
            player_tick(&player, vram, 0, 0);
            alien_shots_tick(&shots, &saucer, &rack, &player, vram);
            if ((shots.roll.status & 0x80) && !(shots.roll.status & 0x01) && shots.roll.steps > 2) {
                shown = 1;
                break;
            }
        }
        if (!shown) {
            fprintf(stderr, "scene_alien_shot: rolling shot did not appear\n");
            return 1;
        }
        vram_write_rgb(vram, land);
        char path[512];
        snprintf(path, sizeof path, "%s/scene_alien_shot.ppm", out_dir);
        if (write_ppm(path, land, SCREEN_WIDTH, SCREEN_HEIGHT) != 0) {
            return 1;
        }
        printf("wrote %s (%dx%d landscape, no rotate)\n", path, SCREEN_WIDTH, SCREEN_HEIGHT);
    }

    printf("all checks passed\n");

    if (show) {
#ifdef HAVE_GTK
        uint8_t vram[VRAM_SIZE];
        uint32_t portrait[PORTRAIT_WIDTH * PORTRAIT_HEIGHT];
        scene_attract_draw(vram);
        vram_write_rgb(vram, land);
        display_compose_frame(land, portrait);
        show_gtk(portrait);
#else
        fprintf(stderr, "--show requires GTK (rebuild with gtk+-3.0)\n");
        return 1;
#endif
    }
    return 0;
}
