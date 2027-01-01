# 06: Netplay from the command line

Status: ready-for-human

**What to build:** Two players play one game on two machines. One starts `rodland --host`, the other `rodland --join <address>`. The netplay host is player 1 and the joiner player 2, and every keyboard and gamepad on a machine plays that machine's player. It has the options and the rules of the Amiga port, and its code can be copied for most of it, with its tests.

- **Delay-based lockstep.** Both machines run the whole game and only send inputs, one for each frame. An input is played a fixed number of frames after it was read, on both machines. If the other one's isn't there in time, the game waits. That works because the game's state depends on nothing but the disk image and the inputs.
- **The delay:** the netplay host measures the connection for 2 seconds and picks it, or `--delay` sets it, from 0 to 30 frames. Both print it.
- **The port** is UDP 7777, or the one given. Names, IPv4 and IPv6 addresses all work.
- **The same disk image:** the two compare a hash of the packs, and not of the file, because files can differ where it doesn't matter. Another one is turned away with the reason, and so is another version of netplay. The netplay host waits on for somebody else.
- **The Amiga port is turned away too.** This port has a number of its own at the start of its messages.
- **High scores:** the joiner starts with the netplay host's, which come with the handshake (`spec.md` has the table). Both games have to start with the same memory.
- **How it ends:** if the other one quits, is silent for 5 seconds, or the two games have parted, the game stops and shows why, as in 03. To notice the last one, the two compare a hash of the memory every 50 frames.
- **The input logs** are `net-host.log` and `net-join.log`, and `stop-host-` and `stop-join-` after a stop, so two games on one machine keep both.
- **While it waits** for the other one, the window still reacts, and can be closed.
- **At the end** it prints how often and how long it had to wait.
- **On a Mac** it says so if AWDL is on, and the README or a page of known issues has what to do about it, as in the Amiga port.
- `RODLAND_NET_DROP=<percent>` loses that many packets on purpose, for tests.

**"Host" is taken.** In `GLOSSARY.md` it's what the translated game runs on. So this one is the "netplay host" in the docs and in the code, next to "joiner", "peer" and "input delay". Players just see `--host` and "the host".

It gets an ADR, after the Amiga port's 0017.

**Blocked by:** 01 (The cursor keys and Shift are player 2's joystick), 03 (Replay a game from its input log), which has the flags, the session log and what a stop looks like.

- [x] Two processes on one machine play the same inputs and have the same memory, also with a fifth of the packets lost. CI does this without a disk image, with the game in an empty memory.
- [x] On each machine, the cursor keys with Shift and both gamepads play that machine's player, whatever the config says about the swap.
- [x] A key such as P works from either machine, and for both.
- [x] The joiner has the netplay host's high scores, and its own `hiscores.dat` is as it was. The netplay host's is saved.
- [x] Each way to fail says why: the port is taken, the address isn't found, nobody answers, another disk image, another version.
- [x] If one quits, the other stops with the reason within 5 seconds.
- [x] Two games that have been made to differ stop on both sides, and name the frame.
- [x] Without a network game, nothing waits and nothing is sent.
- [ ] Two machines play a level together over the network (for the developer to try).
- [ ] What every ticket has to do (`spec.md`).

## Comments

**2027-01-01:** The connection is `src/net.c`, from the Amiga port, and the shell's side of it is in `src/shell.c`. ADR 0011 has the design. `shell_play` takes an open connection and waits for the other player itself, unless they're connected already, so 07 can hand it one from the launch screen.

**What's left is for a human:** CI on all systems, and a level played between two machines. Nobody has looked at the waiting message in a real window yet, either.

**What's different from the Amiga port:**

- Lockstep counts the game's frames, because a load doesn't run many of them at once here.
- Whoever ends the game tells the other one why. So both name the same frame if the two have parted, and the same reason if the game itself stops. In the Amiga port, the second one may just see that its peer has left.
- On macOS, a port that another program has over IPv4 only counts as taken. The system would let the netplay host have it over IPv6, and then nobody gets through over IPv4. The Amiga port has that problem.
- A joiner that leaves while the netplay host is still measuring makes room for another one.
- A netplay host with more than one address, such as Wi-Fi and a cable, may answer from another one than the player gave. The joiner takes that answer. The Amiga port drops it, and says that there's no answer. If a firewall or NAT in front of the joiner blocks such an answer, it still fails.
- A joiner with another disk image or version is told so during a game too, and not only before it.
- A joiner from the Amiga port is told that this is the Atari ST port, and the other way round.
- `--join` doesn't go with `--no-hiscores`, as in the spec's usage.

**The hash of the packs is over whole sectors,** up to `$5B000`, because the game loads those, and what's left after a pack gets into its memory. It isn't all zeros.

**What's tested where:** everything but the high score files, the command line up to the game, and a level with both players needs no disk image, so CI has it. Two processes play the same inputs, with every packet and with a fifth of them lost, and have the same memory and the same input log.

**Tried by hand,** with SDL's dummy drivers on one machine: two release builds at their normal speed played 920 frames without one wait. Then the joiner was killed, and the netplay host stopped after 5 seconds with the reason.

**Dragging the window on Windows** holds up the whole program. If that takes more than 5 seconds, the other player's game gives up. The Amiga port has the same limit.
