#pragma once

#include <stdint.h>

#include "scene_attract.h"

/* P1 2142 / P2 2242: 4 bunkers × 44 bytes (DrawShieldPl* BlockCopy 0x2C). */
#define SHIELDS_BYTES_PER_BUNKER 44
#define SHIELDS_BANK_SIZE (4 * SHIELDS_BYTES_PER_BUNKER)

typedef uint8_t ShieldBank[SHIELDS_BANK_SIZE];

/* DrawShieldPl1/2: four ShieldImage copies into the player buffer. */
void shields_init_template(ShieldBank bank);

/* CopyShields remember: screen HL walk from 0x2806 (+0x05A0) into DE buffer. */
void shields_remember(uint8_t *vram, ShieldBank bank);

/* RestoreShields: OR buffer rows onto screen (damage holes stay dark). */
void shields_restore(uint8_t *vram, const ShieldBank bank);