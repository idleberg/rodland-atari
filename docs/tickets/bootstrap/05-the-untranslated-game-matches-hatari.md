# 05: The untranslated game matches Hatari with no input

Status: ready-for-agent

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

- [ ] Parity passes from frame 1 on a run without input that's long enough for the game to show everything it has and start over.
- [ ] A byte changed on purpose in the port's memory makes parity fail on the next settled frame, with the right name.
- [ ] The number of settled frames is reported, and there's no long stretch without one.
- [ ] `mise run test` runs parity on one short run, and skips it without the disk image or the reference.
