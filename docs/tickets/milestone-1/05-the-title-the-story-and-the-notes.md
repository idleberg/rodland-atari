# 05: The title, the story and the notes

Status: done

**What to build:** The title and the pictures that tell the story, and the music that plays there. The routines are the rows with this ticket's number in `routines.md`.

- **The palette splits are new:** `PaletteSplitsSet` and `TimerBInt`, in place of the Amiga's copper. Timer B's interrupt comes at a line of the picture, in the middle of whatever is running, so no block may be longer than a line without a second charge (ADR 0008). The `SHOT`s at 800 and 2700 of `attract` have splits in them.
- **The notes are new:** the `Channel` routines, for a sound chip with three voices. The commands of the tunes, `$101C2` to `$1021C`, are the same.
- 25 of the 59 routines have only one to three instructions.

**N:** frame 854 of `one-player`, `two-player` and `every-level`, and 1519 of `attract-loop`.

**Blocked by:** 04 (Loading).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier is where `spec.md`'s table has it: frame 854 in `one-player`, `two-player` and `every-level`, 1519 in `attract` and `attract-loop`, 928 in `whole-game-p1`, and 776 in `extra`. In `two-players` it's 783. After it, Musashi runs `HiScoreShow` (`$DAD8`), or `LevelPlay` (`$52FE`) in `extra`. Both are ticket 06's. The ticks that a model miss changes are as before: 2 in `whole-game-p1`, 1 in `every-level`, and none in the others.

With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each routine of this ticket that has a trap still matches on `attract` and `one-player`. Neither run gets to `TextErase` (`$C63A`) or `FlashSpawn` (`$C736`), so for those two it's their test that counts.

**One routine has no translation of its own:** `$C5B8` is a single `rts`, which bosses call at `$78D2`, `$7D3C` and `$7E12`. The slice that translates those only has to charge it.

**`$E6B6` is ticket 06's, and it's in C already.** `PictureShow` ends with it.

**What no run reaches has a test** (`tests/test_game.c`): the tunes' commands that no song has, a track with more loops than there's room for, and a wait that a key cuts short (`AttractAbortCheck`). In `test_the_games`, `RunDemo` and `PlayGame` run with stand-ins for what's still the original's, such as `LevelPlay`. They're written over the original's code, so they're gone once those routines are in C.

Four things that a later slice can run into:

- **What a VBL's task or a key looks at has to be written at the end of a charge, too**, and not only read there (ADR 0008). `DemoMode`, `JoinBlocked`, `AbortOnFire` and `ColorCycleCount` are like that, and `AttractAbort`, which a key sets.
- **`A3` and `A4` count from the first wait on**, also when they only have a parameter. `PictureBlit` waits for the blits before it does anything, with the picture's address in `A3`. So it sets `A3` first.
- **`TimerBInt` writes each colour in a charge of its own.** The end of a line can come between two of them, and then they're a line apart.
- **`src/sched.c` is only the scheduler**, because `test_sched` builds it without the rest of the game. The waits that a player can cut short are in `src/flow.c`, though the Amiga port has them in its `sched.c`.
