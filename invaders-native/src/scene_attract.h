#pragma once

#include <stdint.h>

#include "screen.h"

/* ROM mirror 1B1A → RAM 201A/201B after CopyRAMMirror. LHLD 201A → HL=0x3020. */
#define PLAYER_PIX_L 0x20 /* RAM 0x201A, ROM 0x1B1A */
#define PLAYER_PIX_H 0x30 /* RAM 0x201B, ROM 0x1B1B */

/* NewGame LXI H,0x3878 → 21FC/22FC; InitRack SHLD 0x2009. */
#define RACK_REF_PIX_L 0x78 /* RAM 0x2009 */
#define RACK_REF_PIX_H 0x38 /* RAM 0x200A */

/* CopyShields LXI H,0x2806. RestoreShields/RememberShields return HL += 22*32
 * (0x02C0); CopyShields then DAD 0x02E0, so the next bunker is +0x05A0 (45 rows).
 * Live VRAM: y=32,77,122,167. The "23 rows" comment is only the DAD. */
#define SHIELD_SCREEN_HL 0x2806
#define SHIELD_SCREEN_STEP 0x05A0
#define SHIELD_ROWS 22
#define SHIELD_BYTES_PER_ROW 2

/* DrawNumShips: reserve PlayerSprites down screen HL, step 0x200, clear through H<35. */
#define SHIPS_HOLD_SCREEN_HL 0x2701
#define SHIPS_HOLD_SCREEN_H_END 0x35
#define SHIPS_HOLD_SCREEN_STEP 0x0200
#define SHIPS_HOLD_ROWS 16

#define RACK_ROWS 5
#define RACK_COLS 11
#define RACK_ALIEN_COUNT (RACK_ROWS * RACK_COLS)
#define RACK_STEP 0x10 /* GetAlienCoords ADI 0x10 */

void scene_attract_draw(uint8_t *vram);
void scene_attract_draw_base(uint8_t *vram);
void scene_attract_draw_player(uint8_t *vram);
void scene_attract_draw_rack(uint8_t *vram);
void scene_attract_draw_shields(uint8_t *vram);
void scene_attract_draw_bottom_line(uint8_t *vram);
/* True when idx lies in a CopyShields bunker blit (screen HL, 22×2 bytes). */
int scene_shield_vram_contains(int idx);
void scene_attract_draw_status(uint8_t *vram);
void scene_attract_draw_status_credits(uint8_t *vram, uint8_t credits_bcd);
void scene_attract_draw_credit_count(uint8_t *vram, uint8_t credits_bcd);

/* WaitForStart: PUSH at 0x3013; 0 credits → MessageCoin at 0x2C11; else prompt at 0x2810. */
void scene_attract_draw_wait_start(uint8_t *vram, uint8_t credits_bcd);

/* ClearPlayField center window (ROM 0x2402, H < 0x40). */
void scene_clear_playfield(uint8_t *vram);

/* L_16C9 MessageGOver first 10 chars at HL 0x2D18. */
void scene_draw_game_over(uint8_t *vram);
void scene_one_alien_center(uint8_t *vram);
