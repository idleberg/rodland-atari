# 07: A playable window

Status: ready-for-agent

**What to build:** `mise run play-dev` plays the game in a window, on the hybrid, with picture, sound, keyboard and two gamepads. It has no menu, launch screen or options: those come after parity.

- `src/video.c` draws 320×200 from the bitplanes and the palette, with the palette splits (ADR 0004). `parity` compares its picture with Hatari's at each `SHOT` frame, pixel for pixel. Hatari's has each pixel twice in both directions (ticket 04).
- The sound chip is ymfm's `ym2149`, from the arcade port's pin, behind a C interface like its `src/ym.cpp`. It runs at 2 MHz and gets the game's register writes at their time in the frame. ymfm is BSD-3, so it goes in `THIRD-PARTY-NOTICES.txt` once a release build includes it.
- `src/shell.c`, `src/audio.c` and `src/main.c`, cut down from the arcade port: a scaled window, fullscreen on F11 and Alt+Enter, and the audio device as the clock.
- The keyboard goes to the Atari's keys, so the game's own keys work as they are. The first gamepad is the joystick in port 1, player 1's. The second is port 0, player 2's.
- The disk image is found as the arcade port finds its ROM: command line, `RODLAND_DISK`, the remembered path, then a file dialog.
- High scores that the game writes to the disk are kept in memory only. The player's file is never written to.
- Write the ADR for the shell and its pacing, after the arcade port's 0012 and 0013.

**Blocked by:** 06 (One and two player games match).

- [ ] The pictures match Hatari's at the title, a story page and a level, and at a frame with a palette split.
- [ ] They match at a boss. A scripted run may not get that far. If so, this moves to the first master run that has one, and ticket 09 says which.
- [ ] A game can be played with the keyboard and with two gamepads.
- [ ] The developer has listened to it next to Hatari and it sounds the same.
- [ ] It keeps the original's speed over 10 minutes, with no gaps in the sound.
