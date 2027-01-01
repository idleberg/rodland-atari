# 18: The EXTRA bonus

Status: done

**What to build:** The time after the last flower, the five letters, and the scene for all of them. The routines are the rows with this ticket's number in `routines.md`.

- Only the master runs get to it. In `extra`, the time after the last flower starts in frame 1959, the scene in 4596, and the badge in 4982.
- **The badge at `$E452` starts at an angle that it never sets**, so it's what an earlier object left in the block (ADR 0006).
- `$64EE` works out a position from an angle and a radius. The last boss calls it too.
- `ExtraBonus` is near and has the most of it. It has a screen of its own.

**N:** the end of `extra` (6998), and frame 7948 of `whole-game-p1`.

**Blocked by:** 16 (The last boss's start, the ending and the names).

- [x] What every slice has to do (`spec.md`).

## Comments

**2027-01-01:** All eight runs match with the reference's clock. The C frontier of `extra` is frame 6998, its end, and that of `whole-game-p1` is frame 7948. What Musashi runs next there is `$B03E` (ticket 17). The same routine now stops `two-players` at frame 2111. The scripted runs are still in C all the way.

The ticks that a model miss changes are 4 in `whole-game-p1`, 1 in `every-level` and none in the others, as before. With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each of the 13 new traps still matches on `extra`. `CirclePoint`, `TaskFlowersAll`, `TaskBonusExtra`, `ExtraBonus` and `ExtraBadge` do on `whole-game-p1`, too.

**The last letter ends the level at once.** `ExtraTaken` sets `GameQuit` for it, so `TaskLevelEnd` doesn't wait.

**Two pieces have no caller and aren't translated:** `$E314` to `$E32B`, and `$E47E` to `$E49F`. They're on ticket 21's list.

**`test_CirclePoint`, `test_TaskFlowersAll`, `test_a_letter` and `test_the_extra_bonus` are new**, and `test_the_games` runs the real `ExtraBonus` now. The fire button can cut a letter off while it circles in. No run has that, so `test_the_extra_bonus` does it. Together they get to every line that's new, but for the way out of `ExtraBonus` that `--original` takes.

**New tests go at the end of `main`.** One that's further up changes the random numbers of all that follow. With an unlucky sequence, `test_the_games` runs out of its small heap, and then `AllocMemWait` waits forever. That happened once. Six other seeds were fine.

**The title and the EXTRA scene load their pictures in the same way**, so `picture_read` does both. `jump_out` is how `BonusOut` and `TaskBonusExtra` come out of a block.
