# invaders-native (scene-first reboot)

Fresh start on branch **`cursor/native-display-scene-6e4a`**. The earlier native play slice on `cursor/native-play-slice-6e4a` is **not** continued here.

**Start here:** [`prompt.md`](prompt.md) — full agent plan and phase order.

| Item | Location |
|------|-----------|
| ROM reference | [`invaders.asm`](invaders.asm) |
| Sprite extraction | [`tools/extract_sprites.py`](tools/extract_sprites.py) |
| Docs index | [`documents/README.md`](documents/README.md) |
| Coordinate map | [`documents/coordinate-model.md`](documents/coordinate-model.md) |
| Behavioral contract (later) | [`DESC.md`](DESC.md) |
| GTK rotate reference | [`../invaders/src/display.c`](../invaders/src/display.c) |

Phase 0 only: static first scene + fonts, landscape simulation, rotate at display. No game loop yet.