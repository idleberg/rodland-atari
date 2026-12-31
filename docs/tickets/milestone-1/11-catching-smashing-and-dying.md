# 11: Catching, smashing and dying

Status: done

**What to build:** An enemy caught and smashed, what it leaves, and a player who dies. The routines are the rows with this ticket's number in `routines.md`.

- All but the sound effects at `$F2A4` to `$F356` is the Amiga's.
- `BonusOut` and `BonusTaken` are what every bonus uses. Of the bonuses, only `TaskBonusBlast` is in this slice.
- `ObjectSpawnChild` (`$5E4A`) and `LiftBelow` (`$9F0C` and `$9F20`) are in C already (ticket 09), and so is `ObjectRewatch` (`$5B8E`, ticket 10).
- With `EnemyCaught` and `EnemySmashed` in C, `EnemyThinkOn` in `src/traps.c` can go, and so can `EnemyTouch`'s trap. It's only there because `EnemySmashed` calls it.
- `BonusTaken` goes on into the EXTRA letters (`$AF3E`), which stay on Musashi until 18.

**N:** frame 3210 of `one-player`, 3451 of `two-player` and 3535 of `every-level`. `attract-loop` stays at 3691.

**Blocked by:** 10 (The rod and ladders).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier is where `spec.md`'s table has it: frame 3535 in `every-level`, 3210 in `one-player`, 3451 in `two-player`, 3691 in `attract-loop`, 1436 in `extra` and 2552 in `whole-game-p1`. In `two-players` it's 1794, and `attract` gets to its end in C. What Musashi runs next is all ticket 12's: `TaskSfxBonusTaken` (`$F380`) in `extra`, `two-players` and `whole-game-p1`, `TaskBonusBeam` (`$A87E`) in `one-player`, `EnemyFaceRandom` (`$9F5E`) in `two-player`, `MapPackUnref` (`$6A0E`) in `every-level` and `TaskLift` (`$A6AE`) in `attract-loop`.

The ticks that a model miss changes are 4 in `whole-game-p1`, 1 in `every-level` and none in the others, as before. With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each routine of this ticket that has a trap still matches on `attract`, `one-player` and `two-player`.

**`test_a_bonus` is new.** Bonuses fall to a floor there, and players take them or don't, with room in `Beams` or without. Some are the original's, which call `BonusOut` from there. It also has points that `TaskScorePopup` has no frame for. `test_EnemyThink` has more of states 4 to 8, with each bank's timer close to what it waits for, because no run has all of those. Four of the tests have more programs now, and those are only compared with everything left to the original. Without them, it was luck which of the rarer paths they got to. With these, the tests get to every line that's new.

**`PlayerTerrain` gets 0 in the upper half of `D3` after `PlayerDie`**, because only the time and a move that isn't drawn depend on that (ADR 0005). The test's tasks leave 0 there now, as in `D7`. So `test_the_player_object` can have players who die and get out of the level, which the one from ticket 08 couldn't.

**`PlayerLevelOver` (`$B486`) has no row in `routines.md`**, but ticket 10 left it to this one, and it's in C.

**From ticket 15, `EnemyClampX` (`$9F9A`) is in C too**, because `EnemyCharge` needs it for bank 11, and so are `$A860` and `BlastStep` (`$A86A`) from ticket 17, which are `TaskBonusBlast`'s own.

**Still the original's:** what `EnemyAttack` lets out (`TaskThrow` and `$A204` in ticket 12, `TaskEnemyLetOut` in 13, and `TaskShotUp`, `TaskBoomerang` and `$A1A0` in 15), and every bonus but the blast. The letters of EXTRA (`$AF3E`) are ticket 18's, and `EnemyCaught` spawns those while the time to the hurry isn't counted.
