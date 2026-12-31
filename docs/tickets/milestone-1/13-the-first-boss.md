# 13: The first boss

Status: done

**What to build:** The boss stage after the 10th level: `TaskBoss16`, its minions, and the fireworks when it's cleared. The routines are the rows with this ticket's number in `routines.md`.

- A boss stage has a second screen (`BossScreenAlloc` and `BossScreenFree`). The `SHOT` at 10000 of `every-level` has it.
- `every-level` skips the boss with the cheat. `whole-game-p1` has it beaten by hand, from frame 18051 on, but its frontier is in the EXTRA bonus until 18 is done. Parity still compares every frame of it.

**N:** frame 15309 of `every-level`. `attract-loop` stays at its end (18300).

**Blocked by:** 12 (The next level, lifts and throws).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier of `every-level` is frame 15309. What Musashi runs next there is `TaskSfxBounce` (`$F478`, ticket 14). The other frontiers are where they were, and `attract-loop` still gets to its end.

The ticks that a model miss changes are 4 in `whole-game-p1`, 1 in `every-level` and none in the others, as before. With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each routine and task of this ticket that has a trap of its own still matches on `every-level`. `TaskFlash` and `BossHitFlash` do on `whole-game-p1`, the only run that has them, and `TaskBoss16` and `TaskBossMinion` do on both.

**`FloorNear` also depends on `D2` for the minions of the later bosses.** They land outside of the level, and then how long `EnemyFall` takes depends on what's left there. They fall either way. ADR 0005 said that only `EnemyChooseDir` gets there. It has both now.

**`ObjectVanish` and `ObjectReappear` hang if the object is over in a catch-up tick**, in the original as well. `ObjectStep` returns at once then, and both call it again until `FrameSkip` is off, which only the next tick could do. No run gets there, and C has it the same way. The tests keep out of it.

**`test_the_first_boss` is new.** It has the boss and the minions of all four banks that they come in, in states that change all the time. `test_the_objects` has objects that vanish and come back, `test_an_enemy` has some that another one lets out, and `test_the_games` runs `BossClear` with its fireworks in C, for one player or two. Together they get to every line that's new. `ExtraBonus` still just counts there.

**Two older tests failed with some seeds**, and the new random numbers got to them. `test_the_objects` never counted `FrameCount` up, so `TaskRender` only ran once and the blit queues ran over. In `test_the_player_object`, a player above the level came before the task that clears `D7`, and `$B748` looks at that (ADR 0005). This one also fails without this ticket's code. Both are fixed in the tests.

**In C early:** `BossHitFlash` (`$8104`, ticket 15), which `TaskBoss16` calls.
