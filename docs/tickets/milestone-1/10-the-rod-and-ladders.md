# 10: The rod and ladders

Status: done

**What to build:** The rod, the ladders that a player makes, and the widest sprites. The routines are the rows with this ticket's number in `routines.md`.

- **`SpriteDrawWide`** is new and most of what's new here, with the loop at `$CF68`. The runs draw few of them before the first boss.
- **`PlayerSmash` writes through the `A4` that the last task left** (`spec.md`). C gets it with `cpu_reg(A4)`, and what leaves it has to set it with `cpu_set_a4`. The Amiga port has that too, and its `src/core.h` says who sets it.
- The first sound effects start here: `PlaySfx`, `SfxCheck` and `SfxEnd`, and the noise.

**N:** frame 2706 of `every-level`, 2875 of `one-player`, 2931 of `two-player` and 3691 of `attract-loop`.

**Blocked by:** 09 (Enemies that walk).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier is where `spec.md`'s table has it, or later: frame 2706 in `every-level`, 3121 in `one-player`, 2938 in `two-player`, 3691 in `attract-loop`, 1435 in `extra` and 2388 in `whole-game-p1`. In `two-players` it's 1793, and `attract` gets to its end in C. After it, Musashi runs `$99D6`, which is `TaskCaughtGlow` (ticket 11), in `one-player` and `two-player`, `ScorePopup` (`$B0E0`, 11) in `extra` and `two-players`, `TaskLift` (`$A6AE`, 12) in `attract-loop`, and `$C97E`, a part of `QuitGame`, in `every-level` and `whole-game-p1`.

**The ticks that a model miss changes are 4 in `whole-game-p1` now**, and 1 in `every-level` and none in the others, as before. The two new ones, at frames 95,610 and 97,995, aren't wrong charges. The VBL before each of them is in a row of `SpriteDrawWide`, and parity takes it for up to 160 cycles earlier in there than it is (`into_block` in `src/hybrid.c`). The next frame is as much too long. ADR 0008 has the new number.

With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each routine of this ticket that has a trap still matches on `attract` and `one-player`, and `TaskLadderDown`, which neither of them has, on `extra`.

**`test_SpriteDrawWide` and `test_the_sounds` are new.** The first has any place in the picture and outside of it, with the last word's mask as another sprite left it. The second starts any sound at any time, and takes channels away from the ones that are running. `test_the_player_object` also has lives with only the rod or only ladders now, because with any input it seldom got anything on the rod. With these, the tests get to every line that's new.

**`CellPairHere` has a mistake of the original's.** It looks at the pair's second end first, and changes that one's X if the object is at its height. If the object is at the other end, at the same height, that wrong X is where it goes. C does the same, and `test_the_player_object` has such pairs.

**`PlayerTerrain` gets 0 in `D7` from `PlayerRod`**, because only its time depends on that (ADR 0005). So the test's tasks leave 0 there, too, and `test_the_player_object` has fire only alone or with up or down: with `TaskPlayerObject` on Musashi, `PlayerStep` leaves the input in `D7`.

**From ticket 11, `ObjectRewatch` (`$5B8E`) is in C too**, because a ladder that crumbles needs it.

**Still the original's:** `TaskCarried`, `ScorePopup`, `PlayerDie` and `PlayerLevelOver` (ticket 11), and all sounds but the rod's and the ladder's. `PlaySfx` starts those on Musashi.
