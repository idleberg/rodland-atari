# 08: Tasks in C and on Musashi, side by side

Status: ready-for-agent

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

- [ ] Parity passes on all three runs with the scheduler and the three routines in C, and the rest on Musashi.
- [ ] Turning any one of the routines back to Musashi still passes.
- [ ] The differential tests pass, and fail when the C is broken on purpose.
- [ ] The four questions are answered below, and ADRs 0005 and 0006 are amended with how it works.
