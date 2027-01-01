# 03: Replay a game from its input log

Status: ready-for-agent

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

- [ ] A game that's recorded and then replayed has the same memory where the log ends, by `--hash-at-end`. That includes keys, and a load.
- [ ] When the log runs out, the player has the controls.
- [ ] A log that's missing or can't be read is an error that names the reason, and the port exits.
- [ ] When the game stops, the picture stays, the reason is readable over it, and there's a `stop-` log whose replay stops at the same frame.
- [ ] `--log` and `--no-hiscores` leave `hiscores.dat` alone, also if the game writes its high scores.
- [ ] Wrong flags print the usage and exit with 2.
- [ ] `last-session.log` can be replayed without being replaced by that.
- [ ] `GLOSSARY.md` has the session log.
- [ ] What every ticket has to do (`spec.md`).
