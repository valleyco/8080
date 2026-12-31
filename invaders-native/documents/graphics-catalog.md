# Graphics catalog

Behavioral references: **Appendix A** traceability in [`DESC.md`](../DESC.md). This file is the **asset inventory** for native code.

Regenerate C blobs:

```bash
cd invaders-native && python3 tools/extract_sprites.py
```

Human previews: `assets/sprites/text/<asset_id>.txt`.

## Sprites (gameplay)

| asset_id | Size | bytes/row | asm label | Notes |
|----------|------|-----------|-----------|--------|
| alien_type_a_frame0 | 8×16 | 1 | AlienSprA+0 | Row 0–1 octopus; walk frame 0 |
| alien_type_a_frame1 | 8×16 | 1 | AlienSprA+16 | Walk frame 1 |
| alien_type_b_frame0 | 8×16 | 1 | AlienSprB+0 | Row 2–3 crab; frame 0 |
| alien_type_b_frame1 | 8×16 | 1 | AlienSprB+16 | Frame 1 |
| alien_type_c_frame0 | 8×16 | 1 | AlienSprA+32 | Row 4 squid |
| alien_type_c_frame1 | 8×16 | 1 | AlienSprB+32 | Squid frame 1 |
| alien_type_c_splash_a | 8×16 | 1 | AlienSprCA | Splash only |
| alien_type_c_splash_b | 8×16 | 1 | AlienSprCB | Splash only |
| alien_splash_carry_y_a | 8×16 | 1 | AlienSprCYA | Splash |
| alien_splash_carry_y_b | 8×16 | 1 | AlienSprCYB | Splash |
| player_ship | 8×16 | 1 | PlayerSprite | |
| player_explode | 8×16 | 1 | PlrBlowupSprites | |
| player_shot | 4×1 | 1 | PlayerShotSpr | |
| player_shot_explode | 8×8 | 1 | ShotExploding | |
| alien_explode | 8×16 | 1 | AlienExplode | |
| alien_shot_rolling | 8×3 | 1 | RollShot | |
| alien_shot_plunger | 8×3 | 1 | PlungerShot | |
| alien_shot_squiggly | 8×3 | 1 | SquiglyShot | |
| alien_shot_explode | 6×8 | 1 | AShotExplo | |
| shield_template | 16×22 | 2 | ShieldImage | `vram_blit_simple` |
| ufo | 8×24 | 1 | SpriteSaucer | |
| ufo_explode | 8×24 | 1 | SpriteSaucerExp | |

Rack **grid pitch** is 16 px in X and Y (`GetAlienCoords`); each alien graphic is **8 px** wide (`DrawSprite`, one byte/row).

## Not extracted yet

- `Characters` — attract / score font (`DrawChar`).

## Code

- `assets/sprites/generated/sprites.c`, `sprites.h`
- Row → type: `src/alien_sprite.c`