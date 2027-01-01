#include "score.h"

void game_score_add(GameScore *score, uint32_t points)
{
    if (!score) {
        return;
    }
    score->p1 += points;
}