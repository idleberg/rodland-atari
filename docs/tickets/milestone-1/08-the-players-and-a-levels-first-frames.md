# 08: The players and a level's first frames

Status: ready-for-agent

**What to build:** The players appear and walk, and pick flowers. The routines are the rows with this ticket's number in `routines.md`.

- **New, and most of the work:** `SpriteDraw16`, `HudPanelDraw` and `TextGlyph`. `SpriteDraw16` is `SpriteDraw32` for a narrower sprite, and it leaves its last `A4` too.
- The players' code is the Amiga's. `PlayerStep`, `PlayerTerrain` and `FlowerPick` are near.
- **`PlayerTerrain` (`$B748`) gets what the last task left in `D7`** when `$B5B0` calls it, and only its time depends on that (ADR 0005).
- `DemoStreamStart` plays a demo's inputs.
- `$CAAE` is in C already, as a part of `TileDraw` (ticket 07).

**N:** frame 2034 of `every-level`, 2262 of `two-player` and 2270 of `one-player`. `attract-loop` stays at 2235.

**Blocked by:** 07 (Setting up a level).

- [ ] What every slice has to do (`spec.md`).
