# 17: The other bonuses

Status: ready-for-agent

**What to build:** The bonuses that only `whole-game-p1` takes: bolts, balls that bounce, sparks, the one that spreads and splits, and points. The routines are the rows with this ticket's number in `routines.md`.

- `whole-game-p1` has every instruction of it, first in frame 7949.
- The new code is two sound effects.
- `BlastStep` (`$A86A`) and what's at `$A860` are in C already (ticket 11).

**N:** frame 93161 of `whole-game-p1`.

**Blocked by:** 18 (The EXTRA bonus), which that run gets to first.

- [ ] What every slice has to do (`spec.md`).
