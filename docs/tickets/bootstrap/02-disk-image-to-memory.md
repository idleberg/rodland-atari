# 02: Disk image to memory

Status: done

**What to build:** The port reads the player's disk image, checks it, and builds the entry image: all 512 KB of memory for the entry point, `$4EB4`. A file that isn't Rod-Land, or is damaged, is refused with a clear message.

Copy the developer's disk image into the gitignored `rom/` as `rodland.stx`, once ticket 01's `.gitignore` is there. Set `RODLAND_DISK` in `mise.local.toml`.

- `src/disk.{h,c}` gets a new `.stx` reader, and `disk_unpack` from the Amiga port's `src/disk.c`, unchanged: the packs have the same format.
- `src/sha256.{h,c}` is the Amiga port's.
- `src/mem.h` has the RAM array and the big-endian accessors (ADR 0003).
- `tools/extract.c` and `mise run extract` write the entry image and every pack to `out/`, the packs named by their offset.
- The file is untrusted input: every length and offset is checked against the file, and every pack against the memory it goes to, before it's used.

**The `.stx` format.** All numbers are little-endian.

- The file starts with 16 bytes: `RSY` and a zero, then at `+4` the version (3), at `+10` the number of track records, at `+11` the revision (2).
- A track record starts with 16 bytes: its size (4), the size of its fuzzy mask (4), the number of sectors (2), flags (2), the track's length (2), the track's number with the side in bit 7 (1), and a type (1). If bit 0 of the flags is set, a 16-byte descriptor per sector follows, then the fuzzy mask, then the data.
- A sector's descriptor has the offset of its data from the end of the fuzzy mask (4), its bit position (2), its read time (2), then track, side, sector number and size code (1 each, 2 means 512 bytes), a checksum (2), the floppy controller's status (1) and a spare byte.

**What the disk looks like**, checked on 2026-12-29:

- There are 164 track records, 82 for each side, all with descriptors. Tracks 80 and 81 have no sectors. The other 160 have 10 sectors of 512 bytes, numbered 1 to 10 and in any order.
- Sector 6 of the first track has status `$08`, a checksum error. It's meant to be there, and the port doesn't need that sector. An error in a sector that the port does need is a damaged file.
- Offsets on the disk count all of side 0 first, then side 1: `((track + 80 × side) × 10 + sector - 1) × 512`.
- There are 46 packs, from `$1400` to `$5AE2F`, each at a multiple of 512. Before `$1400` there's only the disk's own loader.
- The first pack is the main program: 78,888 bytes, loaded to `$1000`, up to `$14427`. Its SHA-256 is `82635b389fe0ac7a26cd58ef53b3bfe63298b20b0eb4b4c07cffd6ec60665c88`. That's what a disk image is accepted by.
- 44 of the other 45 packs are the same as the Amiga version's, byte for byte once unpacked. The one that isn't is at `$45C00`, 40,992 bytes, the title picture going by the order.

**The entry image**, checked against the original's memory at `$4EB4`:

| Where | What |
| --- | --- |
| `$0`–`$7` | not part of the image: the Atari shows its system ROM there. See below |
| `$28`–`$7F`, `$100`–`$1FF` | every vector is `$C898`, an `rte` |
| `$118` | `$C45A`, the keyboard controller's interrupt |
| `$1000`–`$14427` | the main program, with one byte changed: `$136E4` is `$FF`, as the code at `$55E8` sets it |
| everything else | zero |

- The original runs from an image made like this. A trial let it run for 15,000 frames in Hatari, and started a one-player and a two-player game from it. With the random numbers fixed (ADR 0007), the game's variables were the same as in a normal start after 6,000 frames.
- **The game reads `$0` through a null pointer.** At `$C99C` it takes the address of a second screen, and when there's none it takes the long at `$0` and draws there. On the Atari that's the start of the system ROM, which read as an address is past the end of memory, so nothing happens. With a zero there, the game crashes about 3,700 frames in. So the port has an address past the end of memory at `$0`, a number of its own and not the ROM's (ADR 0002), and drops every write past the end. Test that.
- The disk's check leaves its result at `$45C2`, and the code at `$4EA8` compares it. The main program already has that value at `$45C2`, so the port has nothing to do there.
- `A6` is `$12470` at the entry point. `MainInit` sets `A7` and the interrupt mask itself.

**Blocked by:** 01 (Repo skeleton).

- [x] `mise run extract` writes 46 packs and the entry image.
- [x] The accepted hash is checked, and a file with one changed byte in the main program is refused with a message that says what's wrong.
- [x] A test feeds it files cut off at many lengths, and records, descriptors and packs whose lengths lie. None crashes, checked with `-fsanitize=address`.
- [x] Tests that need the disk image are skipped without `RODLAND_DISK`, as in CI.

## Comments

**2026-12-29, implementation:** `disk_load` fills `disk` with the sectors and `ram` with the entry image. `out/entry.bin` is the same as the image the trial ran from in Hatari, byte for byte, except for the address at `$0`: the port has `$200000` there, and the trial had a zero. Only macOS is checked, and CI hasn't run on it yet. For later tickets:

- **Damage in the other 45 packs can go unnoticed.** Each has to unpack to its stated size, but a changed literal byte still does. The checksum in a sector's descriptor doesn't help: it's for the sector's ID, not its data, in all 1,600 sectors.
- A few single-byte changes in the main program's pack are accepted, 5 of the 500 tried. They make a copy come from another place that has the same bytes, so the program and its hash don't change.
- Only the sectors from `$1400` to the end of the last pack have to be there without an error. Any other sector that can't be read is zeros in `disk`, and `disk_load` doesn't say so. Ticket 05 has to know that if `DiskIo` reads one, such as for the high scores.
- `disk_unpack` checks a pack against the room it's given. Code that unpacks into `ram` has to pass what's left from the address on, not all of `RAM_SIZE`.
- The last pack ends right before `$5AE2F`, so `$5AE2E` is its last byte.
