# 03: Ghidra and symbols

Status: ready-for-agent

**What to build:** The entry image opens in a Ghidra project with most of the game already named, and names round-trip to `re/symbols.txt`. A `dis` tool disassembles a range from the command line.

- Copy the arcade port's `SymbolsImport.java`, `SymbolsExport.java`, `tools/dis.c` and the `import`, `symbols-export`, `ghidra` and `reva` tasks. The language is `68000:BE:32:default`. Take the check for a failed script from the Spectrum port's tasks: Ghidra exits with 0 even then.
- `dis` needs Musashi's disassembler, so Musashi comes in here, with the arcade port's pin and build steps.
- The hardware registers get names too: the shifter, the interrupt controller, the keyboard controller, the sound chip and the floppy controller.

**Seed `re/symbols.txt` from the Amiga port's.** Most of the game is the same code at other addresses. A comparison on 2026-12-29 went through the Amiga port's 259 named routines:

| | Routines | What it means |
| --- | --- | --- |
| Same | 160 | the same instructions, only addresses and offsets differ |
| Near | 32 | 70% or more of it is there |
| Part | 24 | 25% to 69% |
| Missing | 43 | nearly all hardware code: display, blitter, sound channels, disk |

- It disassembled both programs, blanked every number in the operands, and looked for runs of 5 instructions that are in both. Do it again with a small C tool or by hand in Ghidra, and don't keep the tool unless it's needed again.
- Same and near routines get the Amiga port's name. A part gets it only if a look at the code confirms it.
- Variables follow from the matched code: where both versions use a variable in the same instruction, it's the same variable. The offsets from `A6` differ.

**Known so far:**

| Address | What it is |
| --- | --- |
| `$45C6` | `Start`, then the disk's check from `$45D4` |
| `$4EB4` | `MainInit`, the entry point |
| `$4EFE` | `MainLoop`: runs the main list (`$5BAC`, at `$12EAA`) forever |
| `$4F04` | `TaskGameFlow` |
| `$52FE` | `LevelPlay` |
| `$59AA` | turns the interrupts off and sets the vectors |
| `$59FA` | sets up the heap, from `$14426` to `$80000` |
| `$5BB4` | runs the VBL list (`$12FC0`) once: one tick |
| `$5BBC` | runs the frame list (`$130D6`) once. It's the Amiga port's `TaskList3`, which that version sets up but never runs, as far as is known |
| `$5BC4` | switches to the next task in a list |
| `$5C60` `$5C84` `$5CA8` | add a task to the main list, the VBL list and the frame list |
| `$C45A` | the keyboard controller's interrupt, vector `$118` |
| `$C4E8` | reads one byte of the joystick reply from `$FFFC02` |
| `$C56A` | `ReadJoysticks`: merges the keys into the joystick |
| `$C6E8` | turns an Amiga colour into the STE's bit order |
| `$C820` | `VblHandler`, vector `$70` |
| `$C898` | the `rte` that every unused vector has |
| `$C8D4` | `VblKeyCommands` |
| `$CF68` | part of the sprite drawing: masks and shifts, four planes at a time |
| `$EDBC` | writes the palette at the start of a frame, and starts Timer B |
| `$EDF6` | the Timer B handler, vector `$120` |
| `$EF80` | sets up the sound chip |
| `$F518` | `DiskIo` |
| `$FA22` | `Unpack` |
| `$12470` | `Vars`, always in `A6`, `$17B6` bytes |
| `$124CA` | one bit for each key that's down |
| `$124DD` `$13821` | the joysticks in port 1 and port 0, bit 7 is fire. Port 1 is player 1 |
| `$124E0` | the last key's code, a word. `VblKeyCommands` clears it |
| `$1358C` `$135DC` | `Player1`, `Player2` |
| `$1381E` | how many frames a tick takes, 1 in the game |

**Blocked by:** 02 (Disk image to memory).

- [ ] `mise run import` builds the project from scratch with the seeded names.
- [ ] Every routine in the first two rows of the comparison has its name, or a comment below says why not.
- [ ] A rename in Ghidra is in `re/symbols.txt` after `mise run symbols-export`, and survives a fresh import.
- [ ] Import, then export, gives back the same file byte for byte.
