# Rod-Land Atari ST port

A native port of the Atari ST version of Rod-Land, translated routine by routine from the original 68000 program. Terms follow the arcade and Amiga ports' where the concept is the same.

## Language

### Machine

**Disk image**:
The player's file with the game's disk on it, `.stx`. The port needs nothing else of the game.
_Avoid_: ROM, dump, any word for where it came from

**System ROM**:
The Atari's own ROM. It isn't part of the game, and the port doesn't need it: none of its code runs after the entry point. Only the reference uses it, to start the disk.
_Avoid_: the ROM (alone), TOS (except in names, such as `TOS_ROM`), BIOS

**Pack**:
One compressed unit on the disk. There are 46, in the Amiga version's format.
_Avoid_: blob, file, chunk

**Main program**:
The first pack: the game's code and data, unpacked to `$1000`.
_Avoid_: main image, executable

**Entry point**:
`MainInit`, at `$4EB4`: the first instruction after the disk's own loader and its check. The port starts there, and so does every reference run.
_Avoid_: boot, start (alone)

**Entry image**:
All 512 KB of memory as the port builds it from the disk image for the entry point, except `$0`–`$7`, where the Atari shows its system ROM. The port and the reference both start from it.
_Avoid_: snapshot, boot state

**Vars**:
The game's variables, `$17B6` bytes at `$12470`. `A6` always points there.
_Avoid_: globals, work RAM

**Keyboard controller**:
The chip in the keyboard that reads the keys and both joysticks, and sends them to the CPU as bytes.
_Avoid_: IKBD (except in names), ACIA

**Joystick reply**:
What the keyboard controller sends back when the VBL handler asks for the joysticks. It arrives later in the same frame, so the main list can see a joystick change in the middle of a frame.
_Avoid_: input packet

**Palette split**:
A palette change at a given line of the picture, made by the Timer B handler.
_Avoid_: raster, copper (the Amiga's)

### Time

**Frame**:
One vertical blank to the next at 50 Hz: 160,256 CPU cycles, about 50.05 per second, counted from 1 at the entry point. Frames always advance, whether or not the game keeps up.
_Avoid_: tick, VBL count

**Tick**:
One run of the VBL task list, which is one step of the game. Normally one per frame.
_Avoid_: frame, step

**Catch-up tick**:
A tick that the VBL handler runs with drawing off, right after another one, so the game keeps its speed and drops pictures. It does that when a frame took too long, and in a level it does it every second frame, because the game only draws every second one there.
_Avoid_: skipped frame, frame drop

**Task**:
One coroutine in the game's cooperative scheduler, with its own stack. It's in one of three lists: the VBL list, run once per tick; the frame list, run once per frame, even while a tick is still running; or the main list, which runs in the time that's left.
_Avoid_: thread, process, job

**Load**:
One read from the disk by the game. The task that asked for it waits, and frames keep passing.
_Avoid_: disk access, loading screen

**Charge**:
The original's cycles for one basic block, added to the clock by the translated code when it enters the block. Code still on Musashi is timed by Musashi instead.
_Avoid_: cost, tick

### Verification

**Master run**:
A play of the original in Hatari, with the game's own cheat or without it, recorded as an input log and replayed to produce its reference dumps. Each one is named for what it covers.
_Avoid_: recording, session, playthrough

**Scripted run**:
A run whose input log was written by hand, or by a program with random inputs, and played into Hatari. It's for what doesn't need a person at the controls.
_Avoid_: test run, demo (the game has its own)

**Input log**:
The port's own record of a run's inputs: both bytes of the joystick reply for each frame, and the keys. Those of the master runs and the scripted runs are committed.
_Avoid_: recording, replay file

**Session log**:
The input log that the shell writes of every game that's played in the window, but not of a replay: `last-session.log`, or `stop-<date>-<time>.log` if the game stopped. In a network game, each peer writes one, `net-host.log` or `net-join.log`, or `stop-host-` and `stop-join-<date>-<time>.log`. Never committed.
_Avoid_: recording, save, crash log

**Reference dump**:
The original's memory and hardware state at the start of one frame's VBL handler, taken in Hatari and used as ground truth.
_Avoid_: RAM dump, snapshot

**Trace**:
The part of a reference that says when things happened: for each frame, the PC that its interrupts found the original at, and where each load in it ended.
_Avoid_: log (that's the inputs)

**Parity**:
The port's state matches the reference for the same input log, frame for frame.
_Avoid_: accuracy, correctness

**Parity mask**:
Memory left out of a parity compare because the port can't match it, such as the dead stack below each stack pointer.
_Avoid_: ignore list, exclusions

**Settled frame**:
A frame whose VBL found the original between two task steps or waiting for a load, and not in the middle of a computation. Only settled frames are compared for parity.
_Avoid_: stable frame, clean frame

**Sync**:
In parity, the reference's trace overriding the port's clock on where an interrupt lands.
_Avoid_: sync point (the Amiga port's term, for fixed addresses only)

**C frontier**:
The last frame of a run through which Musashi ran none of the game: everything up to it ran as translated C. `parity` reports it per run, and each translation slice moves it on.
_Avoid_: progress, coverage

**Model miss**:
An interrupt that the port's own clock would have placed somewhere else than the trace, as parity reports it. Misses don't fail parity. The ones that matter change how many ticks a frame gets, and parity counts them apart.
_Avoid_: desync, drift

### Shell

**Host**:
What the translated game runs on in place of the Atari. There are two, and a program has one of them: the hybrid, which runs untranslated code on Musashi, and the release build's, which has nothing of the original. It has nothing to do with the netplay host.
_Avoid_: platform, backend, runtime

**Shell**:
The program around the game that the player sees: the window, input and audio.
_Avoid_: frontend

**Launch screen**:
What the shell shows before the game starts, in the look of the game's high scores. It has PLAY, NETPLAY, OPTIONS and QUIT. It's the port's own, and the game's clock only starts after it.
_Avoid_: menu, title screen (the game has its own), launcher (except in names)

**Swap**:
The choice in OPTIONS that gives player 1 the keyboard and the second gamepad, and player 2 the first gamepad. Without it, it's the other way round. The game doesn't know of it: an input log has the joysticks as the game gets them.
_Avoid_: controls, key bindings, mapping

### Netplay

**Netplay host**:
The peer that waits for the other one, with HOST A GAME on the launch screen or with `--host`. It's player 1, picks the input delay, and both play with its high scores. Players only see it called the host.
_Avoid_: host (alone, in the docs and the code: that's what the game runs on), server

**Joiner**:
The peer that connects to the netplay host, with JOIN A GAME on the launch screen or with `--join`. It's player 2.
_Avoid_: client, guest

**Peer**:
Either of the two machines in a network game, as the other one sees it. Players see it called the other player.
_Avoid_: remote, opponent

**Input delay**:
How many frames after it was read an input is played, on both machines. It gives the input time to reach the other peer, and it's the same for the whole game.
_Avoid_: lag, latency, ping

**Parted**:
Two games that should be the same and no longer are: the peers of a network game with different memory at the same frame, or a replay and the game it was recorded from.
_Avoid_: desync, drift, diverged
