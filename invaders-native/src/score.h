#pragma once

#include <stdint.h>

/* Player 1 score until Print4Digits / AdjustScore BCD path is ported. */
typedef struct {
    uint32_t p1;
} GameScore;

void game_score_add(GameScore *score, uint32_t points);