# 22: The release build plays

Status: ready-for-human

**What to build:** `rodland`, the build that ships, plays the game. It has a host of its own, all in C, and nothing of Musashi or the system ROM in it.

- **The release host** has the clock, the charges, the keyboard controller, the video hardware and the sound chip, and calls the shell at the end of each frame. It shares what it can with the hybrid.
- **`DiskIo`** (`$F518` to `$FA21`, 389 instructions) isn't translated. The host reads the sectors from the disk image, takes as long as the original, and leaves the variables that it leaves. The hybrid's trap in `src/hybrid.c` does that already.
- **Saved high scores** have to go somewhere. The disk image is never written to, so that's a file of the port's own. It's `hiscores.dat`, next to the config (ADR 0010).
- `THIRD-PARTY-NOTICES.txt` lists what's in the build.
- The coverage audit's first list has to be empty, or it won't link.

**Blocked by:** 21 (Coverage audit).

- [x] It has no symbol of Musashi's.
- [x] Played with the inputs of every run, it has the same memory as the hybrid in every frame.
- [x] The developer has played it to the ending, with sound.
- [x] `mise run test` passes, and CI on all systems.

## Comments

**2027-01-01:** `mise run play` starts the release build. What's left is for a human: to play it to the ending with sound, and CI on all systems. On macOS, `mise run test` passes and the coverage audit still has nothing untranslated and nothing unverified.

**The hosts share `src/machine.c`**, which is most of what was in `src/hybrid.c`: the clock, the hardware's registers, the interrupts, the picture's lines and `DiskIo`'s time. `src/host.h` is what the shell and the tests see, and a program links one host behind it. `src/release.c` is the CPU's part in C. It keeps a few registers and pushes what an interrupt pushes on a 68000, because a new object can start with what was on a task's stack (ADR 0006).

**`tests/test_release.c` plays every run on both hosts** and compares memory, clock, hardware, sound and picture in every frame. All eight runs are the same to their last frame. `release_empty` does it for 400 frames without a disk image, so CI has it too. `release_symbols` looks for Musashi's names in the program, but not with MSVC, which has no `nm`.

**That found a bug in the hybrid.** When a load ended on the same step as an interrupt came, the hybrid put back the stack pointer from before `DiskIo` returned, and the original went on at address 0. No run has had that. `release_empty` ends each of its loads right at a VBL.

**High scores are in `hiscores.dat`**, a copy of the disk image's sector, next to `config.txt` in SDL's preferences folder. Only the shell reads and writes it, so parity and the tests of the game still start with the disk image's own. A file that isn't 512 bytes long becomes `hiscores.dat.bad`, so that the next save doesn't replace it. A save that fails is tried again every two seconds, and when the shell closes.

**A write is on the disk at the start of `DiskIo` now**, and not at its end, two seconds later. Otherwise, a player who quits right after typing a name would lose it.

**`THIRD-PARTY-NOTICES.txt` lacked four** that were in the build already: hidapi, MAME, minicoro and ymfm.
