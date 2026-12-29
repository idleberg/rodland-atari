# 03: Ghidra and symbols

Status: done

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

- [x] `mise run import` builds the project from scratch with the seeded names.
- [x] Every routine in the first two rows of the comparison has its name, or a comment below says why not.
- [x] A rename in Ghidra is in `re/symbols.txt` after `mise run symbols-export`, and survives a fresh import.
- [x] Import, then export, gives back the same file byte for byte.

## Comments

**2026-12-29, implementation:** `re/symbols.txt` has 465 names, and import, then export, gives it back byte for byte. A routine and a variable renamed in Ghidra were in the file after the export, and still there after a fresh import and another export. With a wrong line in the file, `import` fails, and without a project `symbols-export` fails and leaves the file alone. `mise run ghidra` and `mise run reva` are copied from the other ports and haven't been run here.

The comparison was done again over the Amiga port's 260 routines, by aligning both programs from start to end instead of looking for runs of 5. That finds more: 177 same, 36 near, 16 part and 31 missing. All 213 same and near routines have their name.

How the names were given:

- The same code has the Amiga port's name. So does new code that's called from the same places with the same arguments, such as `TileBlit`, unless the name is of Amiga hardware.
- These have no counterpart, so their names aren't used: `TaskCodeSum`, `CopylockKeyCheck`, `CopperPlanesSet`, `TextPlanesSet`, `CopperListInit` (`ScreenInit` is there instead), `CopperWrite`, `CopperClear`, `QueueClear`, `BlitStart`, `LoaderBlitWait`, `CiaDelay`, `CiaTimerPoll`, `CiaTimerStart`, `VblTick` (`VblHandler`, `VblRunTick` and `VblFrame` share its work), `PaletteWriteList` (in `PaletteSet`), `DiskRead` (in `DiskIo`), `TaskSfxC`, `InstrumentTable`, `MusicSamples` and `MainImageStart`.
- `CopperList` and `CopperListOther` have their names from matched code, but they point to the two screens here: the shown one and the one being drawn.
- `TaskList3` is `TaskListFrame` here, since this version runs it.
- There's one free list, `FreeList`, for the Amiga version's `FreeListHigh` and `FreeListChip`. `DiskHeadPos` and `SavedVec60` weren't looked for.
- The hardware registers are at `$FFFF8240` and the like in the file and in Ghidra, not at `$FF8240`. The game only uses short addresses, and Ghidra extends them to 32 bits.

For later tickets:

- **The Amiga's `TickCount` is two counters here.** `FrameCount` (`$131F2`) goes up once per frame, and `WaitTicks` waits on it. The one at `$131EE` goes up once for each run of the VBL handler that ran ticks, however many it ran. It has no name yet.
- **`$1381E` isn't how many frames a tick takes**, as the table above says, but how many frames the VBL handler waits for before it runs their ticks. With 2, it runs two ticks every second frame, the second one as a catch-up tick: the game keeps its speed and shows half the pictures. It's `FramesPerPicture`.
- **Sound effects `$A` to `$C` have other numbers than in the Amiga version.** `$A` here is `$B` there, `$B` is `$D`, and `$C` is `$A`. `0` to `8` are the same. `TaskSfx9` has its name only from its place in `SfxTable`: no matched code plays it.
- `BankFreeUnused` and `BankLoadPending` start earlier than in the Amiga version: if the largest free block is under 64 KB, they first free every bank.
- `MainInit` doesn't call `KeyboardInit` where the Amiga version does. It calls `$C568`, which is only an `rts`. `HardwareInit` and `InstallVblHandler` call `KeyboardInit` instead.
