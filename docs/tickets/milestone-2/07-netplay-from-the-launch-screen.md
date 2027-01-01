# 07: Netplay from the launch screen

Status: ready-for-human

**What to build:** NETPLAY on the launch screen hosts or joins a game without the command line, as in the Amiga port.

- **HOST A GAME** has PORT, DELAY and START. DELAY is AUTO or 1 to 30 frames, and left and right change it. START is picked at first, so Return twice is enough to host with the defaults.
- **JOIN A GAME** has HOST, PORT and START, and begins with HOST.
- **Fields** take what's typed or pasted, as far as they can hold it, and Backspace. An address with its port, pasted into HOST, fills both. That includes an IPv6 address in brackets. If an address is too long for its line, its end is shown.
- **A line below** says what the picked field is for, in white and grey. For a delay set by hand, it has the milliseconds.
- **After START** it says that it's waiting for a player, or connecting. Escape or the east button goes back.
- **What goes wrong before the game starts** is shown in red on the form, with the fields as they were: a port or an address that can't be right, a port that's taken, nobody answering, another disk image.
- Once connected, it's the same as with `--host` and `--join`, which skip the launch screen.

**Blocked by:** 04 (A launch screen with PLAY and QUIT), 06 (Netplay from the command line).

- [x] Two processes on one machine, one hosting and one joining from the launch screen, start the same game. So do one from the launch screen and one from the command line.
- [x] Each of the errors above comes back to the form in red, and START works again after it's corrected.
- [x] Going back while waiting frees the port, so hosting again works at once.
- [x] Pasting `192.168.1.20:7800`, `[2001:db8::20]:7800` and `2001:db8::20` into HOST fills the fields as described.
- [x] A joiner that came from the launch screen doesn't change its `hiscores.dat`, though that was loaded before.
- [x] `--host` and `--join` go straight to the wait.
- [ ] The developer has played a whole game between two machines, with sound, started from the launch screen.
- [ ] What every ticket has to do (`spec.md`).

## Comments

**2027-01-01:** The two forms are in `src/launcher.c`, and the wait and what goes wrong with it in `src/shell.c`. `--host` and `--join` have the same wait as the launch screen, with their own message. What's left is for a human: CI on all systems, a whole game between two machines, and the forms in a real window, where no test has pasted from the system's clipboard or typed on a real keyboard yet.

**What's different from the Amiga port:**

- An address that's typed with its port, or in brackets, is split too, once START is picked. In the Amiga port the brackets are dropped, and `[2001:db8::20]:7800` turns into another address.
- A port in an address that can't be right is an error, and both fields stay as they were. In the Amiga port it's cut to what PORT takes, and `192.168.1.20:655350` joins on port 65535.
- What's pasted into PORT replaces what's there, as it does in HOST. In the Amiga port it goes after the port that's there, and there's no room for it.
- The cursor in a field doesn't blink.
- Of an address, 24 letters are shown, because the line has room for them.
- Of the keys that are held, only Backspace repeats, because 04 has the others act once.

**The joiner's high scores:** the launch screen comes after `hiscores.dat` was loaded. So every joiner stops saving once it's connected, and it starts with the netplay host's. Until then nothing has changed, so PLAY after a failed NETPLAY has the player's own.

**Looking up a name** holds up the window, as with `--join`. With a slow DNS, Escape only works once that's through.

**What's tested where:** the forms, the errors and two processes that both start from the launch screen need no disk image, so CI has them. The mix of the launch screen and the command line, and the joiner's `hiscores.dat`, need it.
