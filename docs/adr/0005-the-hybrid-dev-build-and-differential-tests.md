# The hybrid dev build runs untranslated routines on Musashi

The dev build and the parity runner start the original at its entry point on Musashi (MIT), a 68000 core, over the port's own memory, and hand each translated routine to C by its address. The whole game runs from the first day, and each routine is checked in context against a reference dump. Leaf routines also get a differential test: Musashi runs the original and C runs the translation on the same memory, and the results are compared. Musashi never ships: the release build is all C.

This is the arcade port's arrangement (its ADRs 0005 and 0009). We rejected the Amiga port's, which stops at the first untranslated call and keeps Musashi for tests, because nothing would be playable until the start of the game was translated.

Two things are harder here than on the arcade board. The game's tasks each have a stack of their own, so a task in C and a task on Musashi have to be able to switch to each other (ADR 0006). And there are three interrupts that matter, not one: the VBL, the keyboard controller's and Timer B's. Their handlers can come in the middle of C.

## How it works

`src/traps.c` has a table with the address of everything that's in C. When Musashi gets to one, C takes over, and at its end the original goes on at the return address. The other way around, C calls an untranslated routine through a small function in the same file, which puts the parameters in registers and runs Musashi until the routine returns. There are four kinds of trap:

- **A routine** gives back its results in registers. In the others it can leave something else than the original does.
- **A task** is in C from its start to its end. It's told by its address in the original, whoever spawns it. `MainInit` and `MainLoop` count as tasks too, because they never return either.
- **An interrupt handler** is in C up to its `rte`. It leaves every register as it was.
- **The scheduler** keeps `A5`, `A7`, `D0` and the stack as the original has them, instruction by instruction. `TaskExit` does the same with `A0` and `A4`. Most settled frames have their VBL there.

Code that a routine gets to, but that's somewhere else in the original and has no trap of its own, is in the table as a part of that routine's trap. If several get to it, it's a part of one of them. **Every block that C charges has to be in the table.** Otherwise the hybrid takes it for the original's, and doesn't find the reference's place of an interrupt in it. So a charge for a block that isn't there stops the program.

**What a routine leaves in the other registers doesn't matter to the original, with two exceptions, but parity has to know about it.** The original saves such registers on its stacks and takes them back, and they go from one task to the next. The hybrid follows them there. They don't count when it looks for the reference's place of a VBL, and at each VBL they're replaced with what the reference has. So the port doesn't have to copy what the original leaves behind, and parity still compares everything else on the stacks of untranslated code. All registers but `A5` and `A7` count as left behind, also the ones in which C passes something or returns it, because C doesn't know what's in the upper half of a word. If one of those is wrong, parity finds that by what the original does with it, and not on the stack. We rejected making C leave the same: it's work for every routine, and nothing uses it but the exceptions. A byte that's pushed alone also leaves something: the one next to it keeps what an earlier routine had there, so that one counts as left behind too. So does a register that the original only changes, such as with `bclr`, until it loads it. A handler gives all registers back, and `DiskIo` does the same at the end of a load. So what was left behind before one is left behind again after it, whatever ran in between.

**The exceptions are `A4` in `PlayerSmash` and `A3` in `TaskBonusBeam`.** Both write through it after a wait (`$B664` and `$A916`), so they use what the last task before them left there. `SpriteDraw32` is often that last one, so it leaves the original's with `cpu_set_a3` and `cpu_set_a4`. The `every-level` run found this, at frame 3,235. Every routine or task in C that changes one of the two has to do the same, because any of them can be the last one. They're Musashi's registers, and C's end leaves them alone, so they go from task to task as in the original.

**`A5` and `A6` are Musashi's own in C too.** The reference's place of a VBL is told by `A5` as well. So C sets it with `cpu_set_task` where the original has something else than the task in it for a while, as in `FrameInterleave`. `A6` always has the game's variables in C, because the routines that it calls on Musashi count on that. `Unpack` in the original uses it for its packed data, so a VBL there comes with the reference's, and C gets its own back afterwards.

**An interrupt that comes in C runs its handler there**, on top of the C, and C goes on afterwards. The port's own clock only lets one in at the start of a charge. In parity, the VBL and the keyboard controller's bytes come at the reference's instruction, which can be in the middle of one (ADR 0008).

**Everything in C can be turned back.** `parity --original <name>` runs one routine or task on Musashi though it's in C, and `all` does that for everything. If parity fails, that tells whether the routine is what's wrong. For that, a routine that C calls asks at its start whether it's left out (`ORIGINAL` in `src/game.h`), and has the original run if so. What's only called by its neighbours has no trap of its own, and is left out together with them.

**C reaches the hardware through the same registers as Musashi** (`hw_rd8` and the others). The access counts from the start of the last charge. Where the moment matters, with the keyboard controller and the sound chip, the instruction with the access starts a charge of its own.

**The C frontier is where Musashi first runs an instruction.** The hybrid keeps the frame and the address, and `parity` prints both at the end of each run. `DiskIo` doesn't count, because it never runs.

**A differential test** (`tests/test_game.c`) calls the routine from a small program of its own, on the game's memory, once in C and once on Musashi. Memory has to be the same afterwards, except for the stacks, and so do the clock, the hardware's registers and the sound chip's. It doesn't compare registers, so a test of a routine that returns something has to store that. What never returns is tested with the start of the game itself, up to the first load.
