# No game bytes in the repo

The repo is meant to be public, so nothing taken byte for byte from the game or from the system ROM is committed. That rules out disk images, ROMs, unpacked packs, screenshots, Hatari recordings and dumps, the Ghidra database and converted assets. They live in the gitignored `rom/`, `out/` and `work/`. Only original work is versioned: tools, C source, input logs, checksums, and symbol names and notes as text. The port reads the player's disk image at launch and unpacks it in memory.

How the disk image and its packs are laid out isn't game data. It's a format, and it's committed as code.
