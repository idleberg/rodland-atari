# The hybrid dev build runs untranslated routines on Musashi

The dev build and the parity runner start the original at its entry point on Musashi (MIT), a 68000 core, over the port's own memory, and hand each translated routine to C by its address. The whole game runs from the first day, and each routine is checked in context against a reference dump. Leaf routines also get a differential test: Musashi runs the original and C runs the translation on the same memory, and the results are compared. Musashi never ships: the release build is all C.

This is the arcade port's arrangement (its ADRs 0005 and 0009). We rejected the Amiga port's, which stops at the first untranslated call and keeps Musashi for tests, because nothing would be playable until the start of the game was translated.

Two things are harder here than on the arcade board. The game's tasks each have a stack of their own (ADR 0006), so a task in C and a task on Musashi have to be able to switch to each other. And there are three interrupts that matter, not one: the VBL, the keyboard controller's and Timer B's. Bootstrap ticket 08 tries the first before anything is translated in bulk, and amends this.
