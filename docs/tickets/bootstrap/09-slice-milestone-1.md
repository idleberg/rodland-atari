# 09: Slice milestone 1

Status: ready-for-agent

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

- [ ] Every routine is in one of the three groups, and the total sizes are below.
- [ ] The tickets are in `docs/tickets/milestone-1/`, each small enough for one session, with what blocks it.
- [ ] The list of master runs is there, one of them has a boss for ticket 07's screenshot, and the developer agrees with it.
