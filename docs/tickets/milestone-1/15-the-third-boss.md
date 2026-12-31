# 15: The third boss

Status: ready-for-agent

**What to build:** The boss stage after the 30th level: `TaskBoss18` with its arms, mouth and eyes, and what the levels from the 21st on add: shots that go up, boomerangs, bobbers and `TaskBonus6`. The routines are the rows with this ticket's number in `routines.md`.

- Nothing in it is new.
- `EnemyClampX` (`$9F9A`) is in C already (ticket 11), and so is `BossHitFlash` (`$8104`, ticket 13), but not `$810E` after it.
- `whole-game-p1` beats the boss, from frame 60915 on, and has all but one instruction of `Boss18Think`. None of the runs has `TaskShotUp`.

**N:** frame 31551 of `every-level`.

**Blocked by:** 14 (The second boss).

- [ ] What every slice has to do (`spec.md`).
