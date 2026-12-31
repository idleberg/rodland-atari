# Port the task scheduler as native coroutines

The original has no frame loop. It runs a cooperative task scheduler: tasks with their own stacks, in three lists. The VBL handler runs the VBL list once per tick and the frame list once per frame, and the main list runs in the time that's left. The port keeps that scheduler as it is. Each task is a C coroutine with a native stack, from minicoro, and the original's yield, wait, spawn and exit routines are the places where tasks switch.

We don't split routines into state machines or write one step function per game state. That would break the one-to-one match with the original's routines, which parity (ADR 0001) and the differential tests (ADR 0005) depend on. It's also what the Amiga port does (its ADR 0006), and most of the gameplay C is copied from there.

One thing differs from the Amiga port, which has no CPU time and runs its VBL handler between two steps of the main list. Here the clock (ADR 0008) can reach the end of a frame anywhere in a main task. The handler then runs right there, on top of the interrupted task, and resumes the tasks of its two lists from there.

A task's block stays in emulated RAM (ADR 0003), but C doesn't write the saved registers and return addresses of the original's stacks. So parity masks the stacks of tasks that run in C.

**What an ended task left on its stack is taken from the reference.** Its block goes to the next object, and some of those read a field before they set it: the badge of the EXTRA bonus takes its angle from there. So once a frame has matched, parity copies the reference's byte into the port for each byte that an ended task left and nothing has written since. This is the Amiga port's rule (its ADR 0015), and the first master run needed it, at frame 4,983. It doesn't cover an object that gets the block in the same frame in which the task ended. Outside parity there's no reference, and such an object starts with what the port has there.

## How it works

**Every task has a coroutine, also one that's on Musashi**, and so does `MainLoop`. An untranslated task can call a routine in C that waits, and then there's C on its native stack. The coroutine of an untranslated task just runs Musashi, one instruction after the other. A task gets its coroutine with its first turn, and not when it's spawned, because the original can do that too.

**They don't resume each other.** A task that switches goes back to one loop on the program's own stack, which resumes the next. That loop also runs what doesn't belong on a small native stack, such as parity's compare, and it's where the hybrid stops at the end of a frame.

**What a task leaves to do on the next one's stack is done by the next one's coroutine.** That's the last instruction of `Yield`, and freeing the block after `TaskExit`. An interrupt that comes there then finds the stack and the coroutine of the same task.

**A task in C has the original's stack too.** `A7` is where the original would have it, or a bit higher, because C's own calls push nothing there. The interrupts and the untranslated routines that C calls use that stack. What's on it from before C took over is the original's, and parity compares it. Below that it's masked. For a task that's all in C, that's the whole stack and the saved `A7` at `+$E`, and the rest of its block is compared.

**Parity looks for a VBL's place by running ahead and going back** (ADR 0008). With tasks in C, that means copying the native stacks too. minicoro has a coroutine's whole state in one block of memory, so the block is copied and put back at the same address.
