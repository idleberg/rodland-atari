# Port the task scheduler as native coroutines

The original has no frame loop. It runs a cooperative task scheduler: tasks with their own stacks, in three lists. The VBL handler runs the VBL list once per tick and the frame list once per frame, and the main list runs in the time that's left. The port keeps that scheduler as it is. Each task is a C coroutine with a native stack, from minicoro, and the original's yield, wait, spawn and exit routines are the places where tasks switch.

We don't split routines into state machines or write one step function per game state. That would break the one-to-one match with the original's routines, which parity (ADR 0001) and the differential tests (ADR 0005) depend on. It's also what the Amiga port does (its ADR 0006), and most of the gameplay C is copied from there.

One thing differs from the Amiga port, which has no CPU time and runs its VBL handler between two steps of the main list. Here the clock (ADR 0008) can reach the end of a frame anywhere in a main task. The handler then runs right there, on top of the interrupted task, and resumes the tasks of its two lists from there.

A task's block stays in emulated RAM (ADR 0003), but C doesn't write the saved registers and return addresses of the original's stacks. So parity masks the stacks of tasks that run in C.
