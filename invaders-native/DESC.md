# Technical & Behavioral Specification: 1978 Arcade Space Invaders

Authentic behavioral recreation of the 1978 Taito Space Invaders arcade game, matching the Intel 8080 ROM logic described in [`invaders.asm`](invaders.asm). This document is the **behavioral contract** for a **native C** game core (no CPU emulation): timers, movement, scoring, states.

**Not in this file:** rendering pipelines, VRAM addressing, sprite extraction tables, and harness usage — see [`documents/README.md`](documents/README.md).

## Purpose and sources

- **Goal:** Player-visible parity with the original ROM — timers, tables, movement, scoring, and known bugs (e.g. UFO 15-shot wrap).
- **Runtime model:** One **60 Hz** simulation tick. The original splits work between mid-screen and VBlank ISRs; the remake **does not** replicate ISR phasing if aggregate behavior matches (see section 2).
- **Primary source:** [`invaders.asm`](invaders.asm) (`{ram.*}`, `{code.*}`, data labels).
- **Secondary:** [`documents/hardware.txt`](documents/hardware.txt) (ports, dips, framebuffer size).
- **Non-goals:** 8080 emulation, cycle-accurate timing, unmodified shift-register collision hardware, port 6 debug writes.

---

## 1. Display & coordinate system

- **Simulation orientation:** Native C follows **asm / landscape VRAM** only; **rotate for the player at display compose**, do not mirror portrait axes in `game.c` ([`documents/game-core.md`](documents/game-core.md) — orientation box).
- **Framebuffer:** 256×224, 1 bpp, base `0x2400` (see [`documents/hardware.txt`](documents/hardware.txt)).
- **Host:** Portrait GTK view with color bands; implementation in [`documents/screen-rendering.md`](documents/screen-rendering.md).
- **Playfield X:** Cannon **`0x30`–`0xD9`** (`MovePlayerLeft` / `MovePlayerRight` on **`0x201B`**); rack ref **`0x3878`** on wave setup (`NewGame` / `InitRack` → **`0x2009`/`0x200A`**).
- **Frame rate:** 60 Hz.
- **Sprites / shields:** 1 bpp overlap collision; four bunkers (`shield_template`); erosion per player in cocktail mode. Asset ids: [`documents/graphics-catalog.md`](documents/graphics-catalog.md).

**Native port:** ROM uses **(Xr, Yr)** + `DrawSprite`; the GTK host rotates landscape VRAM to portrait. Cannon limits and rack refs must follow **`GetAlienCoords`** / **`0x201B`**, not guessed pixel axes. See [`documents/game-core.md`](documents/game-core.md) §2 and [`src/playfield_layout.h`](src/playfield_layout.h).

---

## 2. Simulation tick (60 Hz)

Each frame, in order:

1. Input (section 10).
2. State machine (section 7).
3. Fleet march **audio** timers (section 3 table) — loaded in `FleetDelayExShip` / `TimeFleetSound`; **not** a substitute for rack cursor timing (see [`documents/game-core.md`](documents/game-core.md) §5–§6).
4. Alien rack cursor — `CursorNextAlien` advances when `waitOnDraw` clear; `MoveRefAlien` when index passes **`0x37`**.
5. Player move / fire / death handling.
6. Player shot — **4 px/frame** upward; one shot max.
7. Alien shots — max **3** active; **one** shot type serviced per frame (rolling, plunger, squiggly round-robin).
8. Squiggly or UFO in shared slot (sections 4-5).
9. Saucer spawn timer.
10. Compose framebuffer.

**Invariants:** One **draw opportunity** per alien index per rack cycle (`DrawAlien` + `waitOnDraw`); **`MoveRefAlien`** once per full index wrap. Each active alien shot updates about once every 3 frames (ROM shot sync).

**Implementation map:** [`documents/game-core.md`](documents/game-core.md) (ISR vs `game_tick`, RAM, asm labels).

---

## 3. Alien formation, movement & waves

- **Grid:** 5×11; **16 px** step between alien positions (8 px wide sprites); rows 0–1 = 10 pts, 2–3 = 20 pts, row 4 = 30 pts.
- **Animation:** 2-frame walk cycle.
- **Step:** 2 px horizontal per rack tick; edge → drop **8 px** and reverse direction.
- **Last alien:** 2 px/frame left, 3 px/frame right.
- **Invasion:** Alien reaches player row → game over.
- **Wave Y:** First wave `0x78`; then `AlienStartTable`: `0x60, 0x50, 0x48, 0x48, 0x48, 0x40, 0x40, 0x40`; 10th wave loops to wave 2 height.
- **March delay (frames between bass steps — fleet sound only)** vs aliens remaining (ROM `0x1A11` / `0x1A21`, `fleetSndReload`):

  | Aliens >= | Frames | | Aliens >= | Frames |
  |-----------|--------|-|-----------|--------|
  | 50 | 52 | | 10 | 19 |
  | 43 | 46 | | 8 | 16 |
  | 36 | 39 | | 7 | 14 |
  | 29 | 34 | | 6 | 13 |
  | 22 | 28 | | 5 | 12 |
  | 17 | 24 | | 4 | 11 |
  | 13 | 21 | | 3 | 9 |
  | | | | 2 | 7 |
  | | | | 1 | 5 |

---

## 4. Alien firing (three shot types)

- **Speed:** 4 px per service; **5 px** when <=8 aliens remain.
- **Reload:** `ShotReloadRate` bytes `0x30, 0x10, 0x0B, 0x08, 0x07` by score band (`AReloadScoreTab` / score MSB compare).
- **Plunger columns (0-based):** `0, 6, 0, 0, 0, 3, 10, 0, 5, 2, 0, 0, 10, 8, 1, 7` from `ColFireTable`. Off when 1 alien left.
- **Squiggly:** Advances through `ColFireTable`; shares GameObj4 with saucer.
- **Rolling:** Targets column above player.
- Fire from bottom-most live alien in column.

---

## 5. Flying saucer

- Timer `0x0600` after rack drops below wave-1 start; needs >=8 aliens, no squiggly in slot.
- Direction from player shots-fired parity: odd → from left +2 px/frame; even → from right -2 px/frame.
- Points from `SaucerScrTab` (x10): `[100,50,50,100,150,100,100,50,300,100,100,100,50,150,100,50]`; index wraps at **15** (16th entry unused).

---

## 6. Lives & scoring

- Lives 3-6 (dip); extra life once at 1500 (dip may use 1000).
- Death: ~0.5 s `player_explode` toggle; clear shots; respawn.
- Alien points by row (section 3).

---

## 7. Game states

Attract/splash without credits; coin → credits (max 99 BCD); wait start; `NewGame` consumes credit; play with `gameMode`; death and rack-clear interstitials; two-player alternation with shield RAM swap and ~2 s delay; demo without credits; game over to attract.

---

## 8. Runtime entities

| Obj | Handler | Role |
|-----|---------|------|
| 0 | GameObj0 | Player |
| 1 | GameObj1 | Player shot |
| 2 | GameObj2 | Rolling shot |
| 3 | GameObj3 | Plunger shot |
| 4 | GameObj4 | Squiggly or UFO |

16-byte task timers in `RunGameObjs`.

---

## 9. Combat

Bitmask overlap; shields erode; `PlayerShotHit` ordering for aliens, shields, saucer, shots.

---

## 10. Input

COIN (IN1.0), P1 START (IN1.2), FIRE (IN1.4), L/R (IN1.5-6). Desktop: **I**, **Space**, arrows per README. Dips: lives, bonus 1000/1500, tilt.

---

## 11. Sound

Shoot, explosion, invader killed, fastinvader1-4 march rotation, UFO pitches — WAV mapping in [`emu-machine/src/emu-sound.c`](../emu-machine/src/emu-sound.c). March uses section 3 table.

---

## Appendix A — Traceability

| Topic | Asm / doc |
|-------|-----|
| Native port map | [`documents/game-core.md`](documents/game-core.md) |
| ISRs | `ScanLine224`, `ScanLine96` |
| Objects | `RunGameObjs`, `GameObj0`-`4` |
| Rack | `InitRack`, `CursorNextAlien`, `RackBump` |
| Waves | `AlienStartTable` |
| Fleet sound | `0x1A11`, `FleetDelayExShip` |
| Shots | `ColFireTable`, `HandleAlienShot` |
| UFO | `SaucerScrTab`, `TimeToSaucer` |
| Shields | `ShieldImage`, `CopyShields` |

---

## Appendix B — Code layout (informative)

`game_tick()` at 60 Hz replaces `emu_execute()`. Modules: state, rack, shots, UFO, collide, render; graphics from `assets/sprites/generated`. See [`documents/README.md`](documents/README.md).
