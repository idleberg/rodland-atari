# 07: Netplay from the launch screen

Status: ready-for-agent

**What to build:** NETPLAY on the launch screen hosts or joins a game without the command line, as in the Amiga port.

- **HOST A GAME** has PORT, DELAY and START. DELAY is AUTO or 1 to 30 frames, and left and right change it. START is picked at first, so Return twice is enough to host with the defaults.
- **JOIN A GAME** has HOST, PORT and START, and begins with HOST.
- **Fields** take what's typed or pasted, as far as they can hold it, and Backspace. An address with its port, pasted into HOST, fills both. That includes an IPv6 address in brackets. If an address is too long for its line, its end is shown.
- **A line below** says what the picked field is for, in white and grey. For a delay set by hand, it has the milliseconds.
- **After START** it says that it's waiting for a player, or connecting. Escape or the east button goes back.
- **What goes wrong before the game starts** is shown in red on the form, with the fields as they were: a port or an address that can't be right, a port that's taken, nobody answering, another disk image.
- Once connected, it's the same as with `--host` and `--join`, which skip the launch screen.

**Blocked by:** 04 (A launch screen with PLAY and QUIT), 06 (Netplay from the command line).

- [ ] Two processes on one machine, one hosting and one joining from the launch screen, start the same game. So do one from the launch screen and one from the command line.
- [ ] Each of the errors above comes back to the form in red, and START works again after it's corrected.
- [ ] Going back while waiting frees the port, so hosting again works at once.
- [ ] Pasting `192.168.1.20:7800`, `[2001:db8::20]:7800` and `2001:db8::20` into HOST fills the fields as described.
- [ ] A joiner that came from the launch screen doesn't change its `hiscores.dat`, though that was loaded before.
- [ ] `--host` and `--join` go straight to the wait.
- [ ] The developer has played a whole game between two machines, with sound, started from the launch screen.
- [ ] What every ticket has to do (`spec.md`).
