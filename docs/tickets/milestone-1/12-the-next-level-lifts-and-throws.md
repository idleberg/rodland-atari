# 12: The next level, lifts and throws

Status: ready-for-agent

**What to build:** From one level into the next, and what later levels add before the first boss. The routines are the rows with this ticket's number in `routines.md`.

- **The scroll between two levels**, `TaskScrollIn` and `ScrollRun`, is near. What moves the picture is `$CBA2`, which copies it with the CPU and is done in ticket 06.
- `LevelAfter`, `BossStage` and `GameOverScreen` are near.
- **`TaskBonusBeam` writes through the `A3` that the last task left**, as `PlayerSmash` does with `A4` (`spec.md`). C gets it with `cpu_reg(A3)`.
- Lifts, enemies that throw, and two bonuses. The two new routines are sound effects.

**N:** the ends of `one-player` (3600) and `two-player` (3800), 9451 of `every-level` and 14346 of `attract-loop`.

**Blocked by:** 11 (Catching, smashing and dying).

- [ ] What every slice has to do (`spec.md`).
