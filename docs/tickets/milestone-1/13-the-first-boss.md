# 13: The first boss

Status: ready-for-agent

**What to build:** The boss stage after the 10th level: `TaskBoss16`, its minions, and the fireworks when it's cleared. The routines are the rows with this ticket's number in `routines.md`.

- A boss stage has a second screen (`BossScreenAlloc` and `BossScreenFree`). The `SHOT` at 10000 of `every-level` has it.
- `every-level` skips the boss with the cheat. `whole-game-p1` has it beaten by hand, from frame 18051 on, but its frontier is in the EXTRA bonus until 18 is done. Parity still compares every frame of it.

**N:** frame 15309 of `every-level`. `attract-loop` stays at its end (18300).

**Blocked by:** 12 (The next level, lifts and throws).

- [ ] What every slice has to do (`spec.md`).
