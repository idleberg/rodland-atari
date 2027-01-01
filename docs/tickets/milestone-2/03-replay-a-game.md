# 03: Replay a game from its input log

Status: ready-for-human

**What to build:** The port writes down the inputs of every game as an input log, and `--log <input log>` plays one in the window. When the log runs out, the player goes on from there. If the game can't go on, its last picture stays in the window with the reason over it. Today the window just closes.

- **The format** is the one that the recorded runs have. So a log from the port works with the tools too, and theirs with the port.
- **Where it goes:** next to the config, as `last-session.log`, which the next game replaces. If the game stops, it's `stop-<date>-<time>.log`, which nothing replaces.
- **A replay isn't recorded**, not even once its log has run out.
- **`--hash-at-end`** prints the frame and a hash of the game's memory where the log ran out, or where the game stopped before that. Two builds can be compared with it. It only goes with `--log`.
- **`--no-hiscores`**, and the high scores in a replay: see the table in `spec.md`.
- **Ctrl+Q** quits, as on the Amiga port. Escape is still the game's own key.
- **After a stop** there's no sound, and closing the window or Ctrl+Q quits.

Two limits, which the README should name:

- **A log that was recorded in Hatari can part from its run.** Loads don't take exactly as long on the port's own clock, so later inputs come at other moments. Parity has the reference's times for that, and the game in the window doesn't. A log from the port itself has no such problem.
- **A replay starts with the disk image's own high scores.** If the game was played with others, the two can part where a name is entered.

**Blocked by:** None (can start immediately).

- [x] A game that's recorded and then replayed has the same memory where the log ends, by `--hash-at-end`. That includes keys, and a load.
- [x] When the log runs out, the player has the controls.
- [x] A log that's missing or can't be read is an error that names the reason, and the port exits.
- [x] When the game stops, the picture stays, the reason is readable over it, and there's a `stop-` log whose replay stops at the same frame.
- [x] `--log` and `--no-hiscores` leave `hiscores.dat` alone, also if the game writes its high scores.
- [x] Wrong flags print the usage and exit with 2.
- [x] `last-session.log` can be replayed without being replaced by that.
- [x] `GLOSSARY.md` has the session log.
- [ ] What every ticket has to do (`spec.md`).

## Comments

**2027-01-01:** The program is `shell_main` in `src/shell.c` now, and a game is `shell_play`, so the tests can run both. `src/inputlog.c` reads, plays and writes the logs. `mise run test`'s 41 tests pass on macOS. What's left is for a human: CI on all systems.

**What's tested where:** recording, replaying, the hand-over to the player, bad logs, a stop and wrong flags need no disk image, so CI has them. They play in an empty memory, where the game goes on loading. With the disk image, a game of 3,800 frames up to a pause in the first level is replayed from the command line, and `hiscores.dat` is as it was.

**Tried by hand:** a log from the port went through `mise run capture` and `mise run parity`, and all 3,800 frames match. The release build and the development build print the same hash for it. The port plays `one-player.log` to its end. Nobody has looked at a stop in a real window or listened to one yet, only at a picture of it from SDL's dummy driver.

**A stop's log ends a frame after the stop:** if the game stops in frame 51, its END is 52. Frame 51's inputs are in the log that way, and a replay stops before the log has run out.

**A game that's killed leaves no log,** because it's only written when the game is over. That includes Ctrl+C in the terminal.
