# invaders-native — supplementary documentation

[`DESC.md`](../DESC.md) is the **behavioral contract** (what the game must do). This folder holds **implementation and rendering** detail so DESC stays maintainable.

**Agent reboot:** read [`../prompt.md`](../prompt.md) first. `game-core.md` is for later phases only.

**Listing authority:** [`../invaders.asm`](../invaders.asm) opcodes, labels, and data are correct. Comments in that file may be wrong. Read the instructions and `DB` bytes. [`../invaders.verified.asm`](../invaders.verified.asm) keeps the same source and only comments that were checked.

| Document | When to read |
|----------|----------------|
| [`game-core.md`](game-core.md) | Simulation logic, ISR vs main loop, RAM map, asm labels for native `game_tick` |
| [`coordinate-model.md`](coordinate-model.md) | **Root cause map:** pixel `HL`, `ConvToScr`, shifter `L&7`, rotation last |
| [`screen-rendering.md`](screen-rendering.md) | VRAM, HL bytes vs landscape pixels, blits, rotation, bunkers, `render-scene-test` |
| [`../src/scene_attract.h`](../src/scene_attract.h) | Phase 0 ROM HL constants (player `1B1A`, rack `3878`, shields `2806`) |
| [`graphics-catalog.md`](graphics-catalog.md) | Sprite ids, ROM labels, sizes, `extract_sprites.py` / `extract_font.py` |
| [`hardware.txt`](hardware.txt) | Original framebuffer, ports, dips (from MAME notes) |

**Agent skill:** `~/.cursor/skills/invaders-native-screen/SKILL.md` (points here for rendering).

Add new topics as new files under `documents/` rather than expanding DESC appendices.