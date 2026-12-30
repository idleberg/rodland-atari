# 01: Record the master runs

Status: ready-for-human

**What to do:** Play one run in Hatari, `whole-game`. Losing a life or a slip doesn't matter. Only what's on the list does, and the order inside each part is free.

The EXTRA bonus isn't on it, because the run `extra` has it already.

**First a game with one player, with the cheat:**

- [ ] Skip through the levels with N. In the 3rd, 4th, 6th, 12th and 17th level, play first: smash enemies while there are still flowers. They leave a different bonus in each of the five. Take it, and use it if it's a weapon. Two or three from each level are enough.
- [ ] A boss stage comes after the 10th, 20th, 30th and 40th level. Beat each of the four bosses by hand, not with N.
- [ ] The last boss changes its form several times. Let it live for a little in each one, so that it gets to use what it has.
- [ ] Watch the ending, with its picture, up to the game over, and enter a name.

**Then a game with two players, without the cheat:**

- [ ] Start with player 1 only, and turn the cheat off if it's still on. Player 2 joins with fire in the first level. Later ones don't let anybody in.
- [ ] Smash an enemy so that it hits the other player, once each way. The other one has to stand behind the one who smashes, two or three steps away.
- [ ] Let one player lose all lives while the other plays on for a level. Then the other one loses theirs.
- [ ] Both have 10,000 points at the end, so that both enter a name. That writes the high scores to Hatari's copy of the disk.

**It can also be two runs:** close the window after the first game's name, and record the other game as `two-players`. Each is quicker to replay then, and a problem in one doesn't hold up the other.

## How to record

- **`mise run record <run>`** opens Hatari. It starts the disk once without a window first, which takes a second. What you press before the game is there waits for it, and so does closing the window.
- **Close the window to end the run.** Leave Hatari's own shortcuts alone (F11, F12, Cmd with a key), because they aren't in the log.

| | Player 1 | Player 2 |
|---|---|---|
| Move | cursor keys | W, A, S, D |
| Fire | Space | Shift |

- **A gamepad:** `mise run record <run> -- --joy1 real` for player 1. For both, `-- --joy0 real --joy1 real`. Neither has been tried yet.
- **The cheat:** P, then H five times, then P. H is the Atari's Help key here. After that, a player without lives goes on, and **N** ends the level (the Atari's Space). To turn it off: P, H, P.
- **While player 2 holds Shift, player 1's keys don't work**, and the cursor keys move player 2 instead. That's Hatari's doing. So with both on the keyboard, let go of Shift before player 1 moves, or use a gamepad.
- P is the pause, M turns the music off and on, and Escape ends the game.

Then:

1. `mise run capture <run>` plays the log into Hatari again without a window, about 90 frames a second, so ten minutes of play take under six.
2. `mise run parity <run>` compares the port with it.

**When something goes wrong:**

- **A bad take:** `record` doesn't overwrite a log. Delete `tests/fixtures/<run>.log` and record it again.
- **`capture` says that the replay differs from what was recorded:** keep the log and `work/recorded/<run>.txt`, and say so in the comments with the frame that it names. The run can't be used, and it's a bug.
- **`parity` fails:** the run is good, and the port is wrong. Keep the log.
- **Something from the list is missing:** record a short run with only that, under another name.

- [ ] The log is in `tests/fixtures/`, and `mise run capture` ends without an error.
- [ ] `mise run parity` passes on it.
- [ ] Tickets 17, 19 and 20 have their frames, or are split.

## Comments

**2026-12-30:** The developer allows the cheat, and asked whether one run can do instead of the three planned at first (`bosses`, `bonuses` and `two-players`). It can. The first run they played has the whole EXTRA bonus, so it stays, as `extra`.
