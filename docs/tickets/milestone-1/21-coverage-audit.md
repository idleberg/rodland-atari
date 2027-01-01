# 21: Coverage audit

Status: needs-triage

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

- [ ] `mise run coverage` prints the three lists, and the first two are empty.
- [ ] Every entry in the third has a reason.
- [ ] `mise run test` passes.
