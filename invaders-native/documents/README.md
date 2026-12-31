# invaders-native — supplementary documentation

[`DESC.md`](../DESC.md) is the **behavioral contract** (what the game must do). This folder holds **implementation and rendering** detail so DESC stays maintainable.

**Agent reboot:** read [`../prompt.md`](../prompt.md) first. `game-core.md` is for later phases only.

| Document | When to read |
|----------|----------------|
| [`game-core.md`](game-core.md) | Simulation logic, ISR vs main loop, RAM map, asm labels for native `game_tick` |
| [`coordinate-model.md`](coordinate-model.md) | **Root cause map:** pixel `HL`, `ConvToScr`, shifter `L&7`, rotation last |
| [`screen-rendering.md`](screen-rendering.md) | VRAM, HL bytes vs landscape pixels, blits, rotation, bunkers, `render-scene-test` |
| [`../src/playfield_layout.h`](../src/playfield_layout.h) | Rack ref coords, shield HL (ROM vs portrait) |
| [`graphics-catalog.md`](graphics-catalog.md) | Sprite ids, ROM labels, sizes, `extract_sprites.py` |
| [`hardware.txt`](hardware.txt) | Original framebuffer, ports, dips (from MAME notes) |
| [`../assets/sprites/README.md`](../assets/sprites/README.md) | Generated assets layout, bit conventions |

**Agent skill:** `~/.cursor/skills/invaders-native-screen/SKILL.md` (points here for rendering).

Add new topics as new files under `documents/` rather than expanding DESC appendices.