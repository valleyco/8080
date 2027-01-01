# Game core — ROM traceability for native C

This file is the **implementation map** for `game.c` and future simulation code. It does not replace [`DESC.md`](../DESC.md) (behavioral contract) or [`screen-rendering.md`](screen-rendering.md) (VRAM / portrait host).

> **Non-negotiable — orientation**  
> The cabinet memory model is **256×224 landscape** (see [`hardware.txt`](hardware.txt)). **`game.c` and all simulation logic use the same orientation and coordinates as [`invaders.asm`](invaders.asm)** — `(Xr, Yr)`, `0x201B`–`0xD9`, `GetAlienCoords`, `DrawSprite`, etc.  
> **Do not** implement movement, collision, or rack math in “portrait” axes. **90° rotation happens once**, when the host builds the GTK image (`display_compose_frame` → `frame_rotate_portrait`).  
> Anything that exists only for on-screen spacing in portrait (e.g. tuned bunker HL in `playfield_layout.h`) must be labeled **host / GTK**, not ROM.

**Authority order**

1. [`invaders.asm`](../invaders.asm) — labels, opcodes, `DB` bytes, and data. The source is correct. Inline comments and `{ram.*}` names may be wrong.
2. **This document** — structured summary with asm citations.
3. [`DESC.md`](../DESC.md) — checklist; if DESC disagrees with asm opcodes or data, fix DESC.
4. **C code** — must cite a ROM label for each behavior; host-only tuning must say **GTK / portrait host**.

**Sprites and assets** are catalogued in [`graphics-catalog.md`](graphics-catalog.md); extraction is mechanical from asm. Missing logic is almost never “missing art” — it is missing **flow** or **coordinate mapping**.

---

## 1. Native port projection (60 Hz)

The ROM splits work across **two scanline ISRs** and a **busy main loop**. The native remake runs **one `game_tick()` at 60 Hz** ([`DESC.md`](../DESC.md) §2). Aggregate behavior must match; cycle-level ISR phasing does not.

| ROM | When | What | Native aggregation (target) |
|-----|------|------|-------------------------------|
| `ScanLine224` | ~VBLANK | `TimeFleetSound`, `DrawAlien`, `RunGameObjs` (incl. player), `TimeToSaucer` | Once per `game_tick`: draw one alien step, run object timers/handlers that would have run on this half-frame |
| `ScanLine96` | ~mid screen | `RunGameObjs` from `0x2020` (skip player at `0x2010`), `CursorNextAlien` | Same tick: advance rack cursor / `MoveRefAlien` when index wraps |
| `L_081F` | Main loop (game mode) | `PlrFireOrDemo`, `PlyrShotAndBump`, `CountAliens`, score, alien shots, `FleetDelayExShip`, player hit | Same tick: input, shot collision, rack bump deltas, fleet **sound** bookkeeping, saucer timers, etc. |

```mermaid
flowchart LR
  subgraph rom [ROM per video frame]
    V[ScanLine224]
    M[ScanLine96]
    V --> DrawAlien
    V --> RunGameObjs_all
    M --> RunGameObjs_no_player
    M --> CursorNextAlien
    L[L_081F loop] --> PlyrShotAndBump
  end
  subgraph native [invaders-native]
    T[game_tick 60 Hz]
    T --> render_and_objects
    T --> cursor_and_loop_logic
  end
```

**Do not implement** the §3 fleet delay table as “wait N frames between cursor steps.” That table is loaded in `FleetDelayExShip` / `TimeFleetSound` for **march audio timing** (`0x1A11` / `0x1A21`, `fleetSndReload`), not as the rack step cadence. Rack motion is **`MoveRefAlien`** when the alien index walks past the last slot (`CPI 0x37` in `CursorNextAlien`).

---

## 2. Coordinates (game logic ↔ draw)

Simulation and collision use **ROM (Xr, Yr)** and `DrawSprite` / `GetAlienCoords` math — not landscape pixel `(x, y)` directly.

| Topic | Document |
|--------|-----------|
| VRAM, `ConvToScr`, blits, rotation | [`screen-rendering.md`](screen-rendering.md) |
| Rack ref, player cannon, shields | [`../src/playfield_layout.h`](../src/playfield_layout.h) |
| DESC “cannon 0x30–0xD9” | ROM **`0x201B`** (`MovePlayerLeft` / `MovePlayerRight`) — implement exactly as asm; do not rename or remap for portrait in C |

**Asm naming quirk:** comments sometimes label `0x2009` / `0x200A` as “Yr” / “Xr” inconsistently. For rack math, trust **`GetAlienCoords`**: byte at **`0x2009`** is advanced by **`0x10` per row**; byte at **`0x200A`** by **`0x10` per column**. `playfield_layout` uses `PLAYFIELD_REF_ALIEN_XR` / `PLAYFIELD_REF_ALIEN_YR` for those two bytes.

**Reference alien:** asm comment at `MoveRefAlien` — *“bottom left”*; all aliens are offsets via `GetAlienCoords` (+16 per row/col). Wave-1 init copies `0x3878` into per-player ref (`NewGame` → `0x21FC` / `0x22FC`); `InitRack` loads `0x2009`/`0x200B` from the active player bank.

---

## 3. RAM map (play slice)

Mirror **`CopyRAMMirror`** loads `0x1B00` → `0x2000` (game globals). Per-player alien/shield data at **`0x21xx`** / **`0x22xx`** (`playerDataMSB` `0x2067`).

| Address | `{ram.*}` | Role |
|---------|-----------|------|
| `0x2000` | `waitOnDraw` | `1` = cursor advanced, waiting for `DrawAlien` to finish; `CursorNextAlien` stalls while set |
| `0x2002` | `alienIsExploding` | Explosion sprite in progress |
| `0x2003` | `expAlienTimer` | Explosion countdown (16 ticks) |
| `0x2004` | `alienRow` | Current alien row (type / points) |
| `0x2006` | `alienCurIndex` | Rack cursor index (wrap at `0x37` → 55 aliens) |
| `0x2007` | `refAlienDYr` | Rack drop delta (8 on edge bump) |
| `0x2008` | `refAlienDXr` | Horizontal step magnitude (±2, last alien right = 3) |
| `0x2009` / `0x200A` | ref alien **X** / **Y** | Reference corner; `AddDelta` applies `0x2008`/`0x2007` |
| `0x200B` | `alienPosLSB` | Current alien draw position (HL for `DrawSprite`) |
| `0x200D` | `rackDirection` | Edge-bump state |
| `0x2010`–`0x201F` | GameObj0 | Player task + 5-byte sprite / coords (`0x201B` move axis, `0x201D` row; cocktail flips — `GameObj0` comment) |
| `0x2020`+ | GameObj1–4 | Shot, rolling, plunger, squiggly/UFO (stride `ScanLine224`) |
| `0x2025` | `plyrShotStatus` | Player shot state machine (`PlayerShotHit`, `PlrFireOrDemo`) |
| `0x2029` / `0x202A` | `obj1CoorYr` / `obj1CoorXr` | Player shot position |
| `0x2067` | `playerDataMSB` | `0x21` or `0x22` active player bank |
| `0x2068` | `playerOK` | Player alive / not in death sequence |
| `0x2082` | `numAliens` | Live alien count |
| `0x20EF` | `gameMode` | Non-zero = in game (`NewGame` sets 1) |
| `0x2093` | `waitStartLoop` | Attract / wait for start |
| `0x2095`–`0x209B` | Fleet sound timers | `TimeFleetSound`, `FleetDelayExShip` |
| `0x20EB` | `numCoins` | Credits (BCD) |

---

## 4. Game states (high level)

| Phase | Asm / RAM hints |
|-------|------------------|
| Attract / splash | `gameMode` = 0, splash ISR tasks `0x20C1`, no credits → `ISRSplTasks` |
| Credits, wait start | `numCoins` > 0, `waitStartLoop` (`WaitForStart`) |
| `NewGame` | Clears scores, `InitAliens*`, ref `0x3878`, `CopyRAMMirror`, `gameMode` = 1, play loop `L_081F` |
| Play loop | `L_081F` … `JMP L_081F` |
| Rack clear / turn end | `numAliens` = 0 → `L_09EF` |
| Game over / attract | See DESC §7; `gameMode` cleared in demo paths (`0x2035` area) |

Full two-player shuffle, cocktail, and shield swap: `GameObj0` / `L_02ED` — required for DESC parity, not in current play slice.

---

## 5. Alien rack — cursor, draw, step

### 5.1 Initialization

- `InitRack` (`InitRack`): copy ref coords from player bank → `0x2009`, seed cursor position `0x200B`, load `refAlienDX` from `21FB`/`22FB`, set `rackDirection` from delta sign.
- `InitAliens` / `InitAliensP2`: 55 flags `0x01` alive at `0x2100` / `0x2200` grid.

### 5.2 Per-frame alien pipeline (ROM)

1. **`DrawAlien`** (`DrawAlien`): if `expAlienTimer` active, tick explosion; else draw alien at `0x200B` if alive; clear **`waitOnDraw`** (`0x2000`) so cursor may advance.
2. **`CursorNextAlien`** (`CursorNextAlien`):
   - Skip if `playerOK` = 0 (player dying).
   - Skip if `waitOnDraw` ≠ 0.
   - Loop `INR` index; at **`CPI 0x37`** call **`MoveRefAlien`** (entire rack steps).
   - Skip dead flags until live alien; **`GetAlienCoords`** → `0x200B`; invasion if coord **`CPI 0x28`** (`JC L_1971`); set **`waitOnDraw`** = 1.
3. **`MoveRefAlien`** (`MoveRefAlien`): reset index to 0; copy pending delta into **`AddDelta`** on ref coords; toggle anim frame `0x2005`; applies horizontal step from edge logic (`RackBump` sets `0x2008` / `0x2007`).

### 5.3 `GetAlienCoords` (`GetAlienCoords`)

- Input: alien index in `L`.
- Start from **`0x2009`** (X) and **`0x200A`** (Y).
- Each full row: index − 11, X += `0x10`, row++.
- Remaining columns: Y += `0x10` per column.
- Output: draw HL in `C`/`L`; row in `D` for type.

### 5.4 Edge bump (not the same as `MoveRefAlien`)

**`PlyrShotAndBump`** (`PlyrShotAndBump`) calls **`PlayerShotHit`** then **`RackBump`** (`RackBump`). `RackBump` probes playfield edge columns; on hit, flips `rackDirection`, sets **`refAlienDXr`** to ±2 (right +3 when one alien left), sets **`refAlienDYr`** from **`rackDownDelta`** (8 px drop). Actual pixel motion still occurs in **`MoveRefAlien` → `AddDelta`**.

### 5.5 Native checklist (rack)

- [ ] Cursor advances only when draw/sync rules allow (or documented single-tick equivalent).
- [ ] Index `0x36` → wrap triggers **`MoveRefAlien`**, not fleet sound timer.
- [ ] Step +16 row/col matches **`GetAlienCoords`**.
- [ ] Edge bump sets deltas; **`AddDelta`** applies before next draw cycle.
- [ ] Animation frame toggles on rack step.
- [ ] Invasion at **`Y` vs `0x28`** per asm (`CursorNextAlien`).

---

## 6. Fleet march **sound** (DESC §3 table)

| Step | Asm |
|------|-----|
| ISR countdown | `TimeFleetSound` — `2096` decrements; at 0 reload from **`fleetSndReload`** (`2097`), set **`changeFleetSnd`** (`2095`) |
| Main loop | `FleetDelayExShip` — if `2095`, look up delay from lists **`0x1A11`** / **`0x1A21`** by **`numAliens`**, store in **`fleetSndReload`**, rotate march sound nibble on port 5 |

The **frames** in DESC §3 are the values in the **`0x1A21`** delay list (aliens ≥ threshold → delay). They govern **how often the bass/march sound advances**, not “sleep 52 frames before `MoveRefAlien`.”

---

## 7. Game objects (`RunGameObjs`)

Descriptor stride **`ScanLine224`** (16 bytes per object in ROM table). First bytes: timer / skip (`0xFE`) / end (`0xFF`). See comment block above **`RunGameObjs`** (`RunGameObjs`):

- 16-bit timer at `xx00`/`xx01`, or byte timer at `xx02`, then handler at `xx03`/`xx04`.
- Player’s third-byte governor **was reduced to 0** in ROM comment (“too slow”).

| Obj | Label | ISR notes (asm) |
|-----|--------|-----------------|
| 0 | `GameObj0` | **Mid-screen only**; move/draw player; cocktail top/bottom row |
| 1 | `GameObj1` | Player shot; mid or VBLANK depending on shot **Yn** half |
| 2 | `GameObj2` | Rolling shot; timer copied to `shotSync` |
| 3 | `GameObj3` | Plunger |
| 4 | `GameObj4` | Squiggly **or** UFO (shared) |

| DESC §8 handler | Native module (planned) |
|-----------------|-------------------------|
| `GameObj0` | `game.c` player |
| `GameObj1` | `game.c` shot |
| `GameObj2`–`4` | shots / ufo |

---

## 8. Player and player shot

### 8.1 Movement

- **`MovePlayerLeft` / `MovePlayerRight`**: clamp **`0x201B`** to **`0x30`–`0xD9`** (`MovePlayerLeft`).
- Invoked from player object handler when input read and timers allow (`GameObj0` path).

### 8.2 Draw / row

- Draw uses 5-byte structure at **`0x201A`** (`LHLD 0x201A`, `DrawSprite`, 16 rows — `GameObj0` snippet).
- Cocktail **`0x20EF`**: select **`0x201D`** vs fixed row (`0x36, 0x01` path in `GameObj0` handler bytes ~`0x0338`).

### 8.3 Fire

- **`PlrFireOrDemo`** (`PlrFireOrDemo`): if `plyrShotStatus` allows, init shot (**`InitPlyShot`**: `0x201B` + 8 → shot coord, activate `0x2025`).
- **`MovePlyShot`**: move shot; collision via **`PlayerShotHit`** in main loop.
- DESC: **4 px/frame** upward — **`MovePlyShot`** adds **`0x202C`** (4) to **`obj1CoorYr` (`0x2029`, HL low byte)**; miss when **`Yr ≥ 0xD8`** (`PlayerShotHit`). Do **not** decrement `0x201A`.

### 8.4 Native checklist (player)

- [ ] Horizontal limits on **`0x201B`** semantics (portrait-aware blit — see `playfield_layout.h`).
- [ ] Row coordinate / cocktail policy documented if not emulating cocktail.
- [ ] Shot state machine `0x2025` (values 2 = moving, 3/4/5 = explode phases per `PlayerShotHit`).
- [ ] Object timers if not running full `RunGameObjs` every half-frame.

---

## 9. Main loop services (`L_081F`)

Order in ROM (one iteration):

1. `PlrFireOrDemo`
2. `PlyrShotAndBump` → `PlayerShotHit`, `RackBump`
3. `CountAliens`
4. `AdjustScore`
5. Rack empty → turn end
6. `AShotReloadRate`, extra ship, `SpeedShots`, `ShotSound`
7. Player hit check `L_0A59`
8. `FleetDelayExShip`
9. `CtrlSaucerSound`
10. `JMP L_081F`

Native `game_tick` should preserve **collision before** new shot spawn and **rack bump** after shot hit, matching this bundle.

---

## 10. Combat — `PlayerShotHit` order

Entry: `plyrShotStatus` must be **`0x02`** (normal movement) (`PlayerShotHit`).

Rough decision tree (see asm for exact thresholds):

1. **`obj1CoorYr` ≥ `0xD8`** → `L_1530` miss (status **`0x03`**). Requires status **`0x02`**; status **`0x05`** returns immediately.
2. **`0x2002` unset** → out (wait for **`MovePlyShot`** / **`DrawSprCollision`** overlap).
3. **`obj1CoorYr` ≥ `0xCE`** → **`L_1579`**: **`0x2085` ← 1**, then **`L_1545`** (status **`0x04`**, clear **`0x2002`**). No rack lookup; **`SaucerScrTab`** scoring is separate.
4. Else compare shot to rack using **`refAlienYr`** (`0x2009`) and **`0x90`** shield bug path (`CodeBug1`).
5. **`FindRow` / `FindColumn`** → alien kill (status **`0x05`**, explosion timer **`0x2003`**) or **`L_1530`**.

**Native combat (C cites asm labels; asm comments describe ROM only):**

| ROM | Native | Harness |
|-----|--------|---------|
| `MovePlyShot` + `DrawSprCollision` | `shot.c` `draw_shot_collision` — overlap → `2002`; bunker VRAM notches via `scene_shield_vram_contains` | `check_player_shot_hits_shield` |
| `PlayerShotHit` / `L_1530` | `player_shot_hit` / `shot_hit_other` (status `03`) | same |
| `PlayerShotHit` alien kill | `rack_kill_alien`, status `05` | `check_player_shot_hits_alien` |
| `PlayerShotHit` / `L_1579` | `player_shot_hit` saucer band (`pix_l` ≥ `CE`), `saucer->hit`, status `04` | `check_player_shot_hits_saucer` |
| `HandleAlienShot` (player band) | `alien_shot.c` → `player_hit_by_alien_shot`, `DrawPlayerDie`, `RemoveShip` | `check_alien_shot_kills_player`, `check_player_death_respawn` |
| `HandleAlienShot` `DrawSprCollision` bunkers | `alien_shot.c` `draw_collision` → `vram_collision_merge` | `check_alien_shot_hits_shield` |

**Lives hold (`DrawNumShips`)**: P1 stash **`21FF`** starts at 3; **`RemoveShip`** decrements then calls **`DrawNumShips`** with the new count. Icons are 16-row **`PlayerSprite`** blits at screen **`0x2701`**, **`+0x200`** per slot, remainder cleared until **`H ≥ 0x35`**. Native **`player.lives`** is total ships; **`player_lives_reserve_count`** = `lives - 1` while playing (two icons at start). **`player_draw_lives_hold`** runs from **`scene_attract_draw_status`**, **`main`** after init, and after death/respawn.

**Saucer hit (`L_1579` / GameObj4)**: **`saucer_on_player_shot_hit`** sets **`2085`**, awards **`SaucerScrTab[208D]×10`** into **`GameScore`**, runs **SpriteSaucerExp** for **`0x1F`** ticks, then clears **`2084`**. **`EndOfBlowup`** advances **`208D`** (wrap at 15). Harness: **`check_player_shot_hits_saucer`**.

**Alien shot bunkers**: **`HandleAlienShot`** **`DrawSprCollision`** uses the same CopyShields VRAM notch as the player shot (`vram_collision_merge` / `scene_shield_vram_contains`); overlap with **`2061`** and **`pix_l`** bands still ends the bolt via **`alien_shot_end_on_hit`**. Harness: **`check_alien_shot_hits_shield`**.

**Saucer / UFO**: ROM **`GameObj4`** and **`TimeToSaucer`** share **`2032`/`2080`** with alien shots — native drives flight only from **`alien_shots_tick`**; **`saucer_tick`** is explode-only. **`CompYToBeam`** still splits motion across the two ISRs (mid-screen feels faster when **`pix_h` & 0x80** flips). Harness: **`check_saucer`**.

**Rack horizontal wrap**: **`RackBump`** probes **`0x3EA4`/`0x2524`** like ROM; when bunkers are gone, native also turns from **live column extent** (`ref_h + max_col×16`) past **`0xD8`/`0x38`**, not fixed **`ref_h > 0x5F`** (that turned narrow fleets mid-screen). Harness: **`check_rack_pix_h_bound`**.

**Round end / `L_16C9`**: After **`RemoveShip`** leaves **`21FF`** at 0 or **`invaded`**, **`game_tick`** clears **`2068`**, prints GAME OVER at **`0x2D18`**, hold, **`ClearPlayField`**, **`20EF=0`**. Invasion also runs **`L_16E6`** death (**`invasion_death`**, no respawn). Harness: **`check_lives_game_over`**, **`check_invasion_game_over`**.

Still open: 2P **`RememberShields1/2`** on **`L_02ED`** swap, full two-player **`L_1671`** interstitial, score print on game over.

---

## 11. Current native play slice vs this map

| Area | Status | Notes (review 2025-12-31) |
|------|--------|---------------------------|
| Orientation / rotate last | **OK** | `display_compose_frame` only; `game.c` uses asm coords |
| VRAM draw, rotation, harness | **OK** | `render.c`, `render-scene-test` |
| Player `LHLD 0x201A` | **OK** | `vram_blit_shifted(201B, 201A)`; shifter = **`201A & 7`** (`CnvtPixNumber`); `201D` cocktail only |
| Rack ref `0x2009`/`0x200A` | **OK** | `ref_2009`/`ref_200a` + `playfield_alien_pixel_at` matches `GetAlienCoords` |
| Rack cursor / `MoveRefAlien` | **OK** | `rack_cursor_next` / `rack_draw_alien` per 60 Hz frame; `waitOnDraw`; skip-dead; `AExplodeTime` stalls `2000`; harness `check_alien_march`, `check_rack_wait_draw` |
| Fleet sound delay table | **Wrong place** | Removed from cursor; **not** implemented as `TimeFleetSound` stub yet |
| `RackBump` / `PlyrShotAndBump` | **OK** | `rack_bump` (L_15C5 probes); called after `PlayerShotHit` in `shot_tick`; `check_rack_bump_one_alien`, march in `check_alien_march` |
| `RunGameObjs` timers | **Partial** | `player_tick`: `2010`/`2011` countdown (`check_player_move`); `shot_tick`: `GameObj1`×2 + `CompYToBeam` on `202A`; alien objs in `alien_shots_tick`; no unified `RunGameObjs` walker |
| `PlayerShotHit` | **Partial** | Aliens, top miss (`D8`), shield/`L_1530`, saucer band + **`SaucerScrTab`** + explode (`L_1579` / `CE`) |
| Shields in play | **Partial** | `shields.c`: P1/P2 **`2142`/`2242`** banks, **`RememberShields`/`RestoreShields`** HL walk; **`game_start_new_game`** `DrawShieldPl1`; live erosion unchanged; 2P swap remember not wired |
| Invasion `CPI 0x28` | **Partial** | `rack` flag + `game_tick` death / `L_16C9` banner / attract; no `L_16E6` spin |
| Game states / attract / score | **Partial** | Boot in attract (`game_init`); **I** / port1 bit0 coin → `20EB` BCD + `DrawNumCredits`; **1** / **2** start → `NewGame` (`game_start_new_game`, consumes credit, `20CE` for 2P); `WaitForStart` text when credits > 0; game over hold → attract + wait-start (no splash/demo ISR yet); score RAM not fully wired |
| Alien shots / UFO | **Partial** | Alien shots fire/move; player death + respawn; bunker erosion on **`DrawSprCollision`** |
| `game_tick` order | **Partial** | Should mirror `L_081F` bundle vs ISR draw order |

**Rule:** no new play-slice behavior without an asm label in code + a line in this checklist.

---

## 12. Suggested reading order for implementers

1. This file §2 (coords) + [`screen-rendering.md`](screen-rendering.md).
2. `invaders.asm` / `invaders.verified.asm`: read labels and comments for ROM behavior; opcodes are authoritative, comments may be wrong until corrected.
3. `CursorNextAlien`, `MoveRefAlien`, `GetAlienCoords`, `RackBump`, `L_081F`, `GameObj1`, `PlayerShotHit`.
4. [`DESC.md`](../DESC.md) for product-wide behavior and tables.