# 01: The cursor keys and Shift are player 2's joystick

Status: ready-for-human

**What to build:** The shell turns the cursor keys and either Shift into player 2's joystick by itself, and no longer sends them to the game as keys. To a player nothing changes, except that keys pressed together arrive together. Today the second one comes a frame later, because the game gets one key a frame.

It's a prefactor. With the swap in OPTIONS (05) the same keys play player 1, and in a network game (06) they play whichever player the machine has. As the Atari's own keys, they can only ever be player 2's.

- **Nothing else in the game reads them.** `ReadJoysticks` adds them to player 2's joystick, and that's all they're for.
- **Every other key stays as it is:** P, M, Escape, Del, Space, Help and the rest go to the game as the Atari's own keys.
- **The second gamepad** plays player 2 together with them, as now.
- **Opposite directions** are neither, as on a gamepad.
- Input logs with the codes of these keys still play as before, because the game still understands them.
- ADR 0010 says that all keys go to the game as the Atari's. It gets this exception, and why.

**Blocked by:** None (can start immediately).

- [x] The cursor keys and either Shift play player 2, alone and together with the second gamepad.
- [x] Two directions and fire, pressed at once, are all there in the next frame.
- [x] Left and right at once are neither, and so are up and down.
- [x] The game gets no key codes for these keys, and the same ones as before for all others.
- [x] With the disk image, Shift still starts a game for player 2.
- [ ] What every ticket has to do (`spec.md`).

## Comments

**2027-01-01:** It's all in `src/shell.c`, and the game is as it was. `mise run test`'s 41 tests pass on macOS. What's left is for a human: CI on all systems, and whether the next point is all right.

**One more thing changes for a player:** each of these keys arrives a frame (20 ms) later than before, also when it's pressed alone. The game's VBL handler reads player 2's joystick first and then asks for the next reply, so what's in that reply counts one frame later. A key code came in time for the same VBL. Measured with the disk image at frames 900 to 903: Shift's code is in `JoyPort0` after 1 frame, fire in port 0's reply after 2, and in port 1's after 1. The second gamepad has always had that frame, and with the swap (05) the keys won't have it, because player 1's reply goes straight into `JoyPort1`. ADR 0010 has it too.

**A key that's pressed and let go within one frame** still counts for a frame, as its codes did. Fire is held until both Shifts are up.
