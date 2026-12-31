# 14: The second boss

Status: ready-for-agent

**What to build:** The boss stage after the 20th level: `TaskBoss17`, its parts and its spouts, and what the levels before it add. The routines are the rows with this ticket's number in `routines.md`.

- `CellPairEnd` joins two cells of a level.
- `TaskSfxBounce` and `$F3E8` are the only new code.
- `SeenFar` (`$9BCC`) is in C already (ticket 09).

**N:** frame 19628 of `every-level`, and `attract-loop` stays at its end (18300).

**Blocked by:** 13 (The first boss).

- [ ] What every slice has to do (`spec.md`).
