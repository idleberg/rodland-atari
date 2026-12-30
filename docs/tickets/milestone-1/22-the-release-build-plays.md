# 22: The release build plays

Status: needs-triage

**What to build:** `rodland`, the build that ships, plays the game. It has a host of its own, all in C, and nothing of Musashi or the system ROM in it.

- **The release host** has the clock, the charges, the keyboard controller, the video hardware and the sound chip, and calls the shell at the end of each frame. It shares what it can with the hybrid.
- **`DiskIo`** (`$F518` to `$FA21`, 389 instructions) isn't translated. The host reads the sectors from the disk image, takes as long as the original, and leaves the variables that it leaves. The hybrid's trap in `src/hybrid.c` does that already.
- **Saved high scores** have to go somewhere. The disk image is never written to, so that's a file of the port's own. Where is to be decided at triage.
- `THIRD-PARTY-NOTICES.txt` lists what's in the build.
- The coverage audit's first list has to be empty, or it won't link.

**Blocked by:** 21 (Coverage audit).

- [ ] It has no symbol of Musashi's.
- [ ] Played with the inputs of every run, it has the same memory as the hybrid in every frame.
- [ ] The developer has played it to the ending, with sound.
- [ ] `mise run test` passes, and CI on all systems.
