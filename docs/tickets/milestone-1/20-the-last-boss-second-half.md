# 20: The last boss, second half

Status: done

**What to build:** The last boss from its hands on, `$7438` to `$7A5A`: the halo, the hands and their shots, `TaskBoss19D` with its mouth and eyes, the drops and the fireballs. The routines are the rows with this ticket's number in `routines.md`.

- Only `whole-game-p1` gets to it, from frame 95259 on. Six instructions never ran. All of it is the Amiga's.

**N:** the end of `whole-game-p1` (105364).

**Blocked by:** 19 (The last boss, first half).

- [x] What every slice has to do (`spec.md`).

## Comments

**2027-01-01:** All eight runs match with the reference's clock, and every one of them is in C to its end. `whole-game-p1` was the last, with frame 105364. So Musashi runs nothing of the game in any run any more, but for what ticket 22 has (`DiskIo`).

The ticks that a model miss changes are 4 in `whole-game-p1`, 1 in `every-level` and none in the others, as before. With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each of the eight new traps still matches on `whole-game-p1`.

**`test_the_last_boss_changes` has the fourth form, too**, with what goes with the third and the fourth one and what that shoots. It gets to every line and every branch that's new, also the six instructions that never ran.

**Eyes can wait for ever, in the original as well.** `ObjectVanish` waits for a tick that isn't a catch-up one, and the `ObjectStep` of an object whose time is over doesn't yield. So if the eyes' time is over while they still wait for the change, and they go on in a catch-up tick, that tick never ends. The VBLs in it clear no `FrameSkip`, so only the music goes on. That's read from the code: no run has had it. The test has no catch-up ticks where it could happen.

**Two copies of `Boss19Drift` are dead**, at `$765A` and `$791A`. They're in ticket 21, and aren't translated.

**What the forms share:** `boss19_part_starts` and `boss19_part_goes` are what the halo, the hands, the mouth and the eyes start with and do in each tick. `boss_rod_check` has an enum in place of its two flags, because a hit on the last two forms sets `BossPartHit` before it counts, and not after.
