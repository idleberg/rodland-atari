# 12: The next level, lifts and throws

Status: done

**What to build:** From one level into the next, and what later levels add before the first boss. The routines are the rows with this ticket's number in `routines.md`.

- **The scroll between two levels**, `TaskScrollIn` and `ScrollRun`, is near. What moves the picture is `$CBA2`, which copies it with the CPU and is done in ticket 06.
- `LevelAfter`, `BossStage` and `GameOverScreen` are near.
- **`TaskBonusBeam` writes through the `A3` that the last task left**, as `PlayerSmash` does with `A4` (`spec.md`). C gets it with `cpu_reg(A3)`.
- Lifts, enemies that throw, and two bonuses. The two new routines are sound effects.

**N:** the ends of `one-player` (3600) and `two-player` (3800), 9451 of `every-level` and 14346 of `attract-loop`.

**Blocked by:** 11 (Catching, smashing and dying).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier is where `spec.md`'s table has it, or later: `one-player` and `two-player` get to their ends in C, and it's frame 9451 in `every-level`, 1958 in `extra` and 3126 in `whole-game-p1`. In `two-players` it's 2111. `attract-loop` gets to its end as well, and not only to 14346, because `SeenFar` (`$9BCC`) from ticket 14 has been in C since ticket 09. What Musashi runs next is `TaskEnemyLetOut` (`$A154`, ticket 13) in `every-level`, `$A466` (ticket 18) in `extra` and `whole-game-p1`, and `$B03E` (ticket 17) in `two-players`.

The ticks that a model miss changes are 4 in `whole-game-p1`, 1 in `every-level` and none in the others, as before. With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each routine of this ticket that has a trap still matches on a run that gets to it, most of them on `attract-loop`.

**A lift can start before `LiftSpawn` has set its record.** `LiftSpawn` writes `$16C` after `ObjectSpawn`, and a VBL can come in between and run `TaskLift`. The original only reads it once the level has started. `TaskLift` in C first read it at its start, and `attract-loop` found that at frame 3718. So a task in C has to read what its spawner sets where the original does. `test_a_lift` sets the record a turn later now.

**`test_the_throws` and `test_a_lift` are new.** `test_a_bonus` has all three bonuses that are in C, with shots that hit something, fly out or are over early, and `A3` somewhere else each time for `TaskBonusBeam`. `test_the_games` goes from level to level in C, with the story, the bosses' stages, EXTRA and the end of the game. Only `BossClear` and `ExtraBonus` just count there. Together they get to every line that's new.

**`test_the_interrupts` failed with some seeds**, also without this ticket's code. The new tests come before it and change its random numbers, so it got one of those. A VBL came in the middle of `PaletteSplitsSet` (`$EDA8`), where the original has a return address on its stack and C is through already. The head of `TaskListFrame` keeps that `A7`, and nothing uses it again. So `clear_stacks` leaves it out in every test now but the scheduler's, and not only from the entry point on.

**`go_on` can go from C to the original now**, so what only a task jumps to doesn't need a function in `src/traps.c`. `EnemyBoss` is gone from there.

**Still the original's:** a boss's record, map pack and screen (`BossRecordSet`, `ExtraStageMapPack`, `BossScreenAlloc` and `BossScreenFree`) and `BossClear`, all in ticket 13, and `ExtraBonus` in ticket 18.
