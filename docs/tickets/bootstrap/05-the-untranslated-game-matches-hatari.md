# 05: The untranslated game matches Hatari with no input

Status: done

**What to build:** The hybrid dev build runs the whole original on Musashi, with nothing translated, and passes parity against Hatari for everything the game shows by itself. **Nothing is translated before this and ticket 06 pass**, because every later slice trusts them.

- Copy `src/hybrid.{h,c}`, `src/timing.{h,c}` and `tools/parity.c` from the arcade port, and put the Atari's hardware in place of the arcade board. Traps by address are in place but none is set.
- `parity` replays a log, compares on settled frames, stops at the first difference and names it from `re/symbols.txt`.
- In parity, the trace decides where each VBL and each byte of the joystick reply lands (ADR 0008).

**The hardware the game uses:**

| What | Registers | What it does with it |
| --- | --- | --- |
| Shifter | `$FF8201`, `$FF8203`, `$FF8240`–`$FF825F` | the screen address and the 16 colours |
| Interrupt controller | `$FFFA07`–`$FFFA21` | turns on two interrupts: Timer B and the keyboard controller. Each handler clears its own in-service bit |
| Timer B | `$FFFA1B`, `$FFFA21` | counts lines of the picture, for the palette splits. The handler sets the count for the next one |
| Keyboard controller | `$FFFC00`, `$FFFC02` | keys come as codes. The VBL handler asks for the joysticks with `$16`, and the reply is `$FD`, port 0, port 1 |
| Sound chip | `$FF8800`, `$FF8802` | three voices |
| Floppy controller | `$FF8604`–`$FF860D`, `$FFFA01` | only `DiskIo` uses it |

- Vectors: `$70` VBL, `$118` keyboard controller, `$120` Timer B. The keyboard controller's and Timer B's interrupt the VBL handler, not the other way round.
- No blitter, no STE scrolling and no STE sample sound.
- The VBL handler lowers the interrupt mask while it runs a tick, so the next VBL can interrupt it. That one takes a short path: the palette, the inputs, the frame count and the frame list, but no tick. The next handler that isn't inside another one runs the missed ticks.
- The system ROM isn't needed. In a trial of 6,000 frames after the entry point, with a game in them, no instruction of it ran. The only thing the game reads of it is the long at `$0`, through a null pointer (ticket 02). So stop on any instruction there, and drop writes past the end of memory.

**A load** goes through a trap on `DiskIo` (`$F518`) that copies the sectors from the disk image, so there's no floppy controller to model. How many frames it takes comes from the trace in parity. Outside parity, use a fixed rate, and write down where it comes from.

**The parity mask** starts with the dead stack below each stack pointer, and the buffer that `DiskIo` works in. Add to it only what's understood, with the reason written here. The Amiga port's ADRs 0010, 0011 and 0015 say what an ended task's stack and a freed disk buffer can do.

**Blocked by:** 04 (Hatari reference runs).

- [x] Parity passes from frame 1 on a run without input that's long enough for the game to show everything it has and start over.
- [x] A byte changed on purpose in the port's memory makes parity fail on the next settled frame, with the right name.
- [x] The number of settled frames is reported, and there's no long stretch without one.
- [x] `mise run test` runs parity on one short run, and skips it without the disk image or the reference.

## Comments

**2026-12-30, implementation:** Parity passes on all three runs, from frame 1 to the end. The third is ticket 04's one-player game, which belongs to ticket 06 but already matches.

| Run | Frames | Settled | Longest stretch without one |
| --- | --- | --- | --- |
| `attract-loop`, no input | 18,300 | 13,434 | 77, up to frame 1,523 |
| `attract`, no input | 3,000 | 2,336 | 77, up to frame 1,523 |
| `one-player` | 3,000 | 2,228 | 66, up to frame 706 |

- The attract mode starts over at frame 14,794, so `attract-loop` goes on through the first demo's second showing. Parity on it takes about 23 seconds.
- Every VBL, byte from the keyboard controller and end of a load was found where the trace has it. `parity` counts the ones that aren't.
- `parity --poke 125 31C4` changes a byte on a frame that isn't settled, and the report is `frame 135: $0031C4, BonusPaths+$0 differs`. `mise run test` checks that, and parity on `attract`. It skips both without the disk image or the reference.
- `parity` also fails when the reference ends before the log does, or when no frame in it was settled.

**The parity mask**, and why each part is in it:

- **What's below each task's stack pointer**, and below `MainLoop`'s. Nothing reads it again. During a load that includes all that `DiskIo` has on the stack, because the port doesn't run it.
- **What ended tasks left on their stacks**, as in the Amiga port's ADR 0011. An interrupt pushes the registers of that moment there, and later the block is used for something else that doesn't clear it. Each byte is masked only while the port still has the value from when the task ended.
- **`$13842`–`$13859`**, the registers that `TimerBInt` saves. The trace doesn't have Timer B, so it lands where the port's clock has it.
- **`$13882`–`$13891`**, the same for `KeyboardInt`. The trace has only its PC and stack pointer, and in a loop, another turn looks the same.
- **During a load only:** the buffer it reads into, `$43E` (set while `DiskIo` works) and `$FA1A` (the track that the head is on).
- **The `A7` that a task has saved, while it runs** (`+$E` in its block). `Yield` writes it again before anything reads it. If the last one was in C, it's a bit higher than the original's. That started with `ScreenClear` in C (milestone 1, ticket 02), because it waits and then returns to the original.
- **With `--original` only:** the `A7` in the heads of the VBL's list and the frame's, which is where the VBL interrupted something. C always calls what's left out, and where the original jumps to it instead, that's 4 bytes lower.

Two things aren't masked but copied from the reference: `$0`–`$7`, because the game reads the system ROM's long there, and D0–A6 at frame 1, which the disk's loader left.

**A frame counts as settled** when its VBL found the original in the scheduler, in the waits, in `MainLoop` or in `DiskIo`. So does one at the `rts` that ends a step of `TaskHud`: it holds the VBL back while it draws, so the VBL often comes right there.

**A load's rate outside parity** is measured from 21 loads in 5,500 frames of the attract mode in Hatari:

- 160,425 cycles a sector: the disk turns 5 times a second and has 10 sectors on a track.
- 6 frames before the first sector, for the head to get there.
- 16,000,000 cycles when bit 15 of D3 is set, for a wait at `$FA14`.
- A motor that has stopped takes about 60 frames more to get to speed. That isn't modelled, so such a load is too short.

On its own clock, the port goes through the whole attract mode too, and starts over at frame 14,383.

For ticket 06:

- **Each instruction is already rounded up to 4 cycles.** Without that, the clock was too far off to find the trace's VBLs.
- **"Not found" isn't a model miss.** `parity` looks for each event around the trace's time, and counts it only if the original never gets to that place. Where the port's own clock would have put it isn't reported yet.
- A VBL is matched by all the registers and by what's live on the tasks' stacks, because a PC and a stack pointer are the same on every turn of a loop.
- The game waits until the keyboard controller can take a byte, and the first frames only match with that wait in the port.

The tests pass on macOS and in a Linux container. The new code hasn't been built on Windows yet.
