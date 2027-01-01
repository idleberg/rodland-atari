# 17: The other bonuses

Status: done

**What to build:** The bonuses that only `whole-game-p1` takes: bolts, balls that bounce, sparks, the one that spreads and splits, and points. The routines are the rows with this ticket's number in `routines.md`.

- `whole-game-p1` has every instruction of it, first in frame 7949.
- The new code is two sound effects.
- `BlastStep` (`$A86A`) and what's at `$A860` are in C already (ticket 11).

**N:** frame 93161 of `whole-game-p1`.

**Blocked by:** 18 (The EXTRA bonus), which that run gets to first.

- [x] What every slice has to do (`spec.md`).

## Comments

**2027-01-01:** All eight runs match with the reference's clock. The C frontier of `whole-game-p1` is frame 93161. What Musashi runs next there is `Boss19Parts` (`$6E38`, ticket 19). `two-players` is now in C to its end, frame 11460, and so is every other run.

The ticks that a model miss changes are 4 in `whole-game-p1`, 1 in `every-level` and none in the others, as before. With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each of the nine new traps still matches on `whole-game-p1`, and `TaskBonusPoints` does on `two-players`, too.

**Points count more than once if a player gets them on their way up.** `TaskBonusPoints` only looks whether they're over after its 16 steps up, so the player has them again in each one that's left.

**The two sounds have other names now.** `TaskSfx9` is `TaskSfxBossHit`, because only `BossHitFlash` plays it, and `TaskSfxB` is `TaskSfxRebound`, as in the Amiga port. `$1366E`, which `LevelPlay` clears, is `PointsCount`.

**A branch of `TaskBonusSpark` isn't in C.** The one at `$AD7E` ends a spark when its count from 30 gets to 0, but its 10 ticks are always over before that.

**`test_what_bonuses_shoot` and `test_the_points` are new**, and `test_a_bonus`, `test_the_bolts` and `test_the_sounds` have the new tasks, too. Together they get to every line that's new. `TaskBonusBall` has rounds of its own in the first one, because `test_a_bonus` has more bonuses to choose from and no longer gets to its bounce.

**All seven bonuses that a player takes start in the same way**, so `bonus_start` has that, and `beam_ends` has the wait at the end of four of them. `shot_place`, `shot_step` and `shot_ends` are what bolts, balls, sparks and halves share. `sink` is how points and letters fall.
