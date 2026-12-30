# 02: The frontier and frame 1

Status: ready-for-agent

**What to build:** `parity` reports the C frontier, and frame 1 is in C. The routines are the rows with this ticket's number in `routines.md`.

- **The frontier first**, because every later slice is checked with it. It's the last frame before Musashi first runs an instruction of the game. `DiskIo` is a trap already, so it doesn't count.
- **`MainInit`** and what it calls: memory, the free lists, the queues, the screens, the sound chip. From here on, the port starts in C and not on Musashi.
- **The interrupts are new:** `VblHandler` with `VblFrame`, `VblPalette` and `InstallVblHandler`, and `KeyboardInt` with the four routines after it, which take the keyboard controller's bytes apart. The VBL handler can come again while it runs (ADR 0008), and in C it has to do the same.
- **`ReadJoysticks`** also lets the cursor keys and Shift be player 2's joystick, so the key map is one of its inputs.
- `HardwareInit` and `VarsClear` never ran in any game. They need a differential test, or a reason why they're dead.

**N:** frame 1 of every run.

**Blocked by:** None.

- [ ] What every slice has to do (`spec.md`).
- [ ] `mise run parity` ends each run with its C frontier, and with the first routine that Musashi ran after it.
- [ ] A routine turned back with `--original` moves the frontier to the frame before it first runs.
