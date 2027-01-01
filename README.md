# Rod-Land

A native port of the Atari ST version of *Rod-Land* to macOS, Windows and Linux. The game code is translated to C, routine by routine, from the original 68000 program, and it runs on SDL3.

The whole game is translated, and nothing of the original program runs any more. A development build still has a 68000 core, to check the C against the original. [docs/tickets/](docs/tickets/) has what's next.

> [!NOTE]
> This is an unofficial fan project. It isn't affiliated with or endorsed by Jaleco or any other rights holder of *Rod-Land*, and it doesn't include any game data.

## Game data

The port needs the game's disk image, an `.stx` file, and reads all graphics, sound and levels from it. It never writes to it. It looks for the file in this order:

1. the path on the command line
2. `rodland.stx` next to the program, which in the macOS app is the folder `Contents/Resources`
3. the path that it used last, from the command line or the dialog
4. a file dialog

If the file on the command line can't be used, the port says why and exits.

High scores are saved in a file of their own, `hiscores.dat`, next to the port's settings: in `~/Library/Application Support/rodland-atari` on macOS, `%APPDATA%\rodland-atari` on Windows and `~/.local/share/rodland-atari` on Linux. Delete it to get the disk's own back. With `--no-hiscores`, the game starts with the disk's own and doesn't save any. In [a network game](#netplay), both players start with the host's, and only the host saves them.

## Building

You need [mise](https://mise.jdx.dev) and a C and C++ compiler. mise provides CMake and Ninja, and SDL3 is downloaded during the build. On Linux, SDL3 also needs the development packages that [ci.yml](.github/workflows/ci.yml) installs.

```sh
mise run build    # builds everything into build/
mise run test     # builds and runs the tests
mise run play     # builds and starts the game
mise run play-dev # the same on the development build
mise run extract  # writes the entry image and every pack to out/, for the reverse-engineering tools
```

## Launch screen

The port opens on a launch screen. PLAY starts the game, NETPLAY hosts or joins [a network game](#netplay), OPTIONS opens [the options](#options), and QUIT ends the port. The cursor keys, a gamepad's D-pad or the mouse move between them. Return, Space, the gamepad's bottom face button or Start, or a click picks one. Escape or the gamepad's right face button goes back, and on the first screen it quits. F11, Alt+Enter and Ctrl+Q do the same as in the game.

With `--log`, the port goes straight to [the replay](#replaying-a-game), and with `--host` and `--join` to [the network game](#netplay).

### Options

- **PLAYER 1** and **PLAYER 2** show who has the gamepad and who has the keyboard. Changing either line swaps the two, so without a gamepad you can play player 1.
- **FULLSCREEN** is the same as F11.

Left, right or picking a line changes it. The port remembers both for the next start, and its window opens as you left it. They're in `config.txt`, next to the high scores, as `player1 = gamepad` or `player1 = keyboard`, and `fullscreen = on` or `fullscreen = off`.

## Controls

The first gamepad is player 1's joystick and the second is player 2's, with the bottom face button as fire. If you swap the players in [the options](#options), the keyboard and the second gamepad play player 1, and the first gamepad plays player 2. The keyboard has the original's own keys:

| Key | |
| --- | --- |
| Cursor keys, and either Shift for fire | player 2, or player 1 if swapped |
| P | pause |
| M | music on or off |
| Escape | give up the game |
| F11 or Alt+Enter | fullscreen |
| Ctrl+Q | quit |

The last two are the port's own.

In [a network game](#netplay), the keyboard and both gamepads all play the player of the machine that they're on, whether the players are swapped or not.

## Netplay

Two players can play one game on two machines. The host is player 1 and the other one, who joins, is player 2. Both need the port and the disk image. On [the launch screen](#launch-screen), pick NETPLAY:

1. The host picks **HOST A GAME** and START, and the port waits for a player.
2. The other one picks **JOIN A GAME**, types or pastes the host's address into HOST, and presses Return. That can be a name, an IPv4 address or an IPv6 address.

An address with its port, such as `192.168.1.20:7800` or `[2001:db8::20]:7800`, fills both HOST and PORT. Escape or the gamepad's right face button stops the wait. If something goes wrong before the game starts, such as a port that's taken or no answer from the host, the launch screen shows why in red. Correct it and pick START again.

The same works from the command line, without the launch screen. This is the host:

```sh
rodland --host
```

And this is the other one:

```sh
rodland --join 192.168.1.20
rodland --join '[2001:db8::20]:7800'
```

On macOS, the program is `Rod-Land.app/Contents/MacOS/Rod-Land`, and `mise run play -- --host` works too. To try it on one machine, start both there and join `127.0.0.1`.

The host measures the connection for 2 seconds, and picks how long after a key is pressed it counts for both games. Then the game starts for both, and both print that delay, such as `rodland: netplay: delay 2 frames (40 ms)`. P, M and the other keys work on either machine, and for both.

- **The port** is UDP 7777. For another one, both change PORT. On the command line, the host gives it after `--host`, and the other player after the address: `--host 7800` and `--join 192.168.1.20:7800`.
- **The delay** can be set by hand on the host. Left and right change DELAY from AUTO to up to 30 frames, and on the command line it's `--delay <frames>`, from 0 to 30. A frame is 20 ms. Try a longer one if the game keeps waiting for the other player.
- **Over the internet**, the host's router has to forward the port with IPv4, or let it through with IPv6. A VPN such as Tailscale works too.
- **Both need the same disk image** and a port with the same version of netplay. Otherwise the host turns the other one away, and waits on. It can't be played with the Amiga port.
- **It stops for both** if a player quits, if nothing comes from the other machine for 5 seconds, or if the two games have parted, which they should never do. The window then shows why.

At the end, the port prints how often the game had to wait for the other player, and for how long. On a good connection, that's hardly ever.

The [input logs](#replaying-a-game) of a network game are `net-host.log` and `net-join.log`, or `stop-host-<date>-<time>.log` and `stop-join-<date>-<time>.log` if it stopped.

### Wi-Fi between Macs

On Wi-Fi, AWDL, a Mac's radio link for AirDrop and Handoff, can hold up everything else for up to a quarter of a second, several times a second. The game then stutters on both machines, even on a fast network. `ping <the other machine's address>` shows it: times that jump above 50 ms, and shrink over the next few pings. When AWDL is on, the port says so at the start of a network game. Each Mac only checks itself.

- **Use a channel that AWDL is on itself**, so that the radio doesn't have to leave it. That keeps AirDrop and Handoff working. In the router's settings, that's 44 or 149 at 5 GHz (44 is common in Europe, 149 in the US), or 6 at 2.4 GHz.
- **Or turn AWDL off** on both Macs, with `sudo ifconfig awdl0 down`. macOS turns it on again when something asks for it. To prevent that, turn off Handoff, AirPlay Receiver and Universal Control in System Settings, and set AirDrop to "No One". `sudo ifconfig awdl0 up` or a restart brings it back.
- **Or use a cable** for one of the two.

With AWDL on, the host picks a longer delay by itself. If the game still stutters, set a longer one by hand.

## Replaying a game

The port writes down the inputs of every game as an input log, next to the high scores. `last-session.log` is the last game's, and the next one replaces it. A game that's killed, such as with Ctrl+C in the terminal, leaves none.

If the game can't go on, its last picture stays in the window with the reason over it. Closing the window or Ctrl+Q quits. Such a game's log is `stop-<date>-<time>.log`, and nothing replaces that.

This plays a log in the window, and when it runs out, you go on from there:

```sh
rodland --log <input log> [<disk image>]
```

On macOS, the program is `Rod-Land.app/Contents/MacOS/Rod-Land`, and `mise run play -- --log <input log>` works too. A replay isn't written down, and it neither reads nor saves the high scores.

With `--hash-at-end`, the port also prints the frame and a hash of the game's memory where the log ran out, or where the game stopped before that. Two builds that play a log the same way print the same.

A replay can part from the game that was played in two cases:

- **The log was recorded in Hatari.** Loads don't take exactly as long in the port, so later inputs come at other moments. The port's own logs don't have this problem.
- **The game had other high scores.** A replay starts with the disk image's own, so the two can part where a name is entered. In a network game, both had the host's.

## Development

`hk install --mise` sets up the git hooks.

Paths on your own machine go in `mise.local.toml`, which git ignores. The build doesn't need them, and tests that need the disk image are skipped without it:

```toml
[env]
RODLAND_DISK = "/path/to/the/disk/image"
HATARI_BIN = "/path/to/hatari"      # default: hatari
TOS_ROM = "/path/to/the/system/rom" # default: the one that comes with Hatari
GHIDRA_HOME = "/path/to/ghidra"     # the folder with ghidraRun
JAVA_HOME = "/path/to/jdk"          # for Ghidra
```

With `RODLAND_NET_DROP=<percent>` in the environment, [a network game](#netplay) loses that many of the packets it sends, to see how it copes.

### Reading the original

`mise run dis <start> <end>` disassembles a range of the original, in hex, after `mise run extract`. It shows the names from [re/symbols.txt](re/symbols.txt). `mise run charges <start> <end>` prints the cycles of each basic block there, for the C to pass to `charge()`.

The rest needs Ghidra 12.2 and Java 25:

- `mise run import` rebuilds the Ghidra project in `work/ghidra/` from the disk image and applies the names in `re/symbols.txt`. It throws away any name that hasn't been exported.
- `mise run ghidra` opens the project.
- `mise run symbols-export` writes its names back. Save the project and close Ghidra first.
- `mise run reva` installs the pinned [ReVa](https://github.com/cyberkaida/reverse-engineering-assistant) extension, through which agents work in the open project. Turn it on once: "ReVa Application Plugin" under File → Configure in the project window, and "ReVa Plugin" in the CodeBrowser's, then File → Save Tool.

### Running the original

These need [Hatari](https://www.hatari-emu.org), on macOS or Linux, and the disk image:

- `mise run hatari` plays the original from the entry point. Player 1 has the cursor keys and Left Shift, player 2 has W, A, S, D and Right Shift. H is the Atari's Help key, and N and Space are its Space bar, which the game reads as keys. Options for Hatari go after `--`, such as `mise run hatari -- --joy1 real` for a real joystick.
- `mise run record <run>` does the same and writes an input log to `tests/fixtures/<run>.log` when you close the window. What you press before the game is there waits for it.
- `mise run capture <run> [last frame]` plays that log into Hatari without a window, at about 90 frames a second, and writes the reference to `work/ref/<run>/`. If the replay isn't what was recorded, it says where they part.

Then `mise run parity [run]` replays the log on the port, compares its memory and the pictures that the log asks for with the reference and names the first difference. At the end it prints the C frontier: the last frame before Musashi first ran some of the original, and what that was. Without a run, it does every one that has a reference. It needs the disk image but not Hatari. With `--no-sync`, the port runs on its own clock and only the ticks of each frame are compared. With `--original <name>`, a routine that's in C runs on Musashi instead, which tells whether its C is what's wrong. `--original all` does that for everything.

`mise run coverage` checks that nothing of the game is missing. It replays every run, runs the differential tests, and prints three lists: what isn't in C, what's in C but never ran, and what no input can reach. The last one comes from [re/dead.txt](re/dead.txt), which has the reasons. It fails if there's anything in the first two, or if something in the last one did run.

A log can also be written by hand or by a program. [tools/capture.c](tools/capture.c) describes the format of the log and of the reference. The disk image itself is never written to: each run gets a copy in `work/hatari/<run>/`.

### More

- [GLOSSARY.md](GLOSSARY.md): the project's terms
- [docs/adr/](docs/adr/): the decisions that are hard to reverse
- [docs/tickets/](docs/tickets/): what's done and what's next
- [AGENTS.md](AGENTS.md): conventions, for people and coding agents

## Licence

[CC0 1.0](LICENSE.md), for this repo's own work. Rod-Land and its program belong to their rights holders. [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt) lists the third-party code that the built executable includes.
