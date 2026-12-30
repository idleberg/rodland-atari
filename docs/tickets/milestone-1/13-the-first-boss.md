# 13: The first boss

Status: ready-for-agent

**What to build:** The boss stage after the 10th level: `TaskBoss16`, its minions, and the fireworks when it's cleared. The routines are the rows with this ticket's number in `routines.md`.

- A boss stage has a second screen (`BossScreenAlloc` and `BossScreenFree`). The `SHOT` at 10000 of `every-level` has it.
- `every-level` skips the boss with the cheat. `whole-game` will have it beaten by hand. Until then, `BossHit` and `MinionCaught` have only what two random players do to them, so they need good differential tests.

**N:** frame 15309 of `every-level`. `attract-loop` stays at 14346.

**Blocked by:** 12 (The next level, lifts and throws).

- [ ] What every slice has to do (`spec.md`).
