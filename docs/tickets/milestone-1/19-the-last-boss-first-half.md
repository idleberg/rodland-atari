# 19: The last boss, first half

Status: ready-for-agent

**What to build:** The last boss after it's beaten the first time, `$6D92` to `$73CA`: `Boss19Beaten`, its fall, and its next two forms, `TaskBoss19B` and `TaskBoss19C`. The routines are the rows with this ticket's number in `routines.md`.

- Only `whole-game-p1` gets to it, from frame 93162 on. Nine instructions never ran.
- `$71B4` isn't in the Amiga version: a task that each hit starts, which shows something for 20 ticks.

**N:** frame 95258 of `whole-game-p1`.

**Blocked by:** 17 (The other bonuses), which that run gets to first.

- [ ] What every slice has to do (`spec.md`).
