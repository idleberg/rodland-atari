# 08: Tasks in C and on Musashi, side by side

Status: done

**What to find out:** Whether the game can be translated one routine at a time, with some tasks in C and some still on Musashi, and still pass parity. This is the riskiest part of the plan, so it's tried on a few routines before anything is translated in bulk.

- **The scheduler in C**, on minicoro (ADR 0006), with the Amiga port's pin and its `src/sched.c` as the start. A task in C has a native stack. A task on Musashi has the original's, in emulated RAM. Each can spawn, wait for and end the other kind. All three lists are used here. The Amiga port only runs two (ticket 03).
- **The VBL handler on top of a task in C.** A charge can cross the end of a frame in the middle of a C routine. The handler then runs there, and resumes the tasks of the VBL list and the frame list, C or not. If the VBL comes again while it does, that's the original's short path.
- **Three routines from different groups**, copied from the Amiga port and adapted, each with a differential test:
  - one that's the same in both versions, and is a task that waits: `TaskSpark` (`$A310`) would do
  - one that's nearly the same: `AllocMem` or `HudDrawScore`
  - one that draws. The Amiga port has no C for it, because the blitter does it there. The inner loop at `$CF68` is part of the sprites
- **Charges for them**, from a generator like the arcade port's `tools/charges.c`, counted as ticket 06 decided.

**Answer these in the comments:**

1. What does a C task's block have to hold for the original's code to accept it, and what does parity have to mask for it?
2. What does the adapting cost? Say how much of the Amiga C could stay as it was, and what had to change: addresses, offsets from `A6`, hardware, charges.
3. How well do the charges match what Musashi took for the same routine?
4. Does anything read what an ended task leaves on its stack? The Amiga version did, once (its ADR 0015).

If it can't work, stop and say so. The plan's other way is to translate the scheduler and every task at once, and that's the developer's decision.

**Blocked by:** 03 (Ghidra and symbols), 06 (One and two player games match).

- [x] Parity passes on all three runs with the scheduler and the three routines in C, and the rest on Musashi.
- [x] Turning any one of the routines back to Musashi still passes.
- [x] The differential tests pass, and fail when the C is broken on purpose.
- [x] The four questions are answered below, and ADRs 0005 and 0006 are amended with how it works.

## Comments

**2026-12-30, implementation:** It works. The game can be translated one routine at a time. The scheduler, two tasks and two routines are in C, the rest is on Musashi, and parity passes on `attract-loop`, `one-player` and `two-player`. It also passes with each of the four put back on Musashi, on all three runs, and with everything put back. Of the 25,700 VBLs, 2,564 came in the middle of the two routines.

**What's in C.** `TaskSpark` isn't, because it never runs in any of the three runs. Two other tasks that wait are, and they run in all three:

| | Group | What it tries |
|---|---|---|
| `TaskLoading` (`$5914`) | the same | a task in C that calls untranslated routines, one of which waits inside |
| `TaskHurry` (`$A50C`) | the same | a task in C that waits in C |
| `HudDrawScore` (`$BA28`) | nearly the same | a routine that holds the VBL back and lets it in again |
| `SpriteDraw32` (`$D08C`) | new | drawing: about 28,000 sprites in the three runs. `$CF68` is part of `SpriteDrawWide`, which draws only 42 there |

**1. What a C task's block has to hold, and what's masked.** All of it but the stack has to be as the original has it: the links, the priority, the size, the word it watches and the object's own fields. The stack has to be there and `A7` has to point into it, because interrupts and untranslated routines go on using it. Parity masks the saved `A7` and the stack from where C took over. Nothing else in the block is masked, and the scheduler's own lists aren't either. When a task has ended, C or not, its saved `A7` and its stack stay masked until something else is written there.

There's one thing that this question doesn't ask about, and it was the harder part: **the registers**. A routine in C leaves other things in `D0` and the rest than the original does. The original never uses those (it does once, see the last comment), but it saves them on its stacks with the registers that it needs, and that's in memory which parity compares. The first such place was `AnyPlayerActive`, at frame 10,886 of `attract-loop`, with a `D0` from the HUD's task. The hybrid now follows these registers onto the stacks and back (ADR 0005). It only knows `move` and `movem` with `A7`. If the original ever saves one somewhere else, parity will fail there and name the address.

**2. What the adapting costs.** The logic of the Amiga's C could stay in all three routines that it has:

| | Amiga | here | What changed |
|---|---|---|---|
| `TaskLoading` | 23 lines | 43 | X, the addresses of two animations, 15 charges |
| `TaskHurry` | 20 | 25, and 10 for the wait | 10 charges |
| `HudDrawScore` | 16 | 28 | it does nothing without the HUD, two addresses, 8 charges |
| `SpriteDraw32` | none | 78 | written from 1 KB of 68000 code, with 15 charges |

- **Addresses** of variables are in `src/game.h`. The routines use the names and stay as they are.
- **The charges are most of the work.** Each branch gets one, so an `if` with `&&` in it often has to be taken apart. `mise run charges <start> <end>` prints the numbers.
- Hardware didn't come up. None of the four uses any.
- **The scheduler** is another matter. The routines are the Amiga port's, but what's under them is new, because there a task never has to share its stack with the original. That's done once.
- Besides its C, a routine needs a line in the table in `src/traps.c`, a few lines there for its parameters, and a differential test. For each routine that it calls and that isn't in C yet, it needs a few more, which go away again later.

**3. The charges match Musashi to the cycle**, in every call that the differential tests make: 3,000 of `SpriteDraw32`, 300 of `HudDrawScore`, 100 lives of `TaskLoading`, 6 of `TaskHurry` with up to 4,500 frames each, and 50 programs with all kinds of waits for the scheduler.

The tests do fail when the C is wrong. We put 22 mistakes into it on purpose, one at a time, in the logic and the charges of all four, in the scheduler and in the hybrid, and each one was found.

In parity, the clock is as close to Hatari's as before, at most 952 cycles off. There are more model misses (4,791 instead of 4,334 in `attract-loop`, 595 instead of 519, and 895 instead of 712), because the port's own clock can only let the VBL in at the start of a charge. None changes a frame's ticks.

**4. Nothing reads what an ended task leaves on its stack**, in all three runs. That was checked once by marking those bytes when a task ends, and looking for a read before the next write. But the Amiga version's one case is an enemy in level 8, and these runs don't get there. If a master run does and parity fails, the Amiga port's fix (its ADR 0015) should do here too: parity copies the reference's bytes.

For later tickets:

- **A differential test doesn't compare registers.** If a routine returns something, the test has to store it in memory, as the one for the scheduler does.
- **A block of more than 512 cycles needs more than one charge** (ADR 0008).
- With `mise run parity <run> --original <name>`, a routine runs on Musashi again. That's the quickest way to find out which one is wrong.
- `src/sched.c` can have 256 tasks at once, and it stops with a message if there are more.

**2026-12-30, while slicing milestone 1:** One register that C leaves behind does matter. `PlayerSmash` writes through `A4` after a wait (`$B664`), and doesn't load it again before. So it uses what the last task before it left there, which is often `SpriteDraw32`'s. The three runs of this ticket never showed it. In `every-level`, parity failed at frame 3,235, and without the trace the game crashed later on. `SpriteDraw32` now returns the original's `A4`, and its test compares that. The slices have to do the same (`docs/tickets/milestone-1/spec.md`).

**2026-12-30, from the first master run:** Three more things that C leaves behind matter to parity. All are fixed, and `extra` passes.

- `TaskBonusBeam` uses `A3` as `PlayerSmash` does `A4`. `SpriteDraw32` now leaves both, in `LeftA3` and `LeftA4`.
- A byte that's pushed alone leaves the one next to it as it was. It showed as a VBL in the wrong place, at frame 2,002.
- The badge of the EXTRA bonus reads a field that an ended task had on its stack, at frame 4,983. This is what answer 4 expected, and parity now takes such bytes from the reference (ADR 0006).

**2026-12-30, from `whole-game-p1`:** Another three, in 35 minutes of play. With everything on Musashi, the run matched from the start. Now it does with C too.

- `$B594` waits and then clears bits in the `D7` that the last task left, before it loads it. A register that's only changed still counts as left behind now. Frame 3,889.
- `TaskExit` was one charge, but it goes over to the next task's stack halfway through. A VBL after that wasn't found. It's now split like `Yield`. Frame 10,361.
- An interrupt during `TaskExit` pushes the processor's flags onto the stack of the task that ends, and C doesn't have the original's. The runner now takes note of what the task leaves only after its last use. Frame 32,738.
