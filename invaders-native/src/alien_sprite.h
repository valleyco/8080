#pragma once

#include "sprites.h"

/* DrawAlien row→sprite: rows 0–1 octopus, 2–3 crab, 4 squid. Frame 0 or 1. */
const Sprite *alien_sprite_for_row(int row, int frame);
