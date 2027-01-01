# 04: A launch screen with PLAY and QUIT

Status: ready-for-human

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

- [x] PLAY starts the game, and QUIT, Escape, Ctrl+Q and closing the window end the port.
- [x] All of it works with the keyboard alone, with a gamepad alone and with the mouse alone, in a window and in fullscreen.
- [x] A gamepad that's plugged in on the launch screen works there, and in the game afterwards.
- [x] A game from PLAY has the same memory, frame for frame, as one that starts without the launch screen, however long that was open.
- [x] `--log` goes straight to the game.
- [ ] With the disk image, the screen looks like the Amiga port's next to it (for the developer to see).
- [x] `GLOSSARY.md` has the launch screen.
- [ ] What every ticket has to do (`spec.md`).

## Comments

**2027-01-01:** `src/launcher.c` has the lines, what they look like and what the inputs do with them. The window and the loop around it are `shell_launch` in `src/shell.c`. `mise run test`'s 41 tests pass on macOS. What's left is for a human: the look, next to the Amiga port's and in a real window, with a real gamepad and mouse, and CI on all systems.

**The palette at `$55B6`** has its colours in the Amiga's bit order, and `PaletteSet` turns them into the STE's. So the launch screen does that too.

**The shadow isn't drawn,** because it's black on black. Nor is anything in the heading's colours yet, because no error can come up before 07.

**Keys and buttons that are held when the game starts** don't count until they've been let go. The game also doesn't get the release of a key that it never got the press of. So the Return of an Alt+Enter in the game no longer leaves a stray code there either.

**The sound** is opened in `shell_play` and no longer in `shell_open`, so there's none on the launch screen. The wait for a player in 06 can use that too.

**What's tested where:** everything but `--log` and the missing session log after QUIT needs no disk image, so CI has it. With the disk image, a game of 3,800 frames from PLAY has the same memory as its replay, which skips the launch screen.
