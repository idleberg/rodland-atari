# 09: Slice milestone 1

Status: done

**What to decide:** How the rest of milestone 1 is cut into tickets, and which master runs it needs. Milestone 1 is full parity: the whole game runs in C from the entry point to its ending, passes parity on every master run, and the release build has no 68000 core in it.

- Go through the program in Ghidra and give every routine one of three groups, with real sizes: the same as the Amiga version's, nearly the same, or new. The first count is in ticket 03.
- **Order:** the same routines first, then the near ones, then the new code. What's known to be new:
  - the start and the interrupts
  - screens, palettes and palette splits, in place of the Amiga's copper
  - pictures, tiles, sprites and text, drawn by the CPU
  - the scroll between levels
  - music on 3 voices, and the sound effects
  - the disk
- Use ticket 08's answers for the size of a slice: what a routine costs that's copied, and what one costs that's written new.
- Write the tickets in `docs/tickets/milestone-1/`. Each slice moves the C frontier to a named frame of a named run, and passes parity on every run. What scripted runs can reach comes first.
- **List the master runs for the developer to record**, with what each one has to cover. Start from the Amiga port's 17: its `.scratch/untranslated-stops/` has what each one was for. Between them they have every level and boss, the pictures, the ending, the EXTRA bonus, game over, a high score's name, one and two players, and joining. Merge them where one longer run does.
- Say how to record: which task, which controls, how to end a run, and what to do when one goes wrong. Ticket 04's first question decides whether that's possible as planned.

After this, the work stops until the recordings are there.

**Blocked by:** 08 (Tasks in C and on Musashi, side by side).

- [x] Every routine is in one of the three groups, and the total sizes are below.
- [x] The tickets are in `docs/tickets/milestone-1/`, each small enough for one session, with what blocks it.
- [x] The list of master runs is there, one of them has a boss for ticket 07's screenshot, and the developer agrees with it.

## Comments

**2026-12-30, implementation:** `docs/tickets/milestone-1/` has the spec, 22 tickets and `routines.md`, a list of every routine. What's left is the developer's word on the master runs.

**The sizes**, from the entry point on:

| Group | Routines | Instructions | Bytes |
|---|---|---|---|
| same as the Amiga version's | 433 | 7,427 | 25,214 |
| nearly the same | 75 | 1,970 | 6,670 |
| new | 94 | 2,376 | 6,716 |
| all | 602 | 11,773 | 38,600 |

611 instructions of it are in C already, and `DiskIo` is 389 of the new ones, which only the release build needs.

**The order isn't quite the one asked for.** "The same routines first, then the near ones, then the new code" doesn't go together with a C frontier, because the new VBL handler and the keyboard's interrupt run in frame 1. So the slices follow the frontier, and the asked-for order holds inside each slice.

**A new scripted run, `every-level`,** goes through all 40 levels, the four boss stages and the game over, with two players at random and the game's own cheat. 15 of the slices (02 to 16) need no recording. Four (17 to 20) wait for one, because random play neither beats the last boss nor gets an EXTRA.

**Three master runs instead of the Amiga port's 17:** `bosses`, `bonuses` and `two-players`. What each has to cover and how to record it is in `docs/tickets/milestone-1/01-record-the-master-runs.md`. A boss for ticket 07's picture isn't needed any more, because `every-level` has one.

**What `every-level` found**, all fixed:

- `SpriteDraw32` left another `A4` than the original, and the game uses it (ticket 08's last comment).
- `parity` put a keyboard byte into the wrong frame if it came after the frame's end.
- The hybrid selected the disk drive about 1,000 cycles too early in a load, which shows in the sound chip's register 14.
- Recorded keys didn't always replay (ticket 04's last comment).

**For the developer to decide:** whether master runs may use the game's cheat, though `GLOSSARY.md` says they're played without. The spec recommends it. If yes, the glossary's entry has to change.

**2026-12-30, the developer's answers:** Master runs may use the cheat, and `GLOSSARY.md` says so now. The three runs become one, `whole-game`. The EXTRA bonus is recorded already, in `extra`, so ticket 18 doesn't wait any more, and only 17, 19 and 20 do.
