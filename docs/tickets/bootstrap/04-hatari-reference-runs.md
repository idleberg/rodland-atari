# 04: Hatari reference runs

Status: done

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

- [x] `mise run capture` of a run without input, twice, started at different times, gives byte-identical references. So does a scripted one-player game.
- [x] A run played with `mise run record` replays to its end, or question 1 says why it can't.
- [x] The three questions are answered below.
- [x] Everything but the input log stays under `work/`, and the disk image in `rom/` is unchanged after a run that saves a high score.

## Comments

**2026-12-29, implementation:** Two runs are in `tests/fixtures/`: `attract` without input, and `one-player`, a scripted game up to a few steps in the first level. Captured twice, seconds apart, each gave the same bytes. `tools/capture.c` has the formats of the log, the reference and the trace. All of this ran on macOS. On Linux, only the tests and the library were tried, in a container, and Hatari itself wasn't.

**The three questions:**

1. **A live run replays to the same memory, byte for byte**, trace included, but the last fix for that hasn't been tried in a real window yet (see below). Most of this was tested without one: a made-up player pressed the joystick and other keys at random moments, once at the Atari's own speed and twice as fast as Hatari goes, in runs of 1,467 to 2,538 frames. Memory was dumped during the play too, and compared. So a master run needs only its log. There's one condition:
   - **Any input while the disk starts can move the entry point**, and then no replay matches. A real window showed that: the mouse happened to move over it. In 18 disturbed starts, 15 still got to the entry point at the same cycle, and all of those replayed exactly for the 300 frames compared. The other 3 came at another cycle, so `capture` refused them. So `record` first starts the disk once without a window, which takes a second, and stops if the real start differs.
   - `capture` compares its trace with the one `record` wrote, and fails at the first frame that differs. So every master run is checked again.
   - **The first whole run from a real window didn't replay.** It had 5,871 frames, sound, and a few key presses, and parted from its replay at frame 2,179, before the first key. Something besides Hatari had called `rand` and used up one number of the fixed sequence. In a replay with one extra number used up at that point, all 5,871 frames matched. macOS's window libraries import `rand`, and without a window nothing but Hatari called it. So `tools/fixrand.c` now gives the sequence only to Hatari's own calls. With another library calling `rand` at random moments, the replay of 1,500 frames was the same as without it, and with the old `fixrand` it wasn't.
   - **Still to do, by hand:** `mise run record check`, play for a few minutes, close the window, then `mise run capture check`. If it ends without an error, tick the box above and delete `tests/fixtures/check.log`.
2. **One routine besides `VblKeyCommands` reads the last key**, and none besides `ReadJoysticks` reads the key map. Both of those run only in the VBL handler. The one is at `$E11C`, in an object on the high-score screen, and from the code, Space makes it fall. It's a task in the VBL list, which runs after `VblKeyCommands` has cleared the key, so it only sees a key whose interrupt comes while the handler runs. So the exact time matters, and the trace has it. A loop at `$EEA8` also plays a sound for each key, but nothing seems to start it.
3. **A load shows in the PC.** Every VBL during one finds the original between `$F518` and `$FA21`, from the frame after the call to the frame of the return. But two calls often follow each other in one frame, such as a read and then the motor going off, and the PCs don't say where the first one ended. So the trace also has a `DISK` entry where `DiskIo` returns.

**What differs from the description above:**

- **Keys aren't written to memory, but pressed in Hatari** through its command FIFO, because of question 2. They arrive through the game's own interrupt, at the same cycle as when played live.
- Hatari does what's in the FIFO within the frame, not at the next VBL. The first version sent keys a frame ahead, and they arrived a frame early.
- The FIFO also takes debugger commands, so screenshots and quitting go through it too. `SHOT n` gives the picture that frame n - 1 showed. It matched the memory and the screen address of dump n - 1.
- The dumps go to Hatari's stderr, next to the text, and not to a named pipe. Since a pipe holds less than a dump, Hatari waits until `capture` has read it, and that's what keeps the two in step.

For later tickets:

- **Frame 1 is short.** The original gets to the entry point in the middle of a frame, with a VBL already pending, so frame 1's handler starts 7,556 cycles after it. Frame 2's starts 114,100 cycles after frame 1's, not 160,256, because that frame keeps its 60 Hz length.
- With the fixed random numbers, the entry point comes at VBL 939, cycle 13,028. That depends on Hatari's version, the system ROM and the sequence in `tools/fixrand.c`, so changing that sequence makes every recorded log useless.
- `DiskIo`'s operation is the low byte of `D3`: 0 reads, 1 writes, 2 formats a track. The high scores are sector `$31F`.
- **DEL (`$53`) on the loading screen writes the high scores to the disk**, with no game needed: `KEY 100 53` does it. A game over with 10,000 points does too. Hatari writes the `.wd1772` file when it quits. The disk image in `rom/` had the same SHA-256 after both.
- A frame is 524,404 bytes unpacked and about 1.1 KB packed, and `capture` does about 90 a second. An hour of play would take about 33 minutes and 200 MB.

**2026-12-30, while slicing milestone 1:** A run recorded with many keys in it didn't replay. `record` logged a key in the frame in which it reached the game, but it gets there about 10,000 cycles after Hatari sees it, which can be a frame later. Hatari also looks for keys up to twice in a frame, and a replay only presses them at the first time. So between 1% and 6% of the keys made a replay differ.

`tools/fixrand.c` now lets a key in only at the first look of a frame while recording, and `capture` logs it with that frame (ADR 0007). What's pressed or moved while the disk starts waits for the game, so the start can't be disturbed that way any more.

**What was tested:** `mise run record` as it is, at the Atari's own speed, with made-up keys and mouse movement but without a real window. 3,073 frames with about 800 key presses and releases replayed exactly, and parity passes on them. Two joysticks played at random through 40 levels do too (`every-level`).

**What wasn't:** a person at a real window, a gamepad, and Linux. So the box above is still open, and the first master run will close it.

**2026-12-30, the first run played in a real window:** 6,998 frames with 14 key presses and releases replay exactly. `capture` had said that they differ, at the last frame, because closing the window cuts that one short. It leaves that frame out of the comparison now. The run led to three fixes in the port (ticket 08's last comment) and has the EXTRA bonus, so it stays, as `extra`. A gamepad and Linux are still untried.
