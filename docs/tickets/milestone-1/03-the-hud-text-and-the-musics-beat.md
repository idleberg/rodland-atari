# 03: The HUD, text and the music's beat

Status: ready-for-agent

**What to build:** The tasks that run from the start on: `TaskRender`, `TaskHud`, `TaskPlayer`, `TaskMusic` and the two that sort the lists and swap the screens. The routines are the rows with this ticket's number in `routines.md`.

- **New:** `BlitQueueRun` and `BlockCopy`, which do with the CPU what the Amiga's blitter does. The queue itself is near to the Amiga's. `BigGlyph` and `$D8EC` draw the letters of `PrintString`.
- `TaskMusic` and the routines that read a tune are near. What they do to the sound chip is new, and only `ChannelToneOn` and `ChannelNoiseOff` of that are in this slice.
- The HUD's routines hold the VBL back while they work, as `HudDrawScore` does (ticket 08 of `bootstrap`).

**N:** frame 7 of every run.

**Blocked by:** 02 (The frontier and frame 1).

- [ ] What every slice has to do (`spec.md`).
