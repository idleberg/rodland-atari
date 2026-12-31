# 02: The frontier and frame 1

Status: done

**What to build:** `parity` reports the C frontier, and frame 1 is in C. The routines are the rows with this ticket's number in `routines.md`.

- **The frontier first**, because every later slice is checked with it. It's the last frame before Musashi first runs an instruction of the game. `DiskIo` is a trap already, so it doesn't count.
- **`MainInit`** and what it calls: memory, the free lists, the queues, the screens, the sound chip. From here on, the port starts in C and not on Musashi.
- **The interrupts are new:** `VblHandler` with `VblFrame`, `VblPalette` and `InstallVblHandler`, and `KeyboardInt` with the four routines after it, which take the keyboard controller's bytes apart. The VBL handler can come again while it runs (ADR 0008), and in C it has to do the same.
- **`ReadJoysticks`** also lets the cursor keys and Shift be player 2's joystick, so the key map is one of its inputs.
- `HardwareInit` and `VarsClear` never ran in any game. They need a differential test, or a reason why they're dead.

**N:** frame 1 of every run.

**Blocked by:** None.

- [x] What every slice has to do (`spec.md`).
- [x] `mise run parity` ends each run with its C frontier, and with the first routine that Musashi ran after it.
- [x] A routine turned back with `--original` moves the frontier to the frame before it first runs.

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier is frame 1 in each. After it, Musashi runs `TaskMusic` (`$FD0A`), which is ticket 03's. The port starts in C, at `MainInit`. The ticks that a model miss changes are as before: 2 in `whole-game-p1`, 1 in `every-level`, and none in the others.

With `--no-sync`, `attract` and `one-player` have the reference's ticks in every frame. The others part here:

| Run | First frame without the reference's ticks | Before this ticket |
|---|---|---|
| `two-player` | 3,586 | 3,392 |
| `two-players` | 2,428 | 2,428 |
| `extra` | 706 | 706 |
| `attract-loop` | 3,795 | 3,795 |
| `every-level` | 3,076 | 3,076 |
| `whole-game-p1` | 3,141 | 3,141 |

With `--original`, each routine of this ticket that has a trap moves the frontier to frame 0 and still matches, checked on `attract` and `one-player`. The test `parity_frontier` does that with `MemMerge`.

**Five routines and a block aren't in C, because nothing can run them** once the port is at its entry point, `MainInit`:

- `HardwareInit` (`$59AA`) and `VarsClear` (`$55D6`) are only called at `$45C6` and `$45CA`. That's `Start`, which runs before the disk's loader gets to the entry point.
- `$59EC`, right after `HardwareInit`, `SpawnTaskMainRetry` (`$5C42`) and `SpawnTaskFrameRetry` (`$5C8A`) have no call, jump or table that leads to them.
- The block at `$5D10`, where `SpawnTask` goes without memory, and with it the second try in `SpawnTaskVblRetry`. `AllocMemWait` only returns when it has some.

Three things that a later slice can run into:

- **A loop that waits for the VBL's tasks charges each instruction by itself** (ADR 0008). `BlitQueueWait` had one charge for the compare and its branch. All the short runs matched, and `every-level` and `whole-game-p1` parted at frames 17,972 and 29,132. So a slice needs the long runs before it's done.
- **The keyboard's interrupt can come in a load**, and so can several VBLs. What C left in the registers before the load counts again after it (ADR 0005).
- **`mise run symbols-export` writes what the Ghidra project has.** If that's older than `re/symbols.txt`, names are lost. `mise run import` first makes it again from the file.
