# 09: Enemies that walk

Status: ready-for-agent

**What to build:** The enemies' walking, waiting, turning and falling, and what they do when a player is near. The routines are the rows with this ticket's number in `routines.md`.

- It has the most blocks of all slices, 417, but 798 of its 844 instructions are the Amiga's. If it's too much for one session, `EnemyThink` and the ways to move can go first, and what hits an enemy after them.
- `EnemyTurn` and `EnemyTargetY` are near.

**N:** frame 2200 of `every-level`, and 2742 of `one-player` and `two-player`. `attract-loop` stays at 2235.

**Blocked by:** 08 (The players and a level's first frames).

- [ ] What every slice has to do (`spec.md`).
