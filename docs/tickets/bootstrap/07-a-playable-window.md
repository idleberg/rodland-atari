# 07: A playable window

Status: ready-for-human

**What to build:** `mise run play-dev` plays the game in a window, on the hybrid, with picture, sound, keyboard and two gamepads. It has no menu, launch screen or options: those come after parity.

- `src/video.c` draws 320×200 from the bitplanes and the palette, with the palette splits (ADR 0004). `parity` compares its picture with Hatari's at each `SHOT` frame, pixel for pixel. Hatari's has each pixel twice in both directions (ticket 04).
- The sound chip is ymfm's `ym2149`, from the arcade port's pin, behind a C interface like its `src/ym.cpp`. It runs at 2 MHz and gets the game's register writes at their time in the frame. ymfm is BSD-3, so it goes in `THIRD-PARTY-NOTICES.txt` once a release build includes it.
- `src/shell.c`, `src/audio.c` and `src/main.c`, cut down from the arcade port: a scaled window, fullscreen on F11 and Alt+Enter, and the audio device as the clock.
- The keyboard goes to the Atari's keys, so the game's own keys work as they are. The first gamepad is the joystick in port 1, player 1's. The second is port 0, player 2's.
- The disk image is found as the arcade port finds its ROM: command line, `RODLAND_DISK`, the remembered path, then a file dialog.
- High scores that the game writes to the disk are kept in memory only. The player's file is never written to.
- Write the ADR for the shell and its pacing, after the arcade port's 0012 and 0013.

**Blocked by:** 06 (One and two player games match).

- [x] The pictures match Hatari's at the title, a story page and a level, and at a frame with a palette split.
- [x] They match at a boss. A scripted run may not get that far. If so, this moves to the first master run that has one, and ticket 09 says which.
- [ ] A game can be played with the keyboard and with two gamepads.
- [ ] The developer has listened to it next to Hatari and it sounds the same.
- [ ] It keeps the original's speed over 10 minutes, with no gaps in the sound.

## Comments

**2026-12-30, implementation:** `mise run play-dev` plays the game. Three things are left:

- **Play it for 10 minutes** with the keyboard and with two gamepads, and look at the terminal: the port writes a line there for each gap in the sound. The tests start one- and two-player games with key events and SDL's virtual gamepads, but nobody has held a real one yet.
- **Listen to it** next to Hatari: `mise run play-dev`, and `mise run hatari`.
- **The boss** has to wait for a master run. No run gets to one: in `attract-loop` the game never makes the second screen that a boss has. Ticket 09 already asks for a run with one, and that run's log needs a `SHOT` there.

**The pictures.** `parity` compares every `SHOT` in a log. `attract` now has the title (800), the high scores (1900) and a page of the story (2700), and the two games have the level. The title and the story have the game's two palette splits. Taking the splits out makes `parity` fail at the title.

Beyond those, 1,823 pictures of the attract mode and a two-player game were compared once: every tenth frame, and each one whose VBL handler started late. All are the same to the pixel. To get there:

- **`capture` had to be corrected.** Hatari looks into its command FIFO on a timer of its own, a little shorter than a frame. So if a frame's VBL handler started late, its screenshot could be taken a frame too late. `SHOT` now goes through a command file, `shot.ini`, right at the VBL. `shot_2894` of `one-player` was one of those, so **references from before this have to be captured again**. Their memory and traces stay the same to the byte.
- Hatari draws a light into the picture while the disk is read. `--drive-led off` turns it off.
- The bitplanes are kept line by line too, and not only the palette (ADR 0004). One picture in the 1,823 needs that.

**The sound** was measured against Hatari's own recording of `one-player`, 70 seconds with music and effects:

- In every third of an octave from 40 Hz to 16 kHz, the port is within 0.6 dB of Hatari on average, and as loud overall to 0.3 dB. In a single moment and band, it's typically 0.5 dB off.
- **The Atari ties the chip's three voices together**, so at full volume two are 1.5 times as loud as one, and three 1.9 times. ymfm leaves that to its host, so it's in `src/ym.cpp`. Just adding them up was 0.7 dB off.
- The wave itself isn't the same (a correlation of 0.8). The likely reason, not tested, is that on the Atari the voices have been running since it was switched on, and the port starts them at the entry point.

**The speed.** Three runs of 11 minutes, with the sound on the real device but muted, and without a window:

- The game runs at the original's speed, to 0.002% in the two runs without gaps.
- **One of the three had two gaps**, on a machine that was busier than in the other two. They were at frames that another run got through, so it isn't a slow spot in the game. That run had priority 31, which macOS gives a program without a window. `rodland_dev` in its window gets 46. A run at 46 had no gap and no frame over 33 ms, but nor did one at 31 next to it, on a quieter machine. So the low priority is likely the cause, but that isn't shown.
- If a real game has gaps, `QUEUED` in `src/audio.c` is the number to raise. Each one more is 20 ms more delay.

For later tickets:

- **There's no `rodland` target for now**, and no `mise run play`. The release build comes back when nothing calls Musashi, as it did in the arcade port. `src/Info.plist.in` waits for it.
- ymfm isn't in `THIRD-PARTY-NOTICES.txt` yet, because no release build includes it. Neither is MAME, whose resistances `src/ym.cpp` has.
- The host and the shell take turns, a frame each (ADR 0010). So a release host needs `host_init`, `host_run`, `Picture`, `PsgHook`, `Joystick` and `Key`, and nothing else for the shell.
- A key pressed at the same time as another comes a frame later, because `Key` holds one.

**2026-12-30, while slicing milestone 1:** The picture matches at a boss, and no master run was needed for it. `every-level` is a new scripted run through all 40 levels with nine `SHOT`s, and `parity` matches all of them. 10000 is the first boss, with its second screen. 17850, 25050 and 32700 are in the other three boss stages, where the boss itself isn't always in the picture. The rest are three loading screens, the game over and the high scores.
