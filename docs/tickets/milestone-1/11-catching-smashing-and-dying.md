# 11: Catching, smashing and dying

Status: ready-for-agent

**What to build:** An enemy caught and smashed, what it leaves, and a player who dies. The routines are the rows with this ticket's number in `routines.md`.

- All but the sound effects at `$F2A4` to `$F356` is the Amiga's.
- `BonusOut` and `BonusTaken` are what every bonus uses. Of the bonuses, only `TaskBonusBlast` is in this slice.
- `ObjectSpawnChild` (`$5E4A`) and `LiftBelow` (`$9F0C` and `$9F20`) are in C already (ticket 09), and so is `ObjectRewatch` (`$5B8E`, ticket 10).
- With `EnemyCaught` and `EnemySmashed` in C, `EnemyThinkOn` in `src/traps.c` can go, and so can `EnemyTouch`'s trap. It's only there because `EnemySmashed` calls it.
- `BonusTaken` goes on into the EXTRA letters (`$AF3E`), which stay on Musashi until 18.

**N:** frame 3210 of `one-player`, 3451 of `two-player` and 3535 of `every-level`. `attract-loop` stays at 3691.

**Blocked by:** 10 (The rod and ladders).

- [ ] What every slice has to do (`spec.md`).
