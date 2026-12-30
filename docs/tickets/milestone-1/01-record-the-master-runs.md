# 01: Record the master runs

Status: ready-for-human

**What to do:** Play one more run in Hatari, `two-players`. No slice waits for it. Losing a life or a slip doesn't matter. Only what's on the list does.

**Done:** `extra` has the EXTRA bonus. `whole-game-p1` has a game with one player and the cheat: all 40 levels played by hand, every bonus, the four bosses beaten, the last one in all its forms, the ending, and a name.

**`two-players`**, without the cheat:

- [ ] Start with player 1 only. Player 2 joins with fire in the first level. Later ones don't let anybody in.
- [ ] Smash an enemy so that it hits the other player, once each way. The other one has to stand behind the one who smashes, two or three steps away.
- [ ] Let one player lose all lives while the other plays on for a level. Then the other one loses theirs.
- [ ] Both have 10,000 points at the end, so that both enter a name. That writes the high scores to Hatari's copy of the disk.

## How to record

- **`mise run record <run>`** opens Hatari. It starts the disk once without a window first, which takes a second. What you press before the game is there waits for it, and so does closing the window.
- **Close the window to end the run.** Leave Hatari's own shortcuts alone (F11, F12, Cmd with a key), because they aren't in the log.

| | Player 1 | Player 2 |
|---|---|---|
| Move | cursor keys | W, A, S, D |
| Fire | Left Shift | Right Shift |

- **A gamepad:** `mise run record <run> -- --joy1 real` for player 1. For both, `-- --joy0 real --joy1 real`. Neither has been tried yet.
- **The cheat:** while a level is being played, press P, tap H exactly five times, and press P again. H is the Atari's Help key here. A `#` blinks in the panel on the right as long as it's on. Then a player without lives goes on, and **N** or Space ends the level, but not during a pause. To turn it off: P, H, P.
- P is the pause, M turns the music off and on, and Escape ends the game.

Then:

1. `mise run capture <run>` plays the log into Hatari again without a window, about 90 frames a second, so ten minutes of play take under six.
2. `mise run parity <run>` compares the port with it.

**When something goes wrong:**

- **A bad take:** `record` doesn't overwrite a log. Delete `tests/fixtures/<run>.log` and record it again.
- **`capture` says that the replay differs from what was recorded:** keep the log and `work/recorded/<run>.txt`, and say so in the comments with the frame that it names. The run can't be used, and it's a bug.
- **`parity` fails:** the run is good, and the port is wrong. Keep the log.
- **Something from the list is missing:** record a short run with only that, under another name.

- [x] `mise run capture` and `mise run parity` pass on `extra` and `whole-game-p1`.
- [ ] They pass on `two-players`.
- [x] Tickets 17 to 20 have their frames.

## Comments

**2026-12-30:** The developer allows the cheat, and asked whether one run can do instead of the three planned at first (`bosses`, `bonuses` and `two-players`). It can. The first run they played has the whole EXTRA bonus, so it stays, as `extra`.

**2026-12-30, `whole-game-p1`:** 105,364 frames, 35 minutes of play, with player 1 on the cursor keys and Left Shift. The cheat was on, but no level was skipped with it. The replay is exact. Parity first failed on it at frames 3,889, 10,361 and 32,738, each time over something that C leaves behind (the last comment of ticket 08 of `bootstrap`). Capturing it takes 19 minutes, and parity two and a half.
