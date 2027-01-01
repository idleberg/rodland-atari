# Milestone 2: the launch screen, netplay and the command line

The port has what the Amiga port has around its game: the same launch screen, the same flags, netplay with the same options, and the same order of places to look for the disk image. The translated game doesn't change, so parity doesn't either (ADR 0001).

## The tickets

| Ticket | Blocked by |
|---|---|
| 01 The cursor keys and Shift are player 2's joystick | |
| 02 Find the disk image as the Amiga port does | |
| 03 Replay a game from its input log | |
| 04 A launch screen with PLAY and QUIT | 03 |
| 05 OPTIONS: swap the players, and fullscreen | 01, 04 |
| 06 Netplay from the command line | 01, 03 |
| 07 Netplay from the launch screen | 04, 06 |

**Every ticket has to do this**, besides what it says:

- [ ] What's new has a test that needs no window and no person, with SDL's dummy drivers and virtual gamepads as in the shell's tests. What needs no disk image is tested without one, so CI has it.
- [ ] `mise run test` passes, and CI on all systems.
- [ ] The README says what a player sees of it.
- [ ] `GLOSSARY.md` has its new terms, and the ADRs are still true.

## What they share

**The flags:**

```
rodland [--log <input log> [--hash-at-end]] [--no-hiscores] [<disk image>]
rodland --host [<port>] [--delay <frames>] [--no-hiscores] [<disk image>]
rodland --join <address>[:<port>] [<disk image>]
rodland --join [<ipv6>]:<port> [<disk image>]
```

Anything else prints this and exits with 2. So do flags that don't go together, such as `--log` with `--host`. Each ticket adds the flags that it needs.

**The high scores** are in `hiscores.dat` already. What's new is when it's used:

| Started with | Reads it | Saves to it |
|---|---|---|
| PLAY, or as the netplay host | yes | yes |
| As the joiner | no, it gets the netplay host's high scores | no |
| `--log`, also once the log has run out | no, it has the disk image's own | no |
| `--no-hiscores` | no, it has the disk image's own | no |

**Messages** go where the shell's do already: to the log that SDL writes, and into a message box if the player has to see them before there's a game.

## Left out

- What the Amiga port has planned for its OPTIONS and not built: the keyboard as player 1 when there's no gamepad, a choice of three devices for each player, and the gamepad's name. They come to both ports later.
- Rollback, joining a game that's going on, and getting two games back together once they've parted. All of them need a saved state, and the tasks are native coroutines (ADR 0006), whose stacks can't be saved.
- A network game between this port and the Amiga port. They're two different games.
