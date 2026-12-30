# 04: Loading

Status: ready-for-agent

**What to build:** The banks of graphics, from the disk to frames that can be drawn. The routines are the rows with this ticket's number in `routines.md`.

- **`Unpack`** is the same as the Amiga's, in 7 parts. `src/disk.c` unpacks the same format, but this one needs the original's charges and has to leave the same memory at each VBL, so it can't be that one.
- **New:** `FrameInterleave` and `MirrorPlane` turn the Amiga's planes into the Atari's, and the frames that look the other way are made from them.
- `DiskIo` stays a trap. The routines that call it, such as `DiskReadRetry` and `DiskMotorOff`, are in C.
- `HiScoreLoad` reads the high scores' sector.

**N:** frame 704 of every run.

**Blocked by:** 03 (The HUD, text and the music's beat).

- [ ] What every slice has to do (`spec.md`).
