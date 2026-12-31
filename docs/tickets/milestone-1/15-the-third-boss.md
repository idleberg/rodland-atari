# 15: The third boss

Status: done

**What to build:** The boss stage after the 30th level: `TaskBoss18` with its arms, mouth and eyes, and what the levels from the 21st on add: shots that go up, boomerangs, bobbers and `TaskBonus6`. The routines are the rows with this ticket's number in `routines.md`.

- Nothing in it is new.
- `EnemyClampX` (`$9F9A`) is in C already (ticket 11), and so is `BossHitFlash` (`$8104`, ticket 13), but not `$810E` after it.
- `whole-game-p1` beats the boss, from frame 60915 on, and has all but one instruction of `Boss18Think`. None of the runs has `TaskShotUp`.

**N:** frame 31551 of `every-level`.

**Blocked by:** 14 (The second boss).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier of `every-level` is frame 31551. What Musashi runs next there is `TaskBonus4` (`$AB48`, ticket 16). The other frontiers are where they were.

The ticks that a model miss changes are 4 in `whole-game-p1`, 1 in `every-level` and none in the others, as before. With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each task of this ticket still matches on `every-level` and on `whole-game-p1`, except for `TaskShotUp`, which no run has. `test_the_throws` has that one.

**`BonusBolt` (`$AA8A`) is still the original's.** `TaskBonus6` calls it, but `every-level` never gets to it, so it's ticket 17's.

**`Quake` (`$C5B8`) is only an `rts` here**, as ticket 05 says. `Boss18Think` charges it. `QuakeY` is what the Amiga version moves the picture by, and is always 0.

**`test_the_third_boss`, `test_the_bolts` and `test_a_bobber` are new.** In every second round, the third boss comes in and only gets a push now and then. In the others, it's put into any state at any height all the time. `TaskBoss18` writes its Y back after each wait, so the test can't set that, and moves it by its DY. `test_the_throws` and `test_a_bonus` have the other new tasks. Together they get to every line that's new.

**`TaskBoss17` and `TaskBoss18` look for rods in the same way**, so `boss_hit` and `boss_rod_check` have that for both. `reach` has what `TaskReach7` and `TaskReachE` do in each tick.
