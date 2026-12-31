# 03: The HUD, text and the music's beat

Status: done

**What to build:** The tasks that run from the start on: `TaskRender`, `TaskHud`, `TaskPlayer`, `TaskMusic` and the two that sort the lists and swap the screens. The routines are the rows with this ticket's number in `routines.md`.

- **New:** `BlitQueueRun` and `BlockCopy`, which do with the CPU what the Amiga's blitter does. The queue itself is near to the Amiga's. `BigGlyph` and `$D8EC` draw the letters of `PrintString`.
- `TaskMusic` and the routines that read a tune are near. What they do to the sound chip is new, and only `ChannelToneOn` and `ChannelNoiseOff` of that are in this slice.
- The HUD's routines hold the VBL back while they work, as `HudDrawScore` does (ticket 08 of `bootstrap`).

**N:** frame 7 of every run.

**Blocked by:** 02 (The frontier and frame 1).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier is frame 7 in each. After it, Musashi runs `BankRef` (`$BF38`), which is ticket 04's. The ticks that a model miss changes are as before: 2 in `whole-game-p1`, 1 in `every-level`, and none in the others.

With `--no-sync`, every run parts where it did before: `attract` and `one-player` never, `extra` at 706, `two-players` at 2,428, `every-level` at 3,076, `whole-game-p1` at 3,141, `two-player` at 3,586 and `attract-loop` at 3,795.

With `--original`, each routine of this ticket that has a trap still matches on `attract` and `one-player`, and moves the frontier to before frame 7. `HudGlyph` is the exception, because its own entry is only reached after frame 7. The code that it shares with `BigGlyph` runs in frame 6.

**Three routines have no translation of their own:**

- `ChannelToneOn` (`$F220`) and `ChannelNoiseOff` (`$F262`) have no call, jump or table that leads to them.
- `UnusedInt` (`$C898`) is one `rte`. It's also the end of `VblHandler` when that comes again while it runs, and there it's in C already. No interrupt gets to it by itself, because Timer B's vector is set before Timer B is on.

**`A3` and `A4` are Musashi's own registers in C now** (ADR 0005). C sets them with `cpu_set_a3` and `cpu_set_a4`, and `LeftA3` and `LeftA4` are gone. `PlayersInit` of ticket 02 didn't set them, and does now.

**A byte from the keyboard controller now comes at the reference's instruction in C too**, and not when the clock gets to its time. `TaskPlayer` reads the joystick in C, so the order counts. Two more changes in the hybrid belong to that:

- The reference's stack has to be the one that C runs on. Several tasks are in C now, and the same instruction can come in more than one of them.
- When a task ends, `FreeMemOnNext` runs on the next task's stack, which can be the original's. That stack counts as C's meanwhile. Without that, 39 bytes in four runs weren't found where the reference has them.

Three things that a later slice can run into:

- **What the keyboard's handler writes has to be read at the end of a charge** (ADR 0008). `PlayerReadInput` had one charge for the read and the test after it. All the short runs matched, and `every-level` and `whole-game-p1` parted at frames 15,879 and 8,647. `ReadJoysticks` and `VblKeyCommands` still read in the middle of a charge. They run in the VBL handler, where the joystick's reply never comes in any run. Only a key at that very moment could tell.
- **A routine's code isn't always in one piece.** `BlockCopy` jumps to loops that are before its entry (`$D710`). Without them in the table, hundreds of the keyboard's bytes came at the wrong place in `whole-game-p1`. A charge for a block that's missing there now stops the program.
- **After a branch that isn't taken, the last instruction of a block is right at the end of its charge.** A VBL there wasn't found, once in `whole-game-p1`, at `$5D50`.
