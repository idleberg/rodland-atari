# 05: The title, the story and the notes

Status: ready-for-agent

**What to build:** The title and the pictures that tell the story, and the music that plays there. The routines are the rows with this ticket's number in `routines.md`.

- **The palette splits are new:** `PaletteSplitsSet` and `TimerBInt`, in place of the Amiga's copper. Timer B's interrupt comes at a line of the picture, in the middle of whatever is running, so no block may be longer than a line without a second charge (ADR 0008). The `SHOT`s at 800 and 2700 of `attract` have splits in them.
- **The notes are new:** the `Channel` routines, for a sound chip with three voices. The commands of the tunes, `$101C2` to `$1021C`, are the same.
- 25 of the 59 routines have only one to three instructions.

**N:** frame 854 of `one-player`, `two-player` and `every-level`, and 1519 of `attract-loop`.

**Blocked by:** 04 (Loading).

- [ ] What every slice has to do (`spec.md`).
