# Coordinate model (one chain, no portrait in the sim)

This document is the **root-cause map** for “ship in the wrong place” and “kangaroo” bugs. The game logic is simple; confusion comes from **naming** and **one wrong line in `vram_blit_shifted`**.

## What actually exists in RAM

There is **no** `(cabinet_x, cabinet_y)` in the play slice. Objects hold a **16-bit pixel number** split as two bytes:

| ROM label | Role in `HL` | Example (player) |
|-----------|----------------|------------------|
| Low byte | `L` of pixel HL | `0x201A` — **`0x20`** from ROM mirror **`1B1A`** (`0x201D` cocktail) |
| High byte | `H` of pixel HL | `0x201B` — `MovePlayerLeft`/`Right` on **H**, init **`0x30`** (mirror **`1B1B`**) |

Aliens after `GetAlienCoords` + store at `0x200B`:

- `H` ← column ref `0x200A` (+ `0x10` per column)
- `L` ← row ref `0x2009` (+ `0x10` per row)

`invaders.asm` opcodes and data are correct. Comments in that listing may be wrong, including places that call `0x2009` “X” and `0x200A` “y”. The contract is **`SHLD` → `HL = (H<<8)|L` → `DrawSprite`**.

## Draw path (landscape only until compose)

```mermaid
flowchart LR
  RAM["RAM bytes H,L"] --> HL["pixel HL = (H<<8)|L"]
  HL --> CNV["CnvtPixNumber: shift = L&7"]
  CNV --> CTS["ConvToScr: HL >>= 3; H |= 0x20"]
  CTS --> VRAM["VRAM byte + shifter OR"]
  VRAM --> RGB["vram_write_rgb → 256×224"]
  RGB --> ROT["frame_rotate_portrait + bands"]
```

References: `invaders.asm` — `CnvtPixNumber`, `ConvToScr`, `DrawSprite`; native — `src/render.c`.

### ConvToScr (native)

```c
hl = (pix_h << 8) | pix_l;
hl >>= 3;
screen_h = (hl >> 8) & 0x3f | 0x20;
screen_l = hl & 0xff;
vram_index = ((screen_h - 0x24) << 8) | screen_l;
```

### Shifter phase (the bug we had)

ROM (`CnvtPixNumber`): **`shift_amount = L & 7`** (low byte of pixel HL).

Native **must** use the same in `vram_blit_shifted(pix_h, pix_l, …)`:

```c
shift_amount = pix_l & 7;   /* NOT pix_h & 7 */
```

**Why that caused kangaroo:** `MovePlayerRight` increments **`0x201B` only** (`0x201A` stays `0x20` from ROM mirror `1B1A`). Using `201B & 7` changes the shifter **every horizontal step** even though sub-pixel phase should stay fixed until `L` changes. On the rotated GTK view that reads as jumpy “up/down” motion when you press left/right (which are landscape up/down).

**Why aliens looked “okay” in static scenes:** rack steps are **`0x10`**; adding 16 does not change `& 7` on the column byte, and row bytes are also stepped by 16 — so the wrong formula often matched at rack grid points. The player does **not** move in steps of 8 on `201B`.

## Portrait / GTK

- Simulation and `game.c` run in **landscape VRAM** only ([`game-core.md`](game-core.md) orientation box).
- **`display_compose_frame`** rotates RGB; color bands are host-only.
- When the user says **left/right on the rotated window**, describe motion in asm terms as **landscape up/down** (`201B`), not by swapping bytes or remapping keys unless asked.

Do **not** infer simulation position from heuristics like `portrait_y = 255 - 201B`; use the pipeline above or measure lit pixels from a PPM after rotation.

## API naming in native code

| Call | First arg `pix_h` | Second arg `pix_l` |
|------|-------------------|-------------------|
| Player ship | `201B` (H) | `201A` (L) — ROM **`HL=0x3020`** → landscape **top** → **portrait bottom** |
| Player shot | `202A` (H) | `2029` (L) — **`MovePlyShot` adds +4 to L** toward rack; miss at **`L ≥ 0xD8`** |
| Alien | `200A-side + col×16` | `2009-side + row×16` |
| Shields | `HL >> 8` | `HL & 0xff` (screen **byte** addr, `vram_blit_simple`) |

Avoid labeling these `xr`/`yr` or “Xr/Yr” in new code unless you mean **ROM HL bytes**, not landscape pixels.

## Locked invariants (automated)

Run **`make -C invaders-native render-test`** before trusting layout or shot fixes. `render-scene-test` fails if:

| Check | What it guards |
|--------|----------------|
| `check_shifter_uses_pix_l` | `vram_blit_shifted` uses **`pix_l & 7`**, not `pix_h & 7` |
| `check_player_portrait_bottom` | `201A`/`201B` match ROM **`1B1A`** (`0x20`/`0x30`); cannon centroid **py ≥ 170** on portrait |
| `check_shot_yr_increases_toward_rack` | **`+4` on shot `pix_l`** moves the bolt **up on portrait** (ROM `MovePlyShot` / `obj1CoorYr`) |
| `check_rotation_mapping` | Landscape `(sx,sy)` ↔ portrait index matches `frame_rotate_portrait` |

**Human rule:** do not change `PLAYFIELD_PLAYER_*`, shot step/init, or `shift_amount` without a matching asm trace (`LHLD`, `CnvtPixNumber`, `MovePlyShot`, `PlayerShotHit`). **Ignore sym comments** that disagree with those instructions.

**Native naming lock:** `vram_blit_shifted(pix_h, pix_l, …)` only — no new `xr`/`yr` parameters in simulation code.

## Checklist when something “looks wrong”

1. Log or breakpoint **`(pix_h, pix_l)`** passed to `vram_blit_shifted` — compare to `LHLD` / `GetAlienCoords` + `MOV H,C`.
2. Confirm **`pix_l & 7`** is the shifter value.
3. Dump landscape RGB centroid for ship vs bottom alien row **before** blaming rotation.
4. Only then check `frame_rotate_portrait` and shield portrait HL overrides (`INVADERS_NATIVE_SHIELD_ROM`).