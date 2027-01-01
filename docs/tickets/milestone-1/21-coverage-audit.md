# 21: Coverage audit

Status: done

**What to build:** The check that nothing is missing, as in the arcade port: `mise run coverage` replays all runs, runs the differential tests, and prints three lists.

1. **Untranslated:** calls from the C to Musashi that are still in the source.
2. **Unverified:** blocks that neither a run nor a test has run.
3. **Dead:** the ones that no input can reach, in a file with the reason for each.

It exits 1 while either of the first two has anything in it. Each gap is closed by a differential test, by a run, or by a reasoned entry in the third list.

- `routines.md` has a column for what never ran. That's where to start.
- Three routines are likely dead: `ObjectLinkChild`, `ObjectSpawnLinked` and `ObjectAllocLinked`. If one isn't, translate it here.
- Ticket 02 has the reasons why these are dead, too: `HardwareInit`, `VarsClear`, `$59EC`, `SpawnTaskMainRetry`, `SpawnTaskFrameRetry` and `$5D10`.
- The end of `BankLoad` (`$C09A` to `$C0A8`) is dead too (ticket 04). It's for a read that has failed, and `DiskReadRetry` only returns after one that hasn't. Its second try, and `HiScoreLoad`'s way around a failed read, are in C and can't run in the hybrid, where `DiskIo` never fails.
- `HiScoreSave`'s second try (`$DB5E` to `$DB74`) is dead in the same way, and isn't translated (ticket 16). It formats the track after a write that has failed.
- `$E314` to `$E32B` and `$E47E` to `$E49F`, in the EXTRA scene, have no caller and aren't translated (ticket 18).
- `$765A` to `$768B` and `$791A` to `$794B`, two more copies of `Boss19Drift`, have no caller either and aren't translated (ticket 20).
- `BankFreeAll` is called, but only if less than 64 KB is free when banks are loaded. No run has had that.

**Blocked by:** 17 (The other bonuses), 18 (The EXTRA bonus), 20 (The last boss, second half).

- [x] `mise run coverage` prints the three lists, and the first two are empty.
- [x] Every entry in the third has a reason.
- [x] `mise run test` passes.

## Comments

**2027-01-01:** `mise run coverage` replays all eight runs and runs the differential tests, in two and a half minutes. It has nothing untranslated, nothing unverified, and 55 entries in the third list. All eight runs match, and Musashi runs nothing of the game in any of them.

**What it looks at is stricter than the arcade port's.** The traps have all code that's in C and hardly anything else, so every instruction in them has to have run, or have a reason. That also finds code in them that only a table leads to. A charge counts as run, in a run or in a test. What a test's own program calls on Musashi doesn't.

**`BankFreeAll` was the last call to the original, and is in C now.** `test_the_banks` has it. The same test now also has `BankLoadPending` run out of memory by itself (`$BFC8`), which was the only code in C that nothing had run.

**The third list is `re/dead.txt`**, with a reason in each line:

- 25 pieces that nothing leads to once the port is at its entry point. `ObjectLinkChild`, `ObjectSpawnLinked` and `ObjectAllocLinked` are among them, so they aren't translated. Eleven weren't in any ticket, such as two checks of the memory at `$5A12` and `$5A4A`, and a task at `$EEA8` that plays a sound by its number. They came up by going through all that's between the traps. Apart from `Start` and each other, nothing in the program has their addresses: no branch, no jump, no table and no other instruction.
- 8 that are for a failure that never comes: no memory, or a read or a write that has failed.
- 22 tables and texts. They aren't code, but they're within the traps' addresses.

**Two ways around a failed read have no code of their own**, so they're in no list: the second try of `DiskReadRetry`, and the branch at `$DBC2` in `HiScoreLoad`. They're in C, and only a `DiskIo` that fails would take them.

**The objects' links are in C, though no game has any.** Only `ObjectLinkChild` sets them, so most of `ObjectUnlinkParent` and `ObjectUnlinkChildren` is for nothing. `test_ObjectExit` has them, so they count as verified.

**`test_game` runs in eight parts side by side**, and `mise run test` takes 96 seconds instead of 231. Each test starts with the random number that it had before, so it does the same as it did. A new one can go anywhere in the table now, and not only at the end (ticket 18). Its number matters: with 0 for all of them, `test_the_games` never got to a boss stage. `RODLAND_COVERAGE=<file> build/test_game <its place in the table> 1000` runs it alone and writes down the blocks that it gets to.
