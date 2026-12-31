# Agent kickoff: native Invaders — scene-first reboot

**Branch:** `cursor/native-display-scene-6e4a` (from `master`)  
**Status:** Previous `cursor/native-play-slice-6e4a` play slice is **abandoned** (coordinate/comment drift). Do **not** merge or continue that game loop. Older WIP may exist in git stash on the other branch.

## Goal

Rebuild `invaders-native/` the way the original game likely evolved: **prove the framebuffer first**, then motion, then hits, then rules — matching the **8080 ROM orientation** and rotating **only at display compose** (same idea as `invaders/src/display.c`).

## Non‑negotiable orientation

1. **Simulation** = landscape **256×224**, 1 bpp VRAM, coordinates = ROM **pixel `HL` (high/low bytes)** → `CnvtPixNumber` / `ConvToScr` / `DrawSprite` (`invaders.asm`).
2. **Never** implement playfield logic in portrait axes, GTK coordinates, or “what looks right” after rotation.
3. **Host:** one **90° rotate** when building the GTK image (`frame_rotate_portrait` + color bands), same class of algorithm as the reference `invaders` emulator.
4. **Trust opcodes and ROM mirror bytes**, not `{ram.*}` comment names or “Xr/Yr” prose. Read **`documents/coordinate-model.md`** before placing anything.

**Ground truth for initial player bytes:** ROM mirror at **`1B1A`** after `CopyRAMMirror` → `201A=0x20`, `201B=0x30` (verify with `xxd` on `../invaders/rom/invaders.rom` offset `0x1B1A`).

## What is already in this repo

| Path | Purpose |
|------|---------|
| `invaders.asm` | Primary behavioral / layout reference |
| `tools/extract_sprites.py` | Sprite blobs → `assets/sprites/generated/` |
| `DESC.md` | Behavioral contract (later phases) |
| `documents/` | Rendering + coordinate map + hardware notes |
| `../invaders/` | GTK emulator: **rotate in `display.c` only** |
| `../emu-machine/` | Shifter / VRAM bit order reference |

**Do not** resurrect the old monolithic `game.c` play slice unless you re-derive each piece from asm with tests.

## Phase plan (do in order; do not skip ahead)

### Phase 0 — Static “first scene” + fonts (ONLY task until green)

**Deliverable:** Headless + optional GTK show the **attract / playfield still** with correct piece placement:

- Full **5×11 alien rack** at `InitRack` / `GetAlienCoords` spacing (16 per row/col on ref `0x2009` / `0x200A`).
- **Four bunkers** (`CopyShields` / shield template).
- **Player cannon** at ROM mirror HL bytes (`LHLD 0x201A`).
- **Score / credit font glyphs** visible (extract `Characters` / `DrawChar` path from asm — extend `extract_sprites.py` or add `extract_font.py` as needed).
- Optional static elements for confidence: sample score digits, “PLAY PLAYER” strip if easy, UFO placeholder off.

**Engineering requirements:**

- C core: clear VRAM → blit sprites with **`vram_blit_shifted(pix_h, pix_l)`** where **`shift = pix_l & 7`**.
- RGB landscape buffer → **`display_compose_frame`** (rotate + bands).
- **`render-scene-test`** (or successor): writes PPMs, **automated checks** for:
  - shifter uses `pix_l & 7`
  - rotation mapping spot-check
  - player centroid on **portrait bottom** (not landscape-bottom / portrait-middle mistake)
  - rack + bunkers + N aliens lit pixel counts

**Explicitly out of scope for Phase 0:** `game_tick`, alien march, shots, collision, input beyond opening a window.

### Phase 1 — Animation (still no game rules)

- ISR-style **draw one alien per slice** or full redraw — but **motion** only: rack ref stepping, 2-frame walk, player `201B` clamp `0x30`–`0xD9`.
- Prove motion in **landscape HL space**; verify portrait motion only through rotate.

### Phase 2 — Collision

- Port **`PlayerShotHit`** pipeline: `plyrShotStatus`, `FindRow` / `FindColumn` grid — **not** naive landscape AABB on mislabeled axes.
- Shield erosion against VRAM/shield buffers.
- Unit tests tied to asm edge cases (shield-in-rack bug path noted in ROM comments).

### Phase 3 — Game rules (`DESC.md` + `game-core.md`)

- 60 Hz aggregate tick (need not copy ISR phasing if behavior matches).
- Alien shots round-robin, fleet **sound** table vs rack cursor, saucer, scoring, lives, attract — in ROM call order where it matters.

## First implementation steps (Phase 0 checklist)

1. `mkdir -p invaders-native/src invaders-native/tools invaders-native/assets/sprites/generated`
2. Run `python3 invaders-native/tools/extract_sprites.py`; add **font** extraction when glyph DB is located in asm.
3. Implement minimal `render.c` / `display.c` / `screen.h` per `documents/screen-rendering.md`.
4. Single module `scene_attract.c` (or `scene_reference.c`) — **data from asm/mirror**, no guessed `0x80`/`0xD0` player bytes.
5. `make render-test` + PPM output; compare visually to `../invaders` GTK when possible.
6. Document every coordinate constant with **ROM address** in comments.

## Lessons from the failed slice (read once, don’t repeat)

- Wrong player bytes (`0x80`/`0xD0`) placed cannon **mid portrait**; ROM **`0x20`/`0x30`** places landscape-top → **portrait bottom**.
- `shift_amount = pix_h & 7` caused kangaroo movement; ROM uses **`L & 7`**.
- Player shot lives at **`0x2029`/`0x202A`**, not `201A`/`201B`; **`MovePlyShot`** adds **`0x202C`** to **`0x2029`**.
- **`PlayerShotHit`** uses rack **grid**, not axis-aligned boxes in the wrong space.

## Success criteria for handing off Phase 1

Phase 0 is done when a reviewer can run:

```bash
make -C invaders-native render-test   # or agreed target name
./invaders-native/render-scene-test -o /tmp/scene
```

…and confirm PPM + GTK match reference orientation, with **fonts and all Phase 0 sprites** positioned without editing portrait coordinates in C.

## Agent constraints

- Minimize scope per PR; Phase 0 fits one PR.
- No sudo; OpenTofu not relevant here.
- Prefer **evidence** (PPM, centroid math, `xxd` ROM bytes) over comment arguments.
- Update `documents/coordinate-model.md` if you find asm/doc conflicts; **opcode wins**.