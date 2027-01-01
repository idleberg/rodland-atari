# 02: Find the disk image as the Amiga port does

Status: ready-for-human

**What to build:** The port looks for the disk image in the same order as the Amiga port:

1. the path on the command line
2. `rodland.stx` next to the program, which in the macOS app is its Resources folder
3. the path that it remembered
4. a file dialog

So an app with a disk image inside starts without asking for one.

- **A path on the command line that can't be used** is an error: the port says why and exits, without a dialog. Today it asks for another file.
- **What's remembered:** the path from the command line too, and not only the one from the dialog, as an absolute path. Never the copy next to the program, because the app may move.
- **A copy next to the program that can't be used** is passed over, and the search goes on. A remembered path that can't be used leads to the dialog, after a message that says why, as today.
- **`RODLAND_DISK` isn't read by the game any more.** The tests and the tools still need it. So `mise run play` and `mise run play-dev` ask for the file once, and then remember it.
- The disk image is still only ever read.

**Blocked by:** None (can start immediately).

- [x] Each of the four places is used when the ones before it have nothing, and an earlier one wins over a later one.
- [x] With a file on the command line that isn't the disk image, the port names the reason and exits with an error. No dialog opens, and the remembered path stays.
- [x] A relative path on the command line is remembered, and works from another folder.
- [x] After a start with the copy next to the program, the remembered path is as it was.
- [x] `RODLAND_DISK` makes no difference to the game. The tests with game data still run with it, and are skipped without it.
- [x] Opened from Finder, the macOS app starts with the disk image inside it. Without that one, it uses the remembered path.
- [ ] What every ticket has to do (`spec.md`).

## Comments

**2027-01-01:** The search is `shell_disk` in `src/shell.c`. `mise run test`'s 41 tests pass on macOS. What's left is for a human: CI on all systems.

**What's tested where:** the error on the command line, the order in which bad files are passed over, and that `RODLAND_DISK` makes no difference need no disk image, so CI has them. Which place wins and what's remembered need one. Finder and starting from another folder were tried by hand, with copies of the macOS app. The file dialog itself wasn't opened: the tests answer in its place.

**On Windows,** a path such as `\games\rodland.stx` or `C:rodland.stx` is remembered as it was given. From another drive or folder it isn't found again, and the port asks for the file. Every other relative path is made absolute.
