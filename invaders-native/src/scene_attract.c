#include "scene_attract.h"

#include <string.h>

#include "alien_sprite.h"
#include "font_rom.h"
#include "player.h"
#include "render.h"
#include "sprites.h"

/* DrawScoreHead: MVI C,0x1C; LXI H,0x241E; MessageScore first 28 bytes. */
static const uint8_t MSG_SCORE_HEAD[28] = {
    0x26, 0x12, 0x02, 0x0E, 0x11, 0x04, 0x24, 0x1B, 0x25, 0x26, 0x07, 0x08, 0x3F, 0x12,
    0x02, 0x0E, 0x11, 0x04, 0x26, 0x12, 0x02, 0x0E, 0x11, 0x04, 0x24, 0x1C, 0x25, 0x26,
};

/* MessageCredit at ROM; L_193C LXI H,0x3501 C=7. */
static const uint8_t MSG_CREDIT[7] = {0x02, 0x11, 0x04, 0x03, 0x08, 0x13, 0x26};

/* MessageGOver @ ROM; L_16C9 MVI C,0x0A. */
static const uint8_t MSG_GAME_OVER[10] = {
    0x06, 0x00, 0x0C, 0x04, 0x26, 0x0E, 0x15, 0x04, 0x11, 0x26,
};

/* WaitForStart: MVI C,0x04 at HL 0x3013 (MessagePush / "PUSH" first 4 glyphs). */
static const uint8_t MSG_PUSH[4] = {0x0F, 0x14, 0x12, 0x07};

/* Demo / splash when numCoins=0: LXI H,0x2C11 MVI C,0x0C MessageCoin. */
static const uint8_t MSG_INSERT_COIN[12] = {
    0x08, 0x0D, 0x12, 0x04, 0x11, 0x13, 0x26, 0x26, 0x02, 0x0E, 0x08, 0x0D,
};

/* WaitForStart LXI H,0x2810 MVI C,0x14. */
static const uint8_t MSG_1PLAYER_ONLY[20] = {
    0x0E, 0x0D, 0x0B, 0x18, 0x26, 0x1B, 0x0F, 0x0B, 0x00, 0x18, 0x04, 0x11, 0x26, 0x26, 0x01, 0x14,
    0x13, 0x13, 0x0E, 0x0D,
};

static const uint8_t MSG_1_OR_2_PLAYERS[20] = {
    0x1B, 0x26, 0x0E, 0x11, 0x26, 0x1C, 0x0F, 0x0B, 0x00, 0x18, 0x04, 0x11, 0x12, 0x26, 0x01, 0x14,
    0x13, 0x13, 0x0E, 0x0D,
};

static const Sprite *sprite_by_id(const char *want)
{
    for (size_t i = 0; i < sprite_catalog_count; i++) {
        if (strcmp(sprite_catalog[i].id, want) == 0) {
            return &sprite_catalog[i];
        }
    }
    return NULL;
}

static void print_message(uint8_t *vram, uint16_t screen_hl, const uint8_t *msg, int len)
{
    /* PrintMessage / DrawChar: each glyph is 8 rows × stride 32, so HL += 0x100. */
    uint16_t hl = screen_hl;
    for (int i = 0; i < len; i++) {
        uint8_t code = msg[i];
        if (code < FONT_GLYPH_COUNT) {
            vram_draw_glyph(vram, hl, font_glyphs[code]);
        }
        hl = (uint16_t)(hl + 0x100);
    }
}

static void draw_hex_byte(uint8_t *vram, uint16_t *screen_hl, uint8_t value)
{
    /* DrawHexByte: high nibble then low; L_09C5 ADI 0x1A maps 0–9 → chars. */
    uint8_t digits[2] = {
        (uint8_t)(((value >> 4) & 0x0F) + 0x1A),
        (uint8_t)((value & 0x0F) + 0x1A),
    };
    print_message(vram, *screen_hl, digits, 2);
    *screen_hl = (uint16_t)(*screen_hl + 0x200);
}

static void draw_score_0000(uint8_t *vram, uint16_t screen_hl)
{
    /* DrawScore / Print4Digits of BCD 0000. */
    uint16_t hl = screen_hl;
    draw_hex_byte(vram, &hl, 0x00);
    draw_hex_byte(vram, &hl, 0x00);
}

void scene_attract_draw_bottom_line(uint8_t *vram)
{
    /* DrawBottomLine: A=0x01, B=0xE0, HL=0x2402, L_14CC writes A down the column. */
    int idx = vram_index_screen(0x24, 0x02);
    if (idx < 0) {
        return;
    }
    for (int row = 0; row < 0xE0; row++) {
        int at = idx + row * VRAM_STRIDE;
        if (at >= 0 && at < VRAM_SIZE) {
            vram[at] = 0x01;
        }
    }
}

void scene_clear_playfield(uint8_t *vram)
{
    /* ClearPlayField: HL walk 0x2402 .. H=0x3F, L in 0x02..0x1B. DrawChar uses 8 rows per HL. */
    for (uint8_t h = 0x24; h < 0x40; h++) {
        for (uint8_t l = 0x02; l < 0x1C; l++) {
            int idx = vram_index_screen(h, l);
            if (idx < 0) {
                continue;
            }
            for (int row = 0; row < 8; row++) {
                int at = idx + row * VRAM_STRIDE;
                if (at >= 0 && at < VRAM_SIZE) {
                    vram[at] = 0;
                }
            }
        }
    }
}

void scene_draw_game_over(uint8_t *vram)
{
    print_message(vram, 0x2D18, MSG_GAME_OVER, 10);
}

void scene_attract_draw_credit_count(uint8_t *vram, uint8_t credits_bcd)
{
    uint16_t credit_hl = 0x3C01;
    draw_hex_byte(vram, &credit_hl, credits_bcd);
}

void scene_attract_draw_status(uint8_t *vram)
{
    scene_attract_draw_status_credits(vram, 0x00);
}

void scene_attract_draw_status_credits(uint8_t *vram, uint8_t credits_bcd)
{
    /* DrawStatus: header + three scores + CREDIT + count. Landscape only. */
    print_message(vram, 0x241E, MSG_SCORE_HEAD, 28);
    draw_score_0000(vram, 0x271C);
    draw_score_0000(vram, 0x391C);
    draw_score_0000(vram, 0x2F1C);
    print_message(vram, 0x3501, MSG_CREDIT, 7);
    scene_attract_draw_credit_count(vram, credits_bcd);
    player_draw_lives_hold_count(vram, PLAYER_LIVES_DEFAULT - 1);
}

void scene_attract_draw_wait_start(uint8_t *vram, uint8_t credits_bcd)
{
    scene_clear_playfield(vram);
    print_message(vram, 0x3013, MSG_PUSH, 4);
    if (credits_bcd == 0) {
        print_message(vram, 0x2C11, MSG_INSERT_COIN, 12);
    } else if (credits_bcd == 0x01) {
        print_message(vram, 0x2810, MSG_1PLAYER_ONLY, 20);
    } else {
        print_message(vram, 0x2810, MSG_1_OR_2_PLAYERS, 20);
    }
    scene_attract_draw_shields(vram);
    scene_attract_draw_player(vram);
}

void scene_attract_draw_player(uint8_t *vram)
{
    /* GameObj0: LHLD 0x201A; 16-row player sprite. Shift is 0x20&7=0. */
    const Sprite *ship = sprite_by_id("player_ship");
    if (!ship) {
        return;
    }
    vram_blit_shifted(vram, PLAYER_PIX_H, PLAYER_PIX_L, ship->data, ship->height_px);
}

void scene_attract_draw_rack(uint8_t *vram)
{
    for (int idx = 0; idx < RACK_ALIEN_COUNT; idx++) {
        int row = idx / RACK_COLS;
        int col = idx % RACK_COLS;
        /* GetAlienCoords: L = 2009 + row*16; H = 200A + col*16; then MOV H,C / SHLD 200B. */
        uint8_t pix_l = (uint8_t)(RACK_REF_PIX_L + row * RACK_STEP);
        uint8_t pix_h = (uint8_t)(RACK_REF_PIX_H + col * RACK_STEP);
        const Sprite *spr = alien_sprite_for_row(row, 0);
        vram_blit_shifted(vram, pix_h, pix_l, spr->data, spr->height_px);
    }
}

void scene_attract_draw_shields(uint8_t *vram)
{
    const Sprite *shield = sprite_by_id("shield_template");
    if (!shield) {
        return;
    }
    uint16_t hl = SHIELD_SCREEN_HL;
    for (int i = 0; i < 4; i++) {
        /* RestoreShields ORs 22×2 bytes; net CopyShields stride is 0x05A0. */
        vram_blit_simple(vram, hl, shield->data, SHIELD_ROWS, SHIELD_BYTES_PER_ROW, 1);
        hl = (uint16_t)(hl + SHIELD_SCREEN_STEP);
    }
}

int scene_shield_vram_contains(int idx)
{
    if (idx < 0 || idx >= VRAM_SIZE) {
        return 0;
    }
    for (int bunker = 0; bunker < 4; bunker++) {
        uint16_t hl = (uint16_t)(SHIELD_SCREEN_HL + (unsigned)bunker * SHIELD_SCREEN_STEP);
        int base = vram_index_screen((uint8_t)(hl >> 8), (uint8_t)(hl & 0xFF));
        if (base < 0) {
            continue;
        }
        for (int row = 0; row < SHIELD_ROWS; row++) {
            int row_idx = base + row * VRAM_STRIDE;
            for (int b = 0; b < SHIELD_BYTES_PER_ROW; b++) {
                if (idx == row_idx + b) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

void scene_attract_draw_base(uint8_t *vram)
{
    /* Status, ground line, bunkers, and player. Aliens are painted by DrawAlien. */
    vram_clear(vram);
    scene_attract_draw_status(vram);
    scene_attract_draw_bottom_line(vram);
    scene_attract_draw_shields(vram);
    scene_attract_draw_player(vram);
}

void scene_attract_draw(uint8_t *vram)
{
    scene_attract_draw_base(vram);
    scene_attract_draw_rack(vram);
}

void scene_one_alien_center(uint8_t *vram)
{
    vram_clear(vram);
    const Sprite *spr = alien_sprite_for_row(0, 0);
    vram_blit_landscape(vram, (SCREEN_WIDTH - 8) / 2, (SCREEN_HEIGHT - 16) / 2,
                        spr->data, spr->height_px);
}
