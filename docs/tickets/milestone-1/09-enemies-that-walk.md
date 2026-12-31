# 09: Enemies that walk

Status: ready-for-agent

**What to build:** The enemies' walking, waiting, turning and falling, and what they do when a player is near. The routines are the rows with this ticket's number in `routines.md`.

- It has the most blocks of all slices, 417, but 798 of its 844 instructions are the Amiga's. If it's too much for one session, `EnemyThink` and the ways to move can go first, and what hits an enemy after them.
- `EnemyTurn` and `EnemyTargetY` are near.
- **`LadderNear` (`$9692`) can look at what's left in `D2`.** An enemy of bank 3 or 11 at X 8 or 9 looks 16 pixels to its left (`$9D36`). That's outside the level, so `btst` reads the upper half of `D2`, and that decides whether the enemy may go left. The Amiga port has `LeftD2Hi` for it. `test_an_enemy` leaves these two banks out until then (ticket 08).

**N:** frame 2200 of `every-level`, and 2742 of `one-player` and `two-player`. `attract-loop` stays at 2235.

**Blocked by:** 08 (The players and a level's first frames).

- [ ] What every slice has to do (`spec.md`).
