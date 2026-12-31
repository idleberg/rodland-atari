# 16: The last boss's start, the ending and the names

Status: done

**What to build:** What's left of `every-level`: the last boss until it's hit the first time, the way through the ending to the game over, and entering a name. The routines are the rows with this ticket's number in `routines.md`.

- The rest of the last boss is in 19 and 20, because only `whole-game-p1` gets there.
- `HiScoreSave` writes a sector through `DiskIo`. The hybrid keeps what's written, and the disk image isn't changed.
- `$DFEC` is the figure on the high scores' screen that falls when Space is pressed. It never ran, because the key has to come while the VBL handler runs (ticket 04 of `bootstrap`).

**N:** the end of `every-level` (37000).

**Blocked by:** 15 (The third boss).

- [x] What every slice has to do (`spec.md`).
- [x] The C frontier of every scripted run is at its end.

## Comments

**2027-01-01:** All eight runs match with the reference's clock. The C frontier of `every-level` is frame 37000, its end, so every scripted run is in C all the way. The master runs' frontiers are where they were.

The ticks that a model miss changes are 4 in `whole-game-p1`, 1 in `every-level` and none in the others, as before. With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, `TaskBoss19`, `TaskBonus4`, `GameOver`, `HiScoreSave` and both name tasks still match on `every-level` and on `whole-game-p1`. All but the first two do on `two-players`, too. No run has `TaskWalkDrop`, so `test_the_high_scores` and `test_TaskWalkDrop` have that one.

**The second try of `HiScoreSave` (`$DB5E` to `$DB74`) isn't translated.** It formats the track after a write that has failed, and `DiskIo` never fails in the hybrid. It's on ticket 21's list.

**Three routines are still the original's.** `TaskBoss19` calls `Boss19Parts` (`$6E38`) and lets out `TaskBoss19B` (`$6EEE`) once it's beaten, which is ticket 19's. `TaskBonus4` calls `BonusBall4` (`$AB8E`), which is ticket 17's. `every-level` gets to none of them.

**`test_the_names`, `test_the_last_boss` and `test_TaskWalkDrop` are new.** The first one goes from the end of a game through both names to the disk, and loads the table from there again. The second one works like `test_the_third_boss`. `test_a_bonus` has `TaskBonus4`. Together they get to every line that's new, but for the ways out that `--original` takes.

**The bosses share more now.** `boss_beaten` is how `TaskBoss18` and `TaskBoss19` start each state in which they can be hit. `boss_hit` and `boss_rod_check` also do a boss without parts. `beam_ends` is the wait at the end of `TaskBonus4` and `TaskBonus6`.
