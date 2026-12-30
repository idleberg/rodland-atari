# Milestone 1: full parity

The whole game runs in C from the entry point to its ending, passes parity on every run, and the release build has no 68000 core in it.

## How it's cut

A slice is "in C through frame N of run X": Musashi runs nothing of the game up to that frame, which is the run's C frontier. The slices follow the order in which the runs reach the code, so each one can be checked from the entry point on. Where a slice's C needs a routine of a later one, it calls the original's on Musashi.

**Within a slice, the same routines come first, then the near ones, then the new.** Ticket 09 of `bootstrap` asked for that order over the whole milestone, but it can't be had together with a frontier: the VBL handler, the keyboard's interrupt and the screens are all new, and all of them run in frame 1. So the frontier decides which slice a routine is in.

**Every slice has to do this**, besides what its ticket says:

- [ ] The C frontier of its runs is at its frames or later.
- [ ] `mise run parity` passes on every run. `mise run parity --no-sync` parts at the same frames as before or later.
- [ ] Every new routine has a differential test, and so has every path that no run reaches.
- [ ] The names it gives are in `re/symbols.txt`, by way of Ghidra, and the Amiga port's where it has the routine.
- [ ] `mise run test` passes.

**`A3` and `A4` have to be right when some tasks go on.** `PlayerSmash` writes through `A4` after a wait (`sf ($1,A4)` at `$B664`), and `TaskBonusBeam` through `A3` (`sf (A3)` at `$A916`). So they use what the last task before them left there. Every C routine or task that can be that last one has to leave the original's in `LeftA3` and `LeftA4`, as `SpriteDraw32` does. If one doesn't, parity names a byte that has nothing to do with it.

A slice that waits for a master run is `needs-triage`. It gets its frame once the run is recorded. If a slice turns out too big for one session, split it: the new part takes the next free number.

## What there is to translate

602 routines from the entry point on, with 11,773 instructions in 4,628 basic blocks, 38,600 bytes. `routines.md` lists every one by area, with its group, its size, its ticket and the frame in which each run first gets to it.

| Group | Routines | Instructions | Bytes | What it means |
|---|---|---|---|---|
| same | 433 | 7,427 | 25,214 | every instruction is in the Amiga version, in the same order. Only addresses and offsets differ, and in 18 routines a constant or more |
| near | 75 | 1,970 | 6,670 | at least 70% of them are |
| new | 94 | 2,376 | 6,716 | fewer than that, or nothing like it there |

18 routines with 611 instructions are in C already (ticket 08 of `bootstrap`). Another 389, all new, are `DiskIo`'s own. In the hybrid that's a trap which reads the disk image, so only the release build needs a version of it.

**What a slice costs** was found out in ticket 08 of `bootstrap`. The logic of a same or near routine can be copied. The work is in the charges, about one for each basic block, so the blocks say more about a slice's size than the instructions do. A new routine is about 80 lines of C for 1 KB of 68000 code.

| Ticket | Routines | Instructions | Blocks | Same | Near | New | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 02 The frontier and frame 1 | 52 | 636 | 232 | 168 | 206 | 262 | 1 | 1 | 1 | 1 | 1 | 1 |
| 03 The HUD, text and the music's beat | 40 | 643 | 244 | 220 | 265 | 158 | 7 | 7 | 7 | 7 | 7 | 7 |
| 04 Loading | 32 | 638 | 232 | 320 | 160 | 158 | 704 | 704 | 704 | 704 | 81 | 704 |
| 05 The title, the story and the notes | 59 | 584 | 225 | 342 | 112 | 130 | 1519 | 854 | 854 | 854 | 776 | 928 |
| 06 The high scores and the first objects | 33 | 657 | 280 | 295 | 256 | 106 | 1738 | 1945 | 1946 | 1703 | 1084 | 2030 |
| 07 Setting up a level | 26 | 392 | 122 | 207 | 144 | 41 | 2235 | 2206 | 2198 | 1970 | 1342 | 2290 |
| 08 The players and a level's first frames | 31 | 835 | 269 | 395 | 177 | 263 | 2235 | 2270 | 2262 | 2034 | 1394 | 2354 |
| 09 Enemies that walk | 31 | 844 | 417 | 798 | 46 | 0 | 2235 | 2742 | 2742 | 2200 | 1394 | 2388 |
| 10 The rod and ladders | 21 | 591 | 157 | 254 | 70 | 267 | 3691 | 2875 | 2931 | 2706 | 1435 | 2388 |
| 11 Catching, smashing and dying | 25 | 723 | 336 | 656 | 6 | 61 | 3691 | 3210 | 3451 | 3535 | 1436 | 2552 |
| 12 The next level, lifts and throws | 27 | 518 | 237 | 337 | 158 | 23 | 14346 | end | end | 9451 | 1958 | 3126 |
| 13 The first boss | 34 | 716 | 338 | 594 | 116 | 6 | 14346 | end | end | 15309 | 1958 | 3126 |
| 14 The second boss | 18 | 370 | 159 | 313 | 26 | 31 | end | end | end | 19628 | 1958 | 3126 |
| 15 The third boss | 23 | 588 | 252 | 558 | 30 | 0 | end | end | end | 31551 | 1958 | 3126 |
| 16 The last boss's start, the ending and the names | 25 | 442 | 208 | 406 | 36 | 0 | end | end | end | end | 1958 | 3126 |
| 18 The EXTRA bonus | 22 | 342 | 129 | 239 | 94 | 9 | end | end | end | end | end | 7948 |
| 17 The other bonuses | 20 | 361 | 145 | 333 | 6 | 22 | end | end | end | end | end | 93161 |
| 19 The last boss, first half | 15 | 421 | 185 | 408 | 0 | 13 | end | end | end | end | end | 95258 |
| 20 The last boss, second half | 23 | 439 | 197 | 439 | 0 | 0 | end | end | end | end | end | end |
| 21 Coverage audit | 4 | 33 | 17 | 33 | 0 | 0 | | | | | | |
| 22 The release build | 23 | 389 | 139 | 0 | 0 | 389 | | | | | | |

The last six columns are the frame through which each run is in C, if the tickets before it are done. The ends are 18300, 3600, 3800, 37000, 6998 and 105364. 18 comes before 17, because `whole-game-p1` gets to the EXTRA bonus first. `attract` is the first 3,000 frames of `attract-loop`.

**Every slice needs only runs that exist.** The last master run, `two-players`, adds little (ticket 01), and none of them waits for it.

## What the game has

Read from its code, for the runs below.

- **40 levels**, `LevelIndex` 0 to 39. A boss stage comes after the 10th, 20th, 30th and 40th.
- **Pictures** at the start of a game, after the 2nd, 14th and 40th level, and when the last boss is beaten.
- **Two players.** The second one can join on the menu and in the first level, and not later.
- **Six kinds of bonus**, which smashed enemies leave behind while there are still flowers in the level. Which kind it is comes from the level's data.
- **EXTRA:** when all flowers are picked within the first 3,000 ticks, before the enemies hurry, other music plays for (70 − level) × 16 ticks, and enemies smashed in that time leave letters. All five of them give the bonus and a life.
- **A name** for 10,000 points or more, and then the high scores are written to the disk.
- **A cheat:** P, Help five times, P. From then on a player without lives goes on, and Space ends a level. P, Help, P turns it off again.
- **Escape** ends a game, **M** turns the music off and on, and **Del** writes the high scores to the disk.

## The runs

| Run | Kind | What it covers |
|---|---|---|
| `attract`, `attract-loop` | scripted, exist | the title, the high scores, the story and the four demos, without input |
| `one-player` | scripted, exists | a game with player 1 |
| `two-player` | scripted, exists | a game with both |
| `every-level` | scripted, exists | two players at random through all 40 levels, the four boss stages and the ending, with the cheat |
| `extra` | master, exists | the EXTRA bonus in a game with one player: all five letters and the scene |
| `whole-game-p1` | master, exists | the whole game with one player and the cheat: all 40 levels, the bonuses, the four bosses beaten by hand, the ending, and a name |
| `two-players` | master, ticket 01 | player 2 joining, one player hitting the other, one playing on after the other is out, and both names |

The Amiga port has 17 master runs. Here, `every-level` does most of what they were for. The scripted runs reach 8,416 of the 11,773 instructions. `every-level` alone has 8,192 of them, and each boss stage has a `SHOT`. `extra` adds 395. `whole-game-p1` has 10,352 on its own, and all runs together 10,979. With 71 games of random inputs added, all but 694 ran, and 388 of those are `DiskIo`. `two-players` is for what takes two people who mean to do it, such as the 26 for an enemy that hits the other player.

What they still leave out goes to differential tests, or into the list of dead code (ticket 21).

**Master runs may use the game's cheat.** The original has it, and it's typed like any other input, so it needs no tool. Without it, `whole-game-p1` would have needed all 40 levels and four bosses with the lives the game gives. What the cheat leaves out is losing the last life, so `two-players` goes without it.
