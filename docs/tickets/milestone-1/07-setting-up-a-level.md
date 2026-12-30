# 07: Setting up a level

Status: ready-for-agent

**What to build:** A level from its data to the picture: the map, floors, ladders, flowers, lifts, and the enemies. The routines are the rows with this ticket's number in `routines.md`.

- **New:** `TileCopy` and `TileBlit`. The rest of the map's drawing is the Amiga's.
- `RandomNext` has to be right to the bit, because every enemy asks it.
- Lifts, bobbers and pairs of cells aren't in every level. `every-level` has all of them.

**N:** frame 1970 of `every-level`, 2198 of `two-player`, 2206 of `one-player` and 2235 of `attract-loop`.

**Blocked by:** 06 (The high scores and the first objects).

- [ ] What every slice has to do (`spec.md`).
