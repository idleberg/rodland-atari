# 09: Enemies that walk

Status: done

**What to build:** The enemies' walking, waiting, turning and falling, and what they do when a player is near. The routines are the rows with this ticket's number in `routines.md`.

- It has the most blocks of all slices, 417, but 798 of its 844 instructions are the Amiga's. If it's too much for one session, `EnemyThink` and the ways to move can go first, and what hits an enemy after them.
- `EnemyTurn` and `EnemyTargetY` are near.
- **`LadderNear` (`$9692`) can look at what's left in `D2`.** An enemy of bank 3 or 11 at X 8 or 9 looks 16 pixels to its left (`$9D36`). That's outside the level, so `btst` reads the upper half of `D2`, and that decides whether the enemy may go left. The Amiga port has `LeftD2Hi` for it. `test_an_enemy` leaves these two banks out until then (ticket 08).

**N:** frame 2200 of `every-level`, and 2742 of `one-player` and `two-player`. `attract-loop` stays at 2235.

**Blocked by:** 08 (The players and a level's first frames).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier is where `spec.md`'s table has it: frame 2200 in `every-level`, 2742 in `one-player` and `two-player`, 2235 in `attract` and `attract-loop`, 1394 in `extra` and 2388 in `whole-game-p1`. In `two-players` it's 1749. After it, Musashi runs `PlayerRod` (`$B4E8`, ticket 10) in `every-level`, `CellPairHere` (`$B3B8`, 10) in `one-player`, `two-player` and `two-players`, `ObjectStepUntil` (`$5F04`, 10) in the two attract runs, `PlayerLadderBuild` (`$B6B8`, 10) in `extra`, and `$C97E`, a part of `QuitGame`, in `whole-game-p1`. The ticks that a model miss changes are as before: 2 in `whole-game-p1`, 1 in `every-level`, and none in the others.

With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each routine of this ticket that has a trap still matches on `attract` and `one-player`.

**What's left in `D2` doesn't decide anything**, though this ticket said so. The enemy only looks to the left of the level if there's floor in the first column, and that one counts as well, so it may always go. Only the time is different, by 8 cycles (ADR 0005). C has 0 there, without a `LeftD2Hi`, and `test_an_enemy` has all the banks now.

**`test_EnemyThink` is new**, because the enemies in `test_an_enemy` seldom meet anything. It has a new enemy in each tick, with players, rods, lifts, beams and a shot close to it. With it and `test_a_boss`, the tests get to every line of `src/enemy.c`.

**An enemy that bank 2 has let out calls `EnemyThink` from the original** (`$A154`, ticket 13), so there's a return address on the stack that isn't there in C. `EnemyThinkOn` goes by that. `whole-game-p1` found it, at frame 68,753, and no test did.

**From ticket 11, `ObjectSpawnChild` (`$5E4A`) and `LiftBelow` (`$9F0C` and `$9F20`) are in C too**, because what hits an enemy and how it follows a lift need them.

**Still the original's:** the enemy's states 4 to 8, which are `EnemyCaught` and `EnemySmashed` (ticket 11), `ObjectExpire` (10), `EnemyFaceRandom` (12), and `EnemyThink`'s part for the four bosses (13 to 16).
