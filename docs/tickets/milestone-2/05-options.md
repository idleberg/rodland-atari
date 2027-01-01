# 05: OPTIONS: swap the players, and fullscreen

Status: ready-for-human

**What to build:** OPTIONS on the launch screen, with the Amiga port's three lines:

```
PLAYER 1   <GAMEPAD >
PLAYER 2   <KEYBOARD>
FULLSCREEN <OFF     >
```

- **The swap:** left, right or picking either player's line swaps both. As it comes, the first gamepad plays player 1, and the keyboard and the second gamepad play player 2. Swapped, it's the other way round. So somebody without a gamepad can play player 1.
- **FULLSCREEN** is the window as it is, so F11 and the system's own control change the line too.
- **Both are remembered** in the config, next to the disk image's path. Changing one setting keeps the others. They're saved when the launch screen ends and when the port does.
- **The window opens as it was left.** After a start in fullscreen, leaving it gives the normal window, three times the Atari's size.
- **A config from before**, which only has the path, means no swap and a window. So does a value that makes no sense.
- **The swap also holds in a game that goes on after `--log`.** In a network game it doesn't (06).
- An input log has the two joysticks as the game gets them, so a replay doesn't depend on the swap.

Nothing moves on the screen when a value changes.

**Blocked by:** 01 (The cursor keys and Shift are player 2's joystick), 04 (A launch screen with PLAY and QUIT).

- [x] Swapped, the cursor keys with Shift and the second gamepad play player 1, and the first gamepad plays player 2. Not swapped, it's as before.
- [x] The swap and fullscreen are there again at the next start, whether the port was quit on the launch screen or in the game.
- [x] The line follows F11.
- [x] Choosing another disk image keeps both settings, and changing them keeps the disk image's path.
- [x] A config with only the path, one edited by hand and one with wrong values all read as described.
- [ ] What every ticket has to do (`spec.md`).

## Comments

**2027-01-01:** The lines are in `src/launcher.c`, and the swap, the window and the config in `src/shell.c`. `mise run test`'s 41 tests pass on macOS. What's left is for a human: CI on all systems, and fullscreen in a real window, which no test has. With SDL's dummy driver, a window that opens in fullscreen is three times the Atari's size after leaving it, as the ticket wants. On macOS, the switch is an animation, and it's worth a look whether the line follows it, and whether a start in fullscreen that's quit at once is still in fullscreen the next time.

**The config** has `player1 = gamepad` or `keyboard`, and `fullscreen = on` or `off`. It's only written when one of them or the disk image's path has changed. Writing it drops comments and lines that the port doesn't know, as before.

**With the mouse alone,** there's no way back from OPTIONS to PLAY, because the three lines have no BACK, as on the Amiga.

**What's tested where:** everything but "Choosing another disk image keeps both settings" needs no disk image, so CI has it.
