# Screen, VRAM, and rendering (native + harness)

This is the practical guide for **drawing correctly** in `invaders-native/`. Read this before tuning layout, aliens, bunkers, or rotation.

- **Game behavior:** [`DESC.md`](../DESC.md)
- **Sprite ids / sizes:** [`graphics-catalog.md`](graphics-catalog.md)
- **Asm / hardware:** [`invaders.asm`](../invaders.asm), [`hardware.txt`](hardware.txt)

## Two buffers, two coordinate systems

| Space | Size | Used for |
|-------|------|----------|
| **VRAM / landscape** | 256×224 px, 7168 bytes (32 bytes/scanline) | Game simulation, `vram_*` blits, `render-scene-test` landscape PPM |
| **Portrait pixmap** | 224×256 px | GTK window, `render_test_portrait.ppm`, color bands |

Do **not** use landscape pixel `(x, y)` as **(Xr, Yr)**. They are related only through `ConvToScr` + rotation.

- **(Xr, Yr)** — ROM object coordinates. After `GetAlienCoords`, **`HL = (Xr << 8) | Yr`** is stored at `0x200B`. Rack: **16 per row/col** via `playfield_alien_pixel()` / `playfield_alien_pixel_at()`.
- **Portrait GTK (display only):** rotation is applied after `vram_write_rgb`; game logic does **not** use portrait axes ([`game-core.md`](game-core.md) orientation box). Harness tests may map lit pixels to portrait `(x,y)` for regression; that is not the simulation coordinate system.
- **Landscape pixels** — Row-major after `vram_write_rgb`: index `y * 256 + x`, bit `1 << (x % 8)` in byte `y * 32 + x/8` (**LSB = left**, same as [`emu-machine/src/emu-screen.c`](../../emu-machine/src/emu-screen.c)).

**Debug rule:** To validate a **single sprite shape** without rotation, use `render-scene-test --one` and `vram_blit_landscape()` (raster placement). To validate the **real game path**, use `(Xr, Yr)` + `vram_blit_shifted()`.

## VRAM addressing

- Base **`0x2400`**. Flat index: `((H - 0x24) << 8) | L` for screen byte `(H, L)`.
- **`ConvToScr`:** `HL >>= 3`, then `H = (H & 0x3F) | 0x20`.
- **`vram_index_pixel(xr, yr)`:** `ConvToScr((xr<<8)|yr)` — use for shifted sprites.

## Drawing primitives (`src/render.c`)

### `vram_write_rgb`

Expands VRAM to RGBA landscape buffer for rotation. **1 = white**, **0 = black**. Bit order: `for (bit = 1; bit < 256; bit <<= 1)` — **LSB first** per byte.

### `vram_blit_shifted` — aliens, player, UFO, shots

Matches **`DrawSprite`** + [`emu-machine/src/emu-shifter.c`](../../emu-machine/src/emu-shifter.c):

1. `shift_amount = pix_l & 7` — ROM `CnvtPixNumber` uses **`L`** of pixel HL, **not** `H` ([`coordinate-model.md`](coordinate-model.md)). Rack steps of 16 often mask using `H&7` by accident; **player `201B` steps by 1** and did not.
2. **One ROM byte per scanline** (8 visible pixels), not two.
3. Per row: feed byte into 16-bit shifter, read port; feed `0`, read again → two VRAM bytes OR’d in.

**Do not** merge two sprite bytes into one `uint16_t << shift` — that was the old bug.

### `vram_blit_simple` — shields

Block copy at screen **`(H, L)`** from `CopyShields` / `RememberShields`: `22` rows × `2` bytes/row (16 px wide, unshifted).

### `vram_blit_landscape` — harness only

Direct `(x, y)` top-left for 8-wide rows; used by `scene_reference_one_alien_center()`.

## Sprites (`assets/sprites/generated/`)

| Kind | Size | Bytes/row | Draw API |
|------|------|-----------|----------|
| Aliens (A/B/C) | **8×16** | **1** | `vram_blit_shifted` |
| Player, shots, UFO | 8×16 (etc.) | 1 (UFO 24 rows) | `vram_blit_shifted` |
| Shield template | 16×22 | 2 | `vram_blit_simple` |

Regenerate: `python3 tools/extract_sprites.py`. Type C frame0 is **`AlienSprA` + 32 bytes** (`alien_type_c_frame0`). Row → sprite: `alien_sprite_for_row()` in `src/alien_sprite.c` (rows 0–1 octopus, 2–3 crab, 4 squid; row 0 = bottom of rack).

**Preview trap:** `extract_sprites.py` text previews use **MSB-left** for human dots; **runtime uses LSB-left** like the emulator.

## Portrait rotation + color

- **`frame_rotate_portrait`** in `src/display.c` — same algorithm as [`invaders/src/display.c`](../../invaders/src/display.c) `rotate()`.
- **`display_apply_color_bands`** — red / white / green rects on portrait (score band, playfield, lower green).
- **`display_compose_frame`** = rotate then bands. `render-scene-test` full run applies bands to portrait PPM; `--one` skips rotation.

**Layout intuition:** Shield anchors step along **landscape Y** (VRAM rows). After rotation, that becomes **portrait X**. Changing `PLAYFIELD_SHIELD_HL_STEP` changes horizontal spacing on screen, not vertical gaps in landscape.

## Shields / bunkers (four on screen)

Defined in **`src/playfield_layout.h`**:

| | ROM (`PLAYFIELD_SHIELD_ROM_*`) | Portrait default (`PLAYFIELD_SHIELD_PORTRAIT_*`) |
|--|-------------------------------|--------------------------------------------------|
| First HL | `0x2806` | `0x2866` |
| Step | `0x02E0` | `0x0580` |

Default build uses **portrait** HLs (GTK spacing). Compile with **`-DINVADERS_NATIVE_SHIELD_ROM`** for strict `CopyShields` anchors.

`playfield_shield_hl(i)` is used by **game** and **render-scene-test**. `scene_reference.c` only builds the static demo scene.

## Render harness (`tools/render_scene_test.c`)

```bash
make -C invaders-native render-test
./invaders-native/render-scene-test                      # checks + landscape + portrait PPM
./invaders-native/render-scene-test --one -o out         # one 8×16 alien, centered, no rotate
./invaders-native/render-scene-test --show             # GTK 2×, same compose as game
./invaders-native/render-scene-test --sparse             # 2×6 aliens
```

Self-checks: VRAM HL marker, rotation mapping, shield HL step, lit pixel counts, portrait bunker margin balance, player ship on portrait.

**Counts:** Full scene = **55 aliens** (5×11), **4 bunkers** — not 22×10 (that was bad blit/coords, not intentional).

## Common mistakes (symptoms → cause)

| Symptom | Likely cause |
|---------|----------------|
| Vertical stripes / grid of garbage | Wrong VRAM row stride or HL byte order |
| ~22×10 “alien” grid | 16×16 sprite assumption or wrong blit |
| Wrong invader silhouette | 16×16 + two-byte row blit; fix 8×16 + shifter |
| `--one` alien missing or wrong place | Used `(Xr,Yr)` as landscape pixels |
| Bunkers bunched left / huge right gap | ROM `0x02E0` step without portrait tuning (or inverse) |
| Sprite mirrored vs emulator | MSB vs LSB in unpack (must be LSB-first) |

## Files to open first

- `src/render.c`, `src/render.h`
- `src/playfield_layout.c`, `src/playfield_layout.h`
- `src/scene_reference.c`, `src/scene_reference.h` (harness static scene only)
- `src/display.c`
- `src/alien_sprite.c`
- `tools/extract_sprites.py`, `tools/render_scene_test.c`
- `emu-machine/src/emu-shifter.c`, `emu-machine/src/emu-screen.c`
- `invaders.asm` — `DrawSprite`, `CnvtPixNumber`, `ConvToScr`, `CopyShields`

## Doc map

[`documents/README.md`](README.md) — add new implementation topics as separate files, not DESC appendices.