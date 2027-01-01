# The reference is Hatari, started at the game's entry point

Reference runs are Hatari's STE with 512 KB, driven by its debugger's command files, at 50 Hz. The machine starts the disk image as usual. When it reaches the entry point, a command file loads the entry image over its memory and sets the screen to 50 Hz. So the port and the reference start from the same bytes, and frame 1 is the same for both.

Starting from the machine's own memory was rejected. What the loader and the system ROM leave there doesn't change the game's variables, as a trial on 2026-12-29 showed, but it stays in 15 KB or more of unused heap. The port can't reproduce that, so every run would need it masked.

**Hatari's random numbers are fixed.** It seeds them from the clock, and they reach the game: runs started at different seconds get to the entry point on different frames, and their variables differ later on. So a small library is loaded into Hatari that replaces its random number function with a fixed sequence. Only Hatari's own calls get it: the system's libraries call the same function when there's a window, and one such call would shift every number after it. With it, three runs started at different times had identical memory after 6,000 frames. We rejected Hatari's saved machine states, which didn't help: runs from the same state still differed.

**The machine is an STE**, not a plain ST, because the game writes its colours in the STE's format. An ST ignores the extra bit and shows the nearest of its 512 colours. **It runs at 50 Hz**, because the game never sets the rate, and the system ROM that comes with Hatari leaves it at 60.

Parity replays the port's own input log, which has the two bytes of the joystick reply for each frame, and the keys. In Hatari, a joystick byte goes in where the game has just read it from the keyboard controller. Writing it to the game's variable at the start of the frame was tried and rejected: the real reply overwrites it later in the same frame, while the main list can still read it.

A key goes into Hatari's own keyboard, in the frame that the log has it in, and reaches the game through its interrupt. We rejected writing it to the game's variables at the start of the VBL handler: one task reads the last key later in the same handler, which has cleared it by then, so it would never see one.

A log comes from a master run, recorded in Hatari, or is written by hand or by a program for a scripted run. The shell writes one of every game that's played in the port, in the same format, but not of a replay. A run that's played live replays to the same memory, byte for byte, so recording writes only the log and the trace, and the replay writes the reference. That holds only if the original got to the entry point at the same cycle, and a mouse moved while the disk starts can change that. So recording stops right there if it did, and it holds back what's pressed until the game is there.

**A key's frame is the one in which Hatari saw it, and not the one in which it reached the game.** The byte takes about 10,000 cycles to get there, which can be past the end of the frame, and a replay presses keys only at the start of one. Hatari also looks for keys on a timer of its own, up to twice in a frame. With both left as they are, 1% to 6% of a master run's keys would make its replay part from it. So while recording, `tools/fixrand.c` lets one key in at the first look of each frame, and says so, and `capture` logs it with that frame.

Parity compares memory, the palette, the screen address and the sound chip's registers, on settled frames only. The dumps are packed as the arcade port's are (its ADR 0007).
