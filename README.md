# Rod-Land

A native port of the Atari ST version of *Rod-Land* to macOS, Windows and Linux. The game code is translated to C, routine by routine, from the original 68000 program, and it runs on SDL3.

There's nothing to play yet: so far the port only opens an empty window. [docs/tickets/](docs/tickets/) has what's next.

> [!NOTE]
> This is an unofficial fan project. It isn't affiliated with or endorsed by Jaleco or any other rights holder of *Rod-Land*, and it doesn't include any game data.

## Game data

The port needs the game's disk image, an `.stx` file, and will read all graphics, sound and levels from it.

## Building

You need [mise](https://mise.jdx.dev) and a C and C++ compiler. mise provides CMake and Ninja, and SDL3 is downloaded during the build. On Linux, SDL3 also needs the development packages that [ci.yml](.github/workflows/ci.yml) installs.

```sh
mise run build   # builds build/Rod-Land.app on macOS, build/rodland elsewhere
mise run test    # builds and runs the tests
mise run play    # builds and starts the port
mise run extract # writes the entry image and every pack to out/, for the reverse-engineering tools
```

Escape closes the window.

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

### Reading the original

`mise run dis <start> <end>` disassembles a range of the original, in hex, after `mise run extract`. It shows the names from [re/symbols.txt](re/symbols.txt).

The rest needs Ghidra 12.2 and Java 25:

- `mise run import` rebuilds the Ghidra project in `work/ghidra/` from the disk image and applies the names in `re/symbols.txt`. It throws away any name that hasn't been exported.
- `mise run ghidra` opens the project.
- `mise run symbols-export` writes its names back. Save the project and close Ghidra first.
- `mise run reva` installs the pinned [ReVa](https://github.com/cyberkaida/reverse-engineering-assistant) extension, through which agents work in the open project. Turn it on once: "ReVa Application Plugin" under File → Configure in the project window, and "ReVa Plugin" in the CodeBrowser's, then File → Save Tool.

### More

- [GLOSSARY.md](GLOSSARY.md): the project's terms
- [docs/adr/](docs/adr/): the decisions that are hard to reverse
- [docs/tickets/](docs/tickets/): what's done and what's next
- [AGENTS.md](AGENTS.md): conventions, for people and coding agents

## Licence

[CC0 1.0](LICENSE.md), for this repo's own work. Rod-Land and its program belong to their rights holders. [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt) lists the third-party code that the built executable includes.
