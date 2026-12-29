# CPU time is a cycle model, synced to the trace in parity

The port has one clock, in CPU cycles. Code still on Musashi is timed by Musashi. Translated code adds a charge at the top of each basic block, with counts that a tool in the build makes from the disassembly. When a charge crosses the end of a frame, the VBL handler runs right there. This is the arcade port's model (its ADR 0008).

CPU time matters more here than in the other 68000 ports. The CPU draws the sprites, so a busy picture takes longer than a frame, and then the VBL handler runs catch-up ticks with drawing off. How many depends on time alone, and they change the game's state.

In parity, the reference's trace decides where each interrupt lands: the VBL, and the keyboard controller's, whose joystick reply arrives in the middle of a frame. Parity then passes or fails on memory alone, and one wrong cycle can't shift everything after it. Where the port's own clock would have placed an interrupt somewhere else, parity reports a model miss. Outside parity there's no trace, and the clock decides.

The ST rounds each access to memory up to 4 cycles, which Musashi's counts don't have. How close the model gets, and what's done about the rounding, isn't decided. Bootstrap ticket 06 measures it and amends this.

We rejected the Amiga port's way, which has no CPU time and waits at chosen addresses for the frame the trace gives. It needed more and more rules to make up for the missing clock (its ADRs 0009 and 0012), and live play has no trace, so it could never drop pictures as the original does. We rejected the clock alone, without sync: it would have to match Hatari to the cycle for a whole playthrough.
