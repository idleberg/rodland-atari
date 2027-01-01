# 19: The last boss, first half

Status: done

**What to build:** The last boss after it's beaten the first time, `$6D92` to `$73CA`: `Boss19Beaten`, its fall, and its next two forms, `TaskBoss19B` and `TaskBoss19C`. The routines are the rows with this ticket's number in `routines.md`.

- Only `whole-game-p1` gets to it, from frame 93162 on. Nine instructions never ran.
- `$71B4` isn't in the Amiga version: a task that each hit starts, which shows something for 20 ticks.

**N:** frame 95258 of `whole-game-p1`.

**Blocked by:** 17 (The other bonuses), which that run gets to first.

- [x] What every slice has to do (`spec.md`).

## Comments

**2027-01-01:** All eight runs match with the reference's clock. The C frontier of `whole-game-p1` is frame 95258. What Musashi runs next there is `Boss19HaloOut` (`$748C`, ticket 20). Every other run is in C to its end.

The ticks that a model miss changes are 4 in `whole-game-p1`, 1 in `every-level` and none in the others, as before. With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each of the seven new traps still matches on `whole-game-p1`, and so do `BossHitFlash` and `PlaySfx`, which return something now.

**`$71B4` is in the Amiga version after all.** It's `TaskBoss19Spark` at `$675E`, with the same instructions in the same order. So no routine of this ticket is new, and the counts in `spec.md` and `routines.md` have it with the same ones.

**A spark's priority is what `PlaySfx` leaves in `D0`.** The original calls `ObjectAlloc` at `$719E` without setting one. It's 127, the sound's own, or 0 if the sound gets no channel. That can happen, because a note of the music that's longer than 50 ticks counts its channel's priority down to below 0, which is the highest. So `PlaySfx` and `BossHitFlash` return it. The spark sets its own priority in its first tick, so all it changes is what's drawn first in that one.

**Five routines are still the original's.** `TaskBoss19C` lets out its halo and its hands (`$748C`, `$74E4` and `$75D0`), and its state 11 calls `Boss19CTouch` (`$768C`) and `Boss19CHit` (`$7438`). All of them are ticket 20's.

**`test_the_last_boss_changes` and `test_TaskBoss19Fall` are new.** The first one has both forms, the spark and the parts, and the second one the fall on its own. Together they get to every line that's new, also the nine instructions that never ran, but for the way out of `Boss19Beaten` that `--original` takes. `test_the_sounds` compares what `PlaySfx` returns, too.

**The forms share most of what they do.** `boss19_form_starts` and `boss19_form_comes` are how the second and the third one start and get to their place, and `boss19_changes` and `boss19_runs` also do the first one. The fourth one should fit them as well. `boss_rod_check` can let out a spark.
