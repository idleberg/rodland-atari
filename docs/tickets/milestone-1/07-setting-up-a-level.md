# 07: Setting up a level

Status: done

**What to build:** A level from its data to the picture: the map, floors, ladders, flowers, lifts, and the enemies. The routines are the rows with this ticket's number in `routines.md`.

- **New:** `TileCopy` and `TileBlit`. The rest of the map's drawing is the Amiga's.
- `RandomNext` has to be right to the bit, because every enemy asks it.
- Lifts, bobbers and pairs of cells aren't in every level. `every-level` has all of them.
- **`test_the_games` has an `rts` over what sets up a level**, from `LevelFloors` to `MapDraw`. Once those routines are in C, the test runs the real ones. Then there are enemies, and `TaskLevelEnd` doesn't end a level by itself any more.

**N:** frame 1970 of `every-level`, 2198 of `two-player`, 2206 of `one-player` and 2235 of `attract-loop`.

**Blocked by:** 06 (The high scores and the first objects).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier is where `spec.md`'s table has it: frame 1970 in `every-level`, 2235 in `attract` and `attract-loop`, 2206 in `one-player`, 2198 in `two-player`, 1342 in `extra` and 2290 in `whole-game-p1`. In `two-players` it's 1707. After it, Musashi runs `ObjectStepUntil` (`$5F04`, ticket 10) in the two attract runs, and `TaskEnemy` (`$8D2A`, ticket 08) in the others. The ticks that a model miss changes are as before: 2 in `whole-game-p1`, 1 in `every-level`, and none in the others.

With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each routine of this ticket that has a trap still matches on `attract` and `one-player`.

**What no run reaches has a test** (`tests/test_game.c`): an object with a parent, siblings or children that ends, in `test_ObjectExit`, and a track with a loop's end but no loop, in `test_the_music`. `$69B8`, the way out of `MapPackLoad` for a load that fails, has none and isn't in C, because `DiskReadRetry` never comes back from one.

**`test_the_levels` sets up all 40 levels**, one routine after the other, and compares each step. So lifts, bobbers and pairs of cells are all in it.

**`test_the_games` runs the real setup of a level.** It sets `EnemiesLeft` to 0 on each turn, so `TaskLevelEnd` still ends each level by itself.

**Still the original's:** `CellPairEnd` (`$67E2`, ticket 14), which `LevelCellPairs` calls, and the tasks `TaskLift` (12) and `TaskBobber` (15).
