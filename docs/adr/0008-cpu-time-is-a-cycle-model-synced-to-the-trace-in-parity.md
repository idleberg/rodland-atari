# CPU time is a cycle model, synced to the trace in parity

The port has one clock, in CPU cycles. Code still on Musashi is timed by Musashi. Translated code adds a charge at the top of each basic block, with counts that a tool in the build makes from the disassembly. When a charge crosses the end of a frame, the VBL handler runs right there. This is the arcade port's model (its ADR 0008).

CPU time matters more here than in the other 68000 ports. The CPU draws the sprites, so a busy picture takes longer than a frame, and then the VBL handler runs catch-up ticks with drawing off. How many depends on time alone, and they change the game's state.

In parity, the reference's trace decides where each interrupt lands: the VBL, and the keyboard controller's, whose joystick reply arrives in the middle of a frame. Parity then passes or fails on memory alone, and one wrong cycle can't shift everything after it. Where the port's own clock would have placed an interrupt somewhere else, parity reports a model miss. Outside parity there's no trace, and the clock decides.

**The Atari gives the CPU the memory every 4 cycles**, which Musashi's counts don't have. So an instruction whose cycles aren't a multiple of 4 is rounded up. There's one exception: if it leaves 2 over and the next one starts with 2 cycles in which it needs no memory, such as a taken branch, the two fit together and nothing is lost. On top of that come the counts that Musashi has wrong, and the cycles that the hardware makes the CPU wait. A charge is counted the same way, so it depends on the order of a block's instructions, and not only on which ones they are.

With that, 99.9% of VBLs land within 40 cycles of Hatari's, counted over one frame each (bootstrap ticket 06 has the numbers). Many are still a model miss, mostly by one instruction. **Only a miss that changes how many ticks a frame gets counts against the model**, because that changes the game's state. At most 1 VBL in 10,000 may have one, in any run. Now none has, in 22,000 VBLs. If a run goes over that, look for the instruction or the charge that's off, and don't add a rule for the frame.

Without the trace, a run can still part from the reference. When a tick takes almost exactly as long as a frame, a few cycles decide whether there's a catch-up tick, and those depend on when the last joystick reply came. That isn't the same twice on the Atari either.

We rejected the Amiga port's way, which has no CPU time and waits at chosen addresses for the frame the trace gives. It needed more and more rules to make up for the missing clock (its ADRs 0009 and 0012), and live play has no trace, so it could never drop pictures as the original does. We rejected the clock alone, without sync: it would have to match Hatari to the cycle for a whole playthrough.
