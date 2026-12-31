# 04: Loading

Status: done

**What to build:** The banks of graphics, from the disk to frames that can be drawn. The routines are the rows with this ticket's number in `routines.md`.

- **`Unpack`** is the same as the Amiga's, in 7 parts. `src/disk.c` unpacks the same format, but this one needs the original's charges and has to leave the same memory at each VBL, so it can't be that one.
- **New:** `FrameInterleave` and `MirrorPlane` turn the Amiga's planes into the Atari's, and the frames that look the other way are made from them.
- `DiskIo` stays a trap. The routines that call it, such as `DiskReadRetry` and `DiskMotorOff`, are in C.
- `HiScoreLoad` reads the high scores' sector.

**N:** frame 704 of every run.

**Blocked by:** 03 (The HUD, text and the music's beat).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier is frame 704 in seven of them. After it, Musashi runs `AttractTitle` (`$E560`), which is ticket 05's. In `extra` it's 81, as in `spec.md`'s table, because a player joins during the first loads and `PlayerGame` runs from frame 82 on. That's ticket 05's too. The ticks that a model miss changes are as before: 2 in `whole-game-p1`, 1 in `every-level`, and none in the others.

With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each routine of this ticket that a run gets to and that has a trap still matches on `attract` and `one-player`, and moves the frontier to before frame 704.

**Only one piece has no translation:** the end of `BankLoad` (`$C09A` to `$C0A8`), for a read that has failed. `DiskReadRetry` only returns after one that hasn't. Two more paths are in C, but no test gets there, because `DiskIo` never fails in the hybrid: `HiScoreLoad`'s way around a failed read, and `DiskReadRetry`'s second try. They're for ticket 21 to decide.

**What no run reaches has a test** (`tests/test_game.c`): too little memory for a bank, Del before the high scores are loaded, a player who is there before `Attract` starts, and the music's commands `$93` and `$94`. `test_the_packs` also unpacks every pack on the disk image but the main program. Some come out 2 bytes longer than `PackTable` says, in the original as well.

**The high scores are in C from the disk, but not back to it.** After Del, `HiScoreInit` calls the original's `HiScoreSave` (ticket 16).

Two changes in the hybrid, which a later slice can run into:

- **A charge of 0 cycles is C's too** (ADR 0008). `Unpack` has one at `$FB2C`. The hybrid took 0 for the original's, and didn't find VBLs and bytes from the keyboard controller there.
- **C keeps its `A6` when a VBL comes in it** (ADR 0005). The original's `Unpack` has something else in it, and that stayed in C.
