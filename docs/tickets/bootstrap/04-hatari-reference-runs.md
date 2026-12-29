# 04: Hatari reference runs

Status: ready-for-agent

**What to build:** The original can be played, recorded and replayed in Hatari from the entry point, and each run gives an input log and a packed reference (ADR 0007).

- mise tasks `hatari`, `record <run>` and `capture <run> [last frame]`, as in the arcade port. `capture` also plays a log that was written by hand.
- At the entry point, a debugger command file loads `out/`'s entry image from `$8` on and sets 50 Hz. Frame 1 is the first VBL handler after that.
- At the start of each frame's VBL handler (`$C820`), `capture` dumps all of memory, the palette, the screen address, the sound chip's registers and the CPU's registers. `trace.txt` has, for each frame, where the VBL found the original (PC, SP and the position in the frame), and the same for each byte of the joystick reply. `SHOT <frame>` lines in the log give screenshots.
- The input log has both raw bytes of the joystick reply for each frame, and the keys.
- A small library in `tools/` replaces Hatari's `rand` with a fixed sequence. It's loaded with `DYLD_INSERT_LIBRARIES` on macOS and `LD_PRELOAD` on Linux. Every task that starts Hatari uses it.
- Copy `tools/pack.c` and `tools/ref.{h,c}` from the arcade port.
- Every run works on a fresh copy of the disk image, because the game writes its high scores to the disk. Hatari puts what's written in a `.wd1772` file next to the image.

**What a trial on 2026-12-29 showed**, with Hatari 2.6.1 and the system ROM that comes with it:

- These options run it without a window, at about 1,200 frames a second: `--machine ste --memsize 0 --tos <file> --disk-a <file> --joy0 none --joy1 none --fast-forward on --confirm-quit off --run-vbls <n> --parse <command file>`, with `SDL_VIDEODRIVER=dummy` and `SDL_AUDIODRIVER=dummy`. `--memsize 0` is 512 KB. An empty `HOME` keeps the developer's own Hatari settings out.
- **Starting the game:** `b pc = $4eb4 :once :trace :file <file>`, and in that file `loadbin <entry image from $8 on> 8` and `w b $ff820a 2`. Not from `$0`: ticket 02 says why. The original gets to `$4EB4` about 950 VBLs after power-on, in the middle of a 60 Hz frame. So frame 1 doesn't start a whole frame after the entry point, and the port needs to know where it does.
- **It's only deterministic with the random numbers fixed.** Without that, 8 starts one after the other got to `$4EB4` between VBL 942 and 956, and runs from the same entry image differed later. Runs that start in the same second look identical, which hides it, so **a test for this has to start them at different times**. With a fixed `rand`, runs started 1.3 seconds apart had identical memory after 6,000 frames.
- Keep breakpoints few. When one command file set 16 of them, Hatari stopped in its debugger instead of going on. Why wasn't looked into.
- Don't filter Hatari's warnings out. A `Bus Error` with a PC in the game means that it has crashed.
- **Commands per frame:** a breakpoint with `:trace :quiet :file <file>` runs its commands and goes on. `savebin` can write to a named pipe. Dumping all of memory every frame that way runs at about 100 frames a second.
- **Hardware state:** `savebin <file> $ff8240 32` gives the palette, `info ym` the sound registers, `info video` the screen address, and `screenshot <file>` a picture. All work without a window. With `--statusbar off --borders off`, a screenshot is 640×400, with each pixel twice in both directions.
- **The joystick goes in at `$C4EC`**, right after the game has read a byte of the reply into `D0`: `r d0=$80` there is fire. It's reached twice a frame, for port 0 around line 80 to 85 and for port 1 around line 100 to 105, and the line changes from frame to frame. Port 1 is player 1.
- Writing the joystick to `$124DD` at the start of the handler doesn't work: the reply overwrites it later in the same frame.
- **Starting a game:** the title is there 800 frames after the entry point. Fire on port 1 for 8 frames from frame 850 starts a one-player game, and fire on both ports a two-player game. The first level is on screen by frame 2,600. `$1358C` and `$135DC` aren't zero for a player who's in, but the game also sets `$1358C` without any input later on.
- **A key** has to go in as the original's interrupt leaves it: the code as a word in `$124E0` and its bit in the map at `$124CA`, written at the start of the VBL handler. That's from reading the code and wasn't tried.

**To find out**, with the answers written in the comments:

1. Whether a game that's played live in Hatari's window replays to the same memory from its log. **The master runs depend on it.** If it doesn't, say what differs. The other way is to write the reference during the live play itself, which needs no replay.
2. Whether anything but the VBL handler reads the key map or the last key. If so, a key's exact time matters, and the trace needs it too.
3. Where a load's time shows. `DiskIo` (`$F518`) takes many frames, and the port needs to know how many (ticket 05).

**Blocked by:** 02 (Disk image to memory).

- [ ] `mise run capture` of a run without input, twice, started at different times, gives byte-identical references. So does a scripted one-player game.
- [ ] A run played with `mise run record` replays to its end, or question 1 says why it can't.
- [ ] The three questions are answered below.
- [ ] Everything but the input log stays under `work/`, and the disk image in `rom/` is unchanged after a run that saves a high score.
