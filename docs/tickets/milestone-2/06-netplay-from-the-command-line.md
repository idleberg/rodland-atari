# 06: Netplay from the command line

Status: ready-for-agent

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

- [ ] Two processes on one machine play the same inputs and have the same memory, also with a fifth of the packets lost. CI does this without a disk image, with the game in an empty memory.
- [ ] On each machine, the cursor keys with Shift and both gamepads play that machine's player, whatever the config says about the swap.
- [ ] A key such as P works from either machine, and for both.
- [ ] The joiner has the netplay host's high scores, and its own `hiscores.dat` is as it was. The netplay host's is saved.
- [ ] Each way to fail says why: the port is taken, the address isn't found, nobody answers, another disk image, another version.
- [ ] If one quits, the other stops with the reason within 5 seconds.
- [ ] Two games that have been made to differ stop on both sides, and name the frame.
- [ ] Without a network game, nothing waits and nothing is sent.
- [ ] Two machines play a level together over the network (for the developer to try).
- [ ] What every ticket has to do (`spec.md`).
