# invaders-native (scene-first reboot)

Fresh start on branch **`cursor/native-display-scene-6e4a`**. The earlier native play slice on `cursor/native-play-slice-6e4a` is **not** continued here.

**Start here:** [`prompt.md`](prompt.md) — copy-paste text for a new agent + full plan and phase order.

| Item | Location |
|------|-----------|
| ROM reference | [`invaders.asm`](invaders.asm) — opcodes and data are correct; comments may be wrong |
| Sprite extraction | [`tools/extract_sprites.py`](tools/extract_sprites.py) |
| Docs index | [`documents/README.md`](documents/README.md) |
| Coordinate map | [`documents/coordinate-model.md`](documents/coordinate-model.md) |
| Behavioral contract (later) | [`DESC.md`](DESC.md) |
| GTK rotate reference | [`../invaders/src/display.c`](../invaders/src/display.c) |
| Hardware library | [`../emu-machine/`](../emu-machine/) |
| Host to copy | [`../invaders/`](../invaders/) |

Plan: use as much of `emu-machine` as the native remake can call, and copy `./invaders` for the window, rotate, color bands, keyboard, and sound. If that reuse hits an obstacle, stop and tell the user before rewriting the piece by hand. See [`prompt.md`](prompt.md).

Landscape VRAM scenes stay unrotated. The GTK window rotates only for display.

Alien march runs at 1/60 s: one `DrawAlien` and one `CursorNextAlien` per frame, matching the ROM. A dead row is skipped in that same cursor step.

The saucer waits until the rack drops, then `TimeToSaucer` counts `0x0600` frames. `GameObj4` draws `SpriteSaucer` with `DrawSimpSprite` and steps pixel H by 2 when `2080` is 2.

The player object waits until the `2010`/`2011` timer reaches 0, then `GameObj0` moves `201B` by 1 and redraws `PlayerSprite`. Left is Left or Z. Right is Right or C.

The player shot waits for that same timer. X or space sets `2025` to 1. `InitPlyShot` places the bolt at `202A = 201B+8` and `2029 = 28`. `MovePlyShot` adds 4 to `2029` each frame. A miss at `2029 >= D8` starts the blow-up, then the shot slot resets. `PlayerShotHit` kills rack aliens via `FindRow` / `FindColumn` when `MovePlyShot` reports overlap (`2002`). Shield hits take `L_1530` (status `03`). Shots with `2029 >= CE` and `2002` set take `L_1579` (saucer hit flag `2085`, status `04`, `SaucerScrTab` points, UFO explode sprite).

Alien shots wait until `206A` counts down from `30` and `2069` is set. The rolling shot targets the player column. The plunger and squiggly shots read `ColFireTable`. Each active shot adds `207E` (`FC`, −4) to pixel L and draws with `DrawSprCollision` (bunker VRAM notches like the player shot). A shot that reaches `L < 15` or overlaps lit VRAM blows up and the slot resets. VRAM overlap with `1E <= shot L < 27` starts death: `DrawPlayerDie` toggles `PlrBlowupSprites` for `0x30` frames, `shot_cancel_for_player_hit`, then `RemoveShip` (lives) and respawn at mirror position. Game over when lives reach 0.

```bash
make -C invaders-native render-test
./invaders-native/render-scene-test -o invaders-native/out
```

Writes 256×224 PPMs under the gitignored `invaders-native/out/` folder: `scene_one_alien`, `scene_player`, `scene_rack`, `scene_shields`, `scene_status`, `scene_attract`, `scene_march`, `scene_saucer`, `scene_shot`, `scene_alien_shot`.

GTK window, alien march, saucer, player ship, player shot, and alien shots rotated for display only, with the simulator color bands, at 2×. One rack step lands every 1/60 s. The first saucer appears after the rack drop and the `0x0600` timer. The ship moves after the player-object timer. X or space fires after that same timer. Alien shots start after the `206A` delay:

```bash
make -C invaders-native gtk
```