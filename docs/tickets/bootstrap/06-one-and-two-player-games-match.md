# 06: One and two player games match, and the clock is measured

Status: ready-for-agent

**What to build:** Parity also passes on two scripted games, so inputs, gameplay and busy pictures are covered. And it's known how close the port's own clock comes to Hatari's.

- Two logs written by hand: a one-player game and a two-player game. Ticket 04 says how to start them. Each gets into the first level, walks, climbs, puts up a ladder, uses the rod and loses a life. Two players have to be on screen with enemies long enough for catch-up ticks to happen.
- `parity --no-sync` runs the hybrid on its own clock, without the trace.

**Measure the clock**, and write the numbers here:

- How far each frame's VBL lands from where it does in Hatari, in cycles, and how that adds up over a run.
- How many model misses there are, and how many of them change how many ticks a frame gets. Those are the ones that matter without a trace.
- What the difference comes from. The ST rounds each access to memory up to 4 cycles, and Musashi's counts don't have that. Try rounding each instruction up to 4 first. If that's not enough, look at the instructions that are off the most.
- The joystick reply's time in the frame. It moves by a few lines from frame to frame. Outside parity a fixed line will do, unless the measurement says otherwise.

Then amend ADR 0008 with how the rounding is counted, and with the miss rate that's good enough.

**Blocked by:** 05 (The untranslated game matches Hatari with no input).

- [ ] Parity passes from frame 1 to the end of both games.
- [ ] Both have catch-up ticks in them, and the report counts them.
- [ ] Changing one input in a copy of a log makes parity fail within a few frames of it.
- [ ] The measurements are below, and ADR 0008 is amended.
