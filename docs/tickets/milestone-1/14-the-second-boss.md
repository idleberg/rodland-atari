# 14: The second boss

Status: done

**What to build:** The boss stage after the 20th level: `TaskBoss17`, its parts and its spouts, and what the levels before it add. The routines are the rows with this ticket's number in `routines.md`.

- `CellPairEnd` draws one end of a pair of cells that lead to each other.
- `TaskSfxBounce` and `$F3E8` (`TaskSfxBlast`) are the only new code.
- `SeenFar` (`$9BCC`) is in C already (ticket 09).

**N:** frame 19628 of `every-level`, and `attract-loop` stays at its end (18300).

**Blocked by:** 13 (The first boss).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier of `every-level` is frame 19628. What Musashi runs next there is `TaskBonus6` (`$AA22`, ticket 15). The other frontiers are where they were, and `attract-loop` still gets to its end.

The ticks that a model miss changes are 4 in `whole-game-p1`, 1 in `every-level` and none in the others, as before. With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, `TaskBoss17`, `LevelCellPairs`, `TaskSfxBlast` and `TaskSfxBounce` still match on `every-level`. The boss's three tasks do on `whole-game-p1`, the only run that has `TaskBossPart` and `TaskBossSpout`, because `every-level` skips the boss with the cheat.

**`test_the_second_boss` is new.** In every second round, the boss comes up, lets minions out, is hit and goes down by itself. In the others, it's put into any state all the time. `test_the_sounds` has the two new sounds, and `test_the_levels` already had the cell pairs of all 40 levels. Together they get to every line that's new.

**`TaskBoss16` and `TaskBoss17` start and end with the same code**, so `boss_waits` and `boss_runs` have that for both.
