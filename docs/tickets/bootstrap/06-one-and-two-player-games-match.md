# 06: One and two player games match, and the clock is measured

Status: done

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

- [x] Parity passes from frame 1 to the end of both games.
- [x] Both have catch-up ticks in them, and the report counts them.
- [x] Changing one input in a copy of a log makes parity fail within a few frames of it.
- [x] The measurements are below, and ADR 0008 is amended.

## Comments

**2026-12-30, implementation:** Parity passes on both games from frame 1 to the end. The one-player game is ticket 04's `one-player`, made longer, so there are still three kinds of run: `attract` and `attract-loop`, `one-player` and `two-player`.

| Run | Frames | Settled | Catch-up ticks | Because a frame took too long |
| --- | --- | --- | --- | --- |
| `one-player` | 3,600 | 2,630 | 689 | 24 |
| `two-player` | 3,800 | 2,477 | 803 | 45 |
| `attract-loop` | 18,300 | 13,434 | 1,240 | 283 |

- **There are two kinds of catch-up tick.** In a level the game draws every second frame only (`FramesPerPicture`), and the handler runs two ticks then, the second with drawing off. The others are there because a frame took too long. `parity` counts both.
- **One player doesn't keep the first level busy enough** for the second kind: all 24 are in the title and the loading screens. In `two-player`, 21 are in the level, in frames 3391 to 3409 and 3583 to 3603, where a player loses a life. The game draws every frame then (`FramesPerPicture` is 1), and that takes longer than a frame. While both play, a picture is always done within its two frames. One player with a frame that takes too long is in the demos of `attract-loop`, on later levels.
- With one input changed in a copy of a log, parity fails one frame later. `mise run test` checks that on `one-player`: `frame 2751: $0124DD, JoyPort1+$1 differs`.

**How far each VBL lands from Hatari's.** At each VBL, `parity` runs ahead without it, to see where the port's own clock would have had it, and goes back. "Off" is the port's cycle at the place where Hatari's VBL came, less Hatari's. The clock is set right again at each VBL, so it's the error of one frame. This is without frames 1 and 2.

| How cycles are counted | Run | Off in a busy frame, on average | Within 40 cycles | Added up | Ticks changed |
| --- | --- | --- | --- | --- | --- |
| Each instruction rounded up to 4, as in ticket 05 | `attract-loop` | -211 | 0.6% | -6,843,360 | 1 |
| | `one-player` | -238 | 0.2% | -10,825,028 | 5 |
| | `two-player` | -273 | 0.2% | -10,089,264 | 1 |
| The same, with the wrong counts and the waits corrected | `attract-loop` | +127 | 16.8% | +10,519,132 | 3 |
| | `one-player` | +151 | 31.4% | +1,083,180 | 8 |
| | `two-player` | +131 | 17.7% | +1,142,872 | 0 |
| And with pairs counted, which is what the port does now | `attract-loop` | +0.2 | 99.97% | -12,128 | 0 |
| | `one-player` | +3.0 | 99.96% | +828 | 0 |
| | `two-player` | +3.4 | 99.96% | +1,548 | 0 |

"Busy" is a frame whose VBL interrupted a tick. In the others, the VBL came in a wait loop, and there an error can be a whole turn off without being seen, so the busy ones say more. The sum is over all of them, frames 1 and 2 included.

**Model misses:** 4,334 of 15,027 VBLs in `attract-loop`, 519 of 2,557 in `one-player`, and 712 of 2,765 in `two-player`. **None of them changes how many ticks a frame gets.** Mostly they're one instruction off. The VBLs that come in a load aren't counted, because there the port has no code to be off in.

**What the difference came from.** Hatari's profiler gives each address its count and its cycles. Over 1,000 frames of a demo, next to the port's:

1. **`addq.w` and `subq.w` to an address register** take 8 cycles, and Musashi has 4. Three of them are in the inner loop of the sprites at `$D95C`. That was 90% of the difference.
2. **The hardware makes the CPU wait**: 4 cycles for each access to the interrupt controller, 8 to 12 for the keyboard controller, and 4 for a `movep.w` to the sound chip.
3. **`lea` with an index** takes 16 cycles, and Musashi has 12.
4. **Two instructions can share the rounding.** `cmpa.l` has 6 cycles and a taken branch 10, and together they take 16, not 8 and 12. The last 2 cycles of the first and the first 2 of the second need no memory. It's the same for a shift before a read with an index. The wait loop at `$5C0A` has such a pair, and so do the task lists.
5. **After a load** the port's clock was 72 cycles early, because the trace has the `rts` there and not an interrupt.

What's left: frames 1 and 2 are 828 and 952 cycles early. They wait for the keyboard controller, and where that is in its own clock at the entry point isn't known. Five idle frames of `attract-loop`, and one in each game, are 400 to 660 cycles late. Why wasn't looked into.

**The joystick reply** comes 25,612 to 28,736 cycles after the question, spread evenly, which is 6 lines. From the start of the frame it varies much more, because the question comes later in some frames. So outside parity it comes 27,200 cycles after the question, and not on a fixed line. In the level, up to 7% of the game's reads of a joystick are within that spread. There a change is seen one tick earlier or later, as it would be on the Atari.

**`parity --no-sync`** isn't quite without the trace: **the loads still last as long as in the reference.** With the port's own rate for them, the first one parts the two at frame 9, and the log's inputs come at the wrong moments, so it would say nothing about the clock. It compares how many ticks each frame gets, and not memory, because the memory has the stack pointers of whatever each VBL interrupted.

| Run | Every frame has Hatari's ticks | Because a frame took too long: port, Hatari |
| --- | --- | --- |
| `attract` | to the end, 3,000 | 22, 22 |
| `one-player` | to the end, 3,600 | 24, 24 |
| `two-player` | up to frame 3,391 | 42, 45 |
| `attract-loop` | up to frame 3,794 | 548, 283 |

- Both part at a tick that takes almost exactly as long as a frame. Which side it falls on depends on where in the wait loop the VBL found the original, and that depends on the last joystick reply. So Hatari should do the same with other random numbers, but that wasn't tried.
- `attract-loop` has so many more because the first demo's inputs lead to another game after that, which goes on for 800 frames longer. The other demos have about as many as in Hatari: 42 and 57, 28 and 35, 28 and 31.

For ticket 08: a block's charge needs its instructions in order, because of the pairs. `src/timing.c` has the rules in `idles_first` and `round_up`. And `look_ahead` in `src/hybrid.c` can't go through a task in C as it is: it puts the memory and Musashi's registers back, but not a native stack.

For ticket 07: `Key` in `src/hybrid.h` is a key's code on the port's own clock, next to `Joystick`.

The tests pass on macOS. The new code hasn't been built on Linux or Windows yet.
