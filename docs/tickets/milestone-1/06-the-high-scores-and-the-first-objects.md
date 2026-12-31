# 06: The high scores and the first objects

Status: done

**What to build:** The screen with the high scores, the screen that shows while a level loads, and the objects that move on them. The routines are the rows with this ticket's number in `routines.md`.

- **Objects:** spawning, stepping, animating and drawing them. Everything that moves in a level uses these, so they're worth more tests than their size says.
- **`$CBA2` and `LinesCopy`** are new: they copy the picture, line by line. The scroll between levels uses them too (ticket 12).
- **`SpriteDraw`** is new. It picks one of three routines by the sprite's width. `SpriteDraw32` is in C already, and the other two stay on Musashi until 08 and 10.
- One of the figures on the high scores' screen falls when Space is pressed (`$DFEC`, ticket 16).
- `$E6B6` is in C already (ticket 05).
- **`test_the_games` has a stand-in for `LevelPlay`**, written over the original's code. Once `LevelPlay` is in C, the test runs the real one, so it needs another way to end a level.

**N:** frame 1703 of `every-level`, 1738 of `attract-loop`, 1945 of `one-player` and 1946 of `two-player`.

**Blocked by:** 05 (The title, the story and the notes).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier is where `spec.md`'s table has it: frame 1703 in `every-level`, 1738 in `attract` and `attract-loop`, 1945 in `one-player`, 1946 in `two-player`, 1084 in `extra` and 2030 in `whole-game-p1`. In `two-players` it's 1451. After it, Musashi runs `PlayAreaRestore` (`$CBD4`) in the two attract runs, and `MapPackLoadPending` (`$6A24`) in the others. Both are ticket 07's. The ticks that a model miss changes are as before: 2 in `whole-game-p1`, 1 in `every-level`, and none in the others.

With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each routine of this ticket that has a trap still matches on `attract` and `one-player`.

**What no run reaches has a test** (`tests/test_game.c`): Space on the high scores' screen, in `test_the_high_scores`. `$5E10`, `$5E3C` and `$5EBC` have none, and aren't in C. They're for an object that there's no memory for, and `AllocMemWait` never comes back without any.

**`test_the_games` runs the real `LevelPlay`.** An `rts` is written over what puts things into a level (ticket 07), so there are no enemies, and `TaskLevelEnd` ends each level by itself.

**In `every-level`, one byte from the keyboard controller isn't found where the reference has it**, at frame 31,486. `PlayerSmash` calls `$B748` with what the last task left in `D7`, and that's different after an `ObjectStep` in C. It only changes how long `$B748` takes (ADR 0005).
