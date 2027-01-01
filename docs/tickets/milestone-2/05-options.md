# 05: OPTIONS: swap the players, and fullscreen

Status: ready-for-agent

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

- [ ] Swapped, the cursor keys with Shift and the second gamepad play player 1, and the first gamepad plays player 2. Not swapped, it's as before.
- [ ] The swap and fullscreen are there again at the next start, whether the port was quit on the launch screen or in the game.
- [ ] The line follows F11.
- [ ] Choosing another disk image keeps both settings, and changing them keeps the disk image's path.
- [ ] A config with only the path, one edited by hand and one with wrong values all read as described.
- [ ] What every ticket has to do (`spec.md`).
