# 04: A launch screen with PLAY and QUIT

Status: ready-for-agent

**What to build:** The port opens on a launch screen like the Amiga port's, before the game starts. It has PLAY and QUIT for now. 05 and 07 add OPTIONS and NETPLAY.

- **The look** is the Amiga port's: the game's second font with its shadow, on black, in the colours of the high scores' screen. The picked line has those of the top entry, the others those of the rest, and errors those of the heading. It's laid out for the Atari's 320 by 200.
- **All of that is read from the disk image**, and nothing of it is in the repo (ADR 0002). The font is at `$2804`, the second one `$3E0` after it. The colours are at `$E156` (heading), `$E176` (top entry) and `$E196` (the rest), and the palette is at `$55B6`. In the palette, 0 is black, 12 a light grey and 13 white, as on the Amiga.
- **Controls:** the cursor keys or a gamepad's D-pad move. Return, Space, the gamepad's south button or Start pick. The mouse points and clicks. Escape or the east button goes back a step, and quits on the first one. Ctrl+Q quits, and F11 and Alt+Enter toggle fullscreen, as in the game.
- **A held key** doesn't pick twice.
- **The game starts with PLAY**, and its sound and its clock with it. The time on the launch screen doesn't count, and what was pressed there doesn't reach the game.
- **QUIT** leaves no session log, because there was no game.
- **`--log`** skips the screen.
- ADR 0010 says that a launch screen comes after parity. It gets what there is now.

**Blocked by:** 03 (Replay a game from its input log), because `--log` has to skip the screen.

- [ ] PLAY starts the game, and QUIT, Escape, Ctrl+Q and closing the window end the port.
- [ ] All of it works with the keyboard alone, with a gamepad alone and with the mouse alone, in a window and in fullscreen.
- [ ] A gamepad that's plugged in on the launch screen works there, and in the game afterwards.
- [ ] A game from PLAY has the same memory, frame for frame, as one that starts without the launch screen, however long that was open.
- [ ] `--log` goes straight to the game.
- [ ] With the disk image, the screen looks like the Amiga port's next to it (for the developer to see).
- [ ] `GLOSSARY.md` has the launch screen.
- [ ] What every ticket has to do (`spec.md`).
