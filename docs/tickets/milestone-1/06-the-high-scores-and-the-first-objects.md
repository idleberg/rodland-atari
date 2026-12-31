# 06: The high scores and the first objects

Status: ready-for-agent

**What to build:** The screen with the high scores, the screen that shows while a level loads, and the objects that move on them. The routines are the rows with this ticket's number in `routines.md`.

- **Objects:** spawning, stepping, animating and drawing them. Everything that moves in a level uses these, so they're worth more tests than their size says.
- **`$CBA2` and `LinesCopy`** are new: they copy the picture, line by line. The scroll between levels uses them too (ticket 12).
- **`SpriteDraw`** is new. It picks one of three routines by the sprite's width. `SpriteDraw32` is in C already, and the other two stay on Musashi until 08 and 10.
- One of the figures on the high scores' screen falls when Space is pressed (`$DFEC`, ticket 16).
- `$E6B6` is in C already (ticket 05).
- **`test_the_games` has a stand-in for `LevelPlay`**, written over the original's code. Once `LevelPlay` is in C, the test runs the real one, so it needs another way to end a level.

**N:** frame 1703 of `every-level`, 1738 of `attract-loop`, 1945 of `one-player` and 1946 of `two-player`.

**Blocked by:** 05 (The title, the story and the notes).

- [ ] What every slice has to do (`spec.md`).
