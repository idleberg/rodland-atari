# 16: The last boss's start, the ending and the names

Status: ready-for-agent

**What to build:** What's left of `every-level`: the last boss until it's hit the first time, the way through the ending to the game over, and entering a name. The routines are the rows with this ticket's number in `routines.md`.

- The rest of the last boss is in 19 and 20, because no run gets there without `whole-game`.
- `HiScoreSave` writes a sector through `DiskIo`. The hybrid keeps what's written, and the disk image isn't changed.
- `$DFEC` is the figure on the high scores' screen that falls when Space is pressed. It never ran, because the key has to come while the VBL handler runs (ticket 04 of `bootstrap`).

**N:** the end of `every-level` (37000).

**Blocked by:** 15 (The third boss).

- [ ] What every slice has to do (`spec.md`).
- [ ] The C frontier of every scripted run is at its end.
