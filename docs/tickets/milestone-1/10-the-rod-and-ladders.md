# 10: The rod and ladders

Status: ready-for-agent

**What to build:** The rod, the ladders that a player makes, and the widest sprites. The routines are the rows with this ticket's number in `routines.md`.

- **`SpriteDrawWide`** is new and most of what's new here, with the loop at `$CF68`. The runs draw few of them before the first boss.
- **`PlayerSmash` writes through the `A4` that the last task left** (`spec.md`). C gets it with `cpu_reg(A4)`, and what leaves it has to set it with `cpu_set_a4`. The Amiga port has that too, and its `src/core.h` says who sets it.
- The first sound effects start here: `PlaySfx`, `SfxCheck` and `SfxEnd`, and the noise.

**N:** frame 2706 of `every-level`, 2875 of `one-player`, 2931 of `two-player` and 3691 of `attract-loop`.

**Blocked by:** 09 (Enemies that walk).

- [ ] What every slice has to do (`spec.md`).
