# 18: The EXTRA bonus

Status: ready-for-agent

**What to build:** The time after the last flower, the five letters, and the scene for all of them. The routines are the rows with this ticket's number in `routines.md`.

- Only the master runs get to it. In `extra`, the time after the last flower starts in frame 1959, the scene in 4596, and the badge in 4982.
- **The badge at `$E452` starts at an angle that it never sets**, so it's what an earlier object left in the block (ADR 0006).
- `$64EE` works out a position from an angle and a radius. The last boss calls it too.
- `ExtraBonus` is near and has the most of it. It has a screen of its own.

**N:** the end of `extra` (6998), and frame 7948 of `whole-game-p1`.

**Blocked by:** 16 (The last boss's start, the ending and the names).

- [ ] What every slice has to do (`spec.md`).
