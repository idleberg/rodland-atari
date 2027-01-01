# The shell is SDL3 in C, and the audio device paces the game

The shell around the game is C on SDL3, which the build already fetches, cut down from the arcade port's (its ADRs 0012 and 0013). It has a window that scales by whole numbers, fullscreen on F11 and Alt+Enter, sound, the keyboard, two gamepads, and a file dialog for the disk image. A menu, a launch screen and options come after parity (ADR 0001), and then they're drawn in the game window as in the arcade port, so they work in fullscreen from a gamepad.

**The game runs at its own speed on every display.** A frame is 160,256 cycles at 8,021,247 Hz, about 50.05 a second. The audio device is the clock. At the start of each frame's VBL handler the shell queues what the sound chip has played since the last one, shows the picture, and then waits while more than 3 frames of sound are queued. With no audio device, SDL's timer paces instead. VSync stays on, so a 60 Hz display shows about 10 frames a second twice, which judders but doesn't tear.

We rejected running at the display's rate, because at 60 Hz the game would be 20% too fast. We rejected a timer as the clock, with the sound corrected to it: that needs drift correction, and the audio clock gives unbroken sound for free.

**The host and the shell take turns, a frame each.** The host runs up to the start of a frame and returns, and the shell does its part and returns. The arcade port's shell is called from inside the game and has to jump out of it to quit. Here the game's scheduler (ADR 0006) already has to be able to stop anywhere, so nothing needs that.

**The keyboard is the Atari's.** Keys go to the game as the codes of the Atari's own keys, so what the original does with them works as it is, Escape included. So Escape doesn't close the window. The first gamepad is the joystick in port 1, player 1's, and the second is port 0's. The original also gives player 2 the cursor keys and Shift, so one pad and the keyboard are enough for two players.

**What the game writes to the disk stays in memory.** The player's file is only ever read. The one thing that the game writes is a sector with its high scores, and the shell saves that as `hiscores.dat`, next to the config in SDL's preferences folder. At the next launch it replaces the disk image's sector in memory, before the game starts, so the game loads its high scores as it always does. Parity and the tests of the game don't have the shell, so they always start with the disk image's own (ADR 0001).
