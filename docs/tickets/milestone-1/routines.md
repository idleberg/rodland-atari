# The routines, by area

What milestone 1 has to translate (`spec.md`), counted on 2026-12-30 by following every jump, call and table of the original from the entry point. A routine here is what a call, a table or a jump from elsewhere leads to. Code that several of them end with is counted once, with one of them, so a routine's numbers can be lower than its listing.

- **Group** compares it with the Amiga version's instructions, with addresses and offsets left out. **Same** is all of them, in order. **Near** is 70% or more, and **new** is less. "2 constants" says how many numbers differ in one that's otherwise the same.
- **Amiga port** is the function and the file in `rodland-amiga/src/` that has it. "In" means a part of that function which is a routine of its own here.
- **Ticket** is the slice that translates it. "Done" was ticket 08 of `bootstrap`.
- **The runs' columns** have the frame in which the run first gets to it. A run's C frontier is the frame before the lowest one whose ticket isn't done.
- **Never run** is how many of its instructions ran in no game at all, neither in those runs nor in 71 games with random inputs. They need a master run, a differential test, or a reason why they're dead. `DiskIo`'s are there because the hybrid has its own.

| Area | Routines | Same | Near | New | Instructions | Bytes |
|---|---|---|---|---|---|---|
| Start, memory and the VBL | 34 | 73 | 122 | 192 | 387 | 1,216 |
| Scheduler | 23 | 136 | 35 | 0 | 171 | 498 |
| Objects | 31 | 258 | 125 | 0 | 383 | 1,274 |
| Disk, banks and unpacking | 50 | 270 | 185 | 526 | 981 | 2,928 |
| Game flow, menus and high scores | 91 | 1,065 | 522 | 0 | 1,587 | 5,604 |
| Levels and maps | 40 | 393 | 150 | 58 | 601 | 1,858 |
| Players | 21 | 487 | 177 | 0 | 664 | 2,256 |
| Enemies and bosses | 150 | 3,728 | 188 | 13 | 3,929 | 13,818 |
| Bonuses | 26 | 629 | 30 | 0 | 659 | 2,232 |
| HUD and text | 27 | 135 | 143 | 126 | 404 | 1,330 |
| Music and sound | 60 | 126 | 205 | 277 | 608 | 1,946 |
| Drawing, screens and colours | 49 | 127 | 88 | 1,184 | 1,399 | 3,640 |
| All | 602 | 7,427 | 1,970 | 2,376 | 11,773 | 38,600 |

## Start, memory and the VBL

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|
| `$4EB4` `MainInit` | near | 18 | 74 | `MainInit`, frame.c | 02 | 1 | 1 | 1 | 1 |  |
| `$4EFE` | same | 2 | 6 | `MainInit`, frame.c | 02 | 1 | 1 | 1 | 1 |  |
| `$55D6` `VarsClear` | same, 1 constant | 7 | 24 | `VarsClear`, frame.c | 02 |  |  |  |  | all |
| `$59AA` `HardwareInit` | new | 19 | 66 |  | 02 |  |  |  |  | all |
| `$59FA` `MemInit` | same | 6 | 24 | `MemInit`, frame.c | 02 | 1 | 1 | 1 | 1 |  |
| `$5A56` `AllocMemClear` | same | 13 | 30 | `AllocMemClear`, frame.c | 04 | 276 | 276 | 276 | 276 |  |
| `$5A74` `AllocMemWait` | near | 8 | 20 | `AllocMemWait`, frame.c | 02 | 1 | 1 | 1 | 1 | 3 |
| `$5A88` `AllocMem` | near | 25 | 68 | `AllocMem`, frame.c | 02 | 1 | 1 | 1 | 1 |  |
| `$5ACC` `FreeMem` | near | 25 | 64 | `FreeMem`, frame.c | 02 | 1 | 1 | 1 | 1 |  |
| `$5B0C` `MemMerge` | same | 8 | 24 | `MemMerge`, frame.c | 02 | 1 | 1 | 1 | 1 |  |
| `$5B24` | new | 3 | 8 |  | 04 | 8 | 8 | 8 | 8 |  |
| `$5B2C` | new | 18 | 46 |  | 04 | 8 | 8 | 8 | 8 |  |
| `$5B5A` `MemAddRegion` | same | 8 | 22 | `MemAddRegion`, frame.c | 02 | 1 | 1 | 1 | 1 |  |
| `$5B70` `FreeListsInit` | near | 4 | 12 | `FreeListsInit`, frame.c | 02 | 1 | 1 | 1 | 1 |  |
| `$C45A` `KeyboardInt` | new | 32 | 96 |  | 02 | 1 | 1 | 1 | 1 | 4 |
| `$C4BA` | new | 3 | 10 |  | 02 |  |  |  |  | all |
| `$C4C4` | new | 5 | 14 |  | 02 | 1 | 1 | 1 | 1 | 3 |
| `$C4D2` | new | 4 | 12 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C4DE` | new | 4 | 10 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C4E8` `JoyReplyByte` | new | 15 | 48 |  | 02 | 1 | 1 | 1 | 1 | 1 |
| `$C528` `KeyboardInit` | new | 13 | 50 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C55A` `KeyboardSend` | new | 4 | 14 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C568` | same | 1 | 2 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C56A` `ReadJoysticks` | new | 20 | 78 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C5B8` | same | 1 | 2 |  | 05 |  |  |  |  |  |
| `$C820` `VblHandler` | new | 38 | 120 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C898` `UnusedInt` | new | 1 | 2 |  | 03 | 4 | 4 | 4 | 4 |  |
| `$C89A` `VblRunTick` | near | 4 | 12 | `VblRunTick`, object.c | 02 | 1 | 1 | 1 | 1 |  |
| `$C8A6` `VblFrame` | new | 8 | 28 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C8C2` `InstallVblHandler` | new | 5 | 18 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C8D4` `VblKeyCommands` | near | 34 | 108 | `VblKeyCommands`, frame.c | 02 | 1 | 1 | 1 | 1 | 2 |
| `$C940` `QuitGame` | same, 1 constant | 26 | 86 | `QuitGame`, frame.c | 11 |  |  |  | 2707 | 9 |
| `$F4DA` `DiskInit` | near | 4 | 16 | `DiskInit`, frame.c | 02 | 1 | 1 | 1 | 1 |  |
| `$10222` | same | 1 | 2 |  | 04 |  |  |  |  | all |

## Scheduler

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|
| `$511A` `AttractAbortCheck` | same | 3 | 8 | `AttractAbortCheck`, sched.c | 05 | 714 | 714 | 714 | 714 | 1 |
| `$5122` `AnyPlayerActive` | same | 5 | 16 | `AnyPlayerActive`, sched.c | 04 | 389 | 389 | 389 | 389 |  |
| `$54D8` `WaitTicksAbortable` | same | 16 | 48 | `WaitTicksAbortable`, sched.c | 05 | 714 | 714 | 714 | 714 |  |
| `$5508` `RandomNext` | same | 7 | 22 | `RandomNext`, sched.c | 07 | 3691 | 2205 | 2197 | 1969 |  |
| `$5592` `FireEdge` | same | 10 | 36 | `FireEdge`, sched.c | 05 | 2397 | 855 | 855 | 855 |  |
| `$5BAC` `RunTaskListMain` | same | 3 | 8 | `RunTaskList`, sched.c | done | 1 | 1 | 1 | 1 |  |
| `$5BB4` `RunTaskListVbl` | same | 3 | 8 | `RunTaskList`, sched.c | done | 1 | 1 | 1 | 1 |  |
| `$5BBC` `RunTaskListFrame` | same | 3 | 8 | `RunTaskList`, sched.c | done | 1 | 1 | 1 | 1 |  |
| `$5BC4` `Yield` | same | 4 | 12 | `Yield`, sched.c | done | 1 | 1 | 1 | 1 |  |
| `$5BD0` `TaskExit` | same | 13 | 42 | `TaskExit`, sched.c | done | 1740 | 2201 | 2193 | 1965 |  |
| `$5BFA` `WaitFrame` | same | 1 | 2 | `WaitFrame`, sched.c | done | 2 | 2 | 2 | 2 |  |
| `$5BFC` `WaitTicks` | same | 9 | 22 | `WaitTicks`, sched.c | done | 2 | 2 | 2 | 2 |  |
| `$5C12` `YieldN` | same | 6 | 12 | `YieldN`, sched.c | done | 1741 |  |  |  |  |
| `$5C1E` `TaskListsInit` | same | 5 | 16 | `TaskListsInit`, sched.c | done | 1 | 1 | 1 | 1 |  |
| `$5C2E` `TaskListInit` | same | 6 | 20 | `TaskListInit`, sched.c | done | 1 | 1 | 1 | 1 |  |
| `$5C42` `SpawnTaskMainRetry` | same | 12 | 30 | `SpawnTaskVblRetry`, sched.c | 02 |  |  |  |  | all |
| `$5C60` `SpawnTaskMain` | same | 2 | 6 | `SpawnTaskMain`, sched.c | done | 1 | 1 | 1 | 1 |  |
| `$5C66` `SpawnTaskVblRetry` | same | 12 | 30 | `SpawnTaskVblRetry`, sched.c | 02 | 1 | 1 | 1 | 1 | 5 |
| `$5C84` `SpawnTaskVbl` | same | 2 | 6 | `SpawnTaskMain`, sched.c | done | 1 | 1 | 1 | 1 |  |
| `$5C8A` `SpawnTaskFrameRetry` | same | 12 | 30 | `SpawnTaskVblRetry`, sched.c | 02 |  |  |  |  | all |
| `$5CA8` `SpawnTaskFrame` | same | 1 | 4 | `SpawnTaskMain`, sched.c | done | 1 | 1 | 1 | 1 |  |
| `$5CAC` `SpawnTask` | near | 35 | 108 | `SpawnTask`, sched.c | done | 1 | 1 | 1 | 1 | 3 |
| `$B99E` | same | 1 | 4 | `SpawnTaskMain`, sched.c | 03 | 2 | 2 | 2 | 2 |  |

## Objects

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|
| `$5914` `TaskLoading` | same, 1 constant | 34 | 120 | `TaskLoading`, object.c | done | 3158 | 1643 | 1643 | 1411 |  |
| `$5B7C` `ObjectExpired` | same | 4 | 12 | `ObjectExpired`, object.c | 06 | 1741 | 1643 | 1643 | 1411 |  |
| `$5B88` | same | 2 | 6 | in `ObjectExpired`, object.c | 10 | 3825 | 2918 | 2918 | 2218 |  |
| `$5B8E` | same | 3 | 10 | in `ObjectExpired`, object.c | 11 | 7695 | 3335 | 3451 | 3003 |  |
| `$5BA2` `ObjectWatch` | same | 3 | 10 | `ObjectWatch`, object.c | 06 | 3158 | 1643 | 1643 | 1411 |  |
| `$5DD2` `ObjectSpawn` | near | 5 | 14 | `ObjectSpawn`, object.c | 06 | 1740 | 1642 | 1642 | 1410 |  |
| `$5DE2` | near | 19 | 60 | `ObjectSpawnPrio`, object.c | 06 | 1740 | 1642 | 1642 | 1410 | 9 |
| `$5E1E` `ObjectSpawnLinked` | same | 3 | 6 | `ObjectSpawnLinked`, object.c | 21 |  |  |  |  | all |
| `$5E24` `ObjectAllocLinked` | same | 6 | 14 | `ObjectAllocLinked`, object.c | 21 |  |  |  |  | all |
| `$5E32` | same | 1 | 2 | `ObjectSpawnChild`, object.c | 10 | 3813 | 2791 | 2791 | 2207 |  |
| `$5E34` | same | 8 | 22 | in `ObjectSpawnChild`, object.c | 06 | 1740 | 1642 | 1642 | 1410 | 3 |
| `$5E4C` `ObjectAlloc` | near | 31 | 126 | `ObjectAlloc`, object.c | 06 | 1740 | 1642 | 1642 | 1410 | 5 |
| `$5ECA` `ObjectExit` | same | 3 | 12 | `ObjectExit`, object.c | 07 | 2391 | 2201 | 2193 | 1965 |  |
| `$5EF2` | same | 8 | 18 | `ObjectSteps`, object.c | 08 | 3717 | 2231 | 2223 | 1995 |  |
| `$5F04` | same | 5 | 12 | `ObjectStepUntil`, object.c | 10 | 2236 | 2801 | 2802 | 2207 | 2 |
| `$5F10` `ObjectStep` | same | 12 | 42 | `ObjectStep`, object.c | 06 | 1741 | 1643 | 1643 | 1411 |  |
| `$5F3A` `ObjectDraw` | near | 70 | 226 | `ObjectDraw`, object.c | 06 | 1741 | 1643 | 1643 | 1411 |  |
| `$601C` `ObjectAnimStep` | same | 20 | 60 | `ObjectAnimStep`, object.c | 06 | 1741 | 1643 | 1643 | 1411 |  |
| `$6058` | same | 5 | 18 | `ObjectAnimStop`, object.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$606A` `ObjectAnim` | same | 5 | 20 | `ObjectAnim`, object.c | 06 | 1741 | 1643 | 1643 | 1411 |  |
| `$64EE` | same | 9 | 28 | `ObjectAnim`, object.c | 21 |  |  |  |  | all |
| `$670A` `ObjectVanish` | same | 8 | 32 | `ObjectVanish`, object.c | 13 |  |  |  | 9936 |  |
| `$672A` `ObjectReappear` | same | 9 | 34 | `ObjectReappear`, object.c | 13 |  |  |  | 9949 |  |
| `$674C` | same | 1 | 4 | `ObjectStepShown`, object.c | 13 |  |  |  | 9936 |  |
| `$6750` | same | 3 | 8 | in `ObjectStepShown`, object.c | 13 |  |  |  | 9936 |  |
| `$A466` | same | 33 | 120 | `TaskFlowersAll`, object.c | 18 |  |  |  |  | all |
| `$A50C` `TaskHurry` | same | 20 | 70 | `TaskHurry`, object.c | done | 3693 | 2207 | 2199 | 1971 |  |
| `$A552` `TaskLevelEnd` | same | 21 | 66 | `TaskLevelEnd`, object.c | 08 | 3693 | 2207 | 2199 | 1971 |  |
| `$A594` | same | 3 | 10 | in `TaskLevelEnd`, object.c | 08 | 3735 | 2249 | 2241 | 2013 |  |
| `$A652` | same | 5 | 16 | `ObjectOnLift`, object.c | 08 | 3735 | 2249 | 2241 | 2013 |  |
| `$A662` | same | 24 | 76 | in `ObjectOnLift`, object.c | 08 | 3735 | 2249 | 2241 | 2013 |  |

## Disk, banks and unpacking

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|
| `$BF16` `BankFrame` | same | 14 | 34 | `BankFrame`, bank.c | 04 | 252 | 252 | 252 | 252 |  |
| `$BF38` `BankRef` | same | 5 | 12 | `BankRef`, bank.c | 04 | 8 | 8 | 8 | 8 |  |
| `$BF44` `BankUnref` | same | 5 | 12 | `BankUnref`, bank.c | 05 | 4133 | 855 | 855 | 855 |  |
| `$BF50` `BankFreeAll` | same | 14 | 38 | `BankFreeAll`, bank.c | 21 |  |  |  |  | all |
| `$BF76` `BankFreeUnused` | near | 24 | 70 | `BankFreeUnused`, bank.c | 04 | 8 | 8 | 8 | 8 | 3 |
| `$BFBC` `BankLoadPending` | near | 32 | 92 | `BankLoadPending`, bank.c | 04 | 8 | 8 | 8 | 8 | 2 |
| `$C018` `BankLoad` | near | 46 | 146 | `BankLoad`, bank.c | 04 | 8 | 8 | 8 | 8 | 5 |
| `$C0AA` `FrameInit` | same | 49 | 130 | `FrameInit`, bank.c | 04 | 129 | 129 | 129 | 129 |  |
| `$C12C` `BankMirror` | same | 11 | 28 | `BankMirror`, bank.c | 04 | 252 | 252 | 252 | 252 |  |
| `$C148` `FrameMirrorGet` | same | 5 | 14 | `FrameMirrorGet`, bank.c | 04 | 252 | 252 | 252 | 252 |  |
| `$C156` `FrameMirror` | near | 32 | 110 | `FrameMirror`, bank.c | 04 | 252 | 252 | 252 | 252 |  |
| `$C1C4` `MirrorPlane` | new | 72 | 214 |  | 04 | 252 | 252 | 252 | 252 |  |
| `$C39A` | near | 29 | 74 | `MirrorPlane`, bank.c | 10 | 3818 | 2913 | 2913 | 2213 |  |
| `$C3E4` `BankFree` | near | 20 | 68 | `BankFree`, bank.c | 05 | 4133 | 855 | 855 | 855 |  |
| `$C428` `FrameFree` | same | 19 | 50 | `FrameFree`, bank.c | 05 | 4133 | 855 | 855 | 855 |  |
| `$CBFC` `FrameInterleave` | new | 55 | 148 |  | 04 | 129 | 129 | 129 | 129 |  |
| `$F4EA` `DiskReadRetry` | same | 7 | 20 | `DiskReadRetry`, bank.c | 04 | 8 | 8 | 8 | 8 |  |
| `$F4FE` `DiskMotorOff` | new | 10 | 26 |  | 04 | 528 | 528 | 528 | 528 |  |
| `$F518` `DiskIo` | new | 7 | 22 |  | 22 |  |  |  | 8 | 6 |
| `$F52E` | new | 85 | 268 |  | 22 |  |  |  |  | all |
| `$F63A` | new | 19 | 62 |  | 22 |  |  |  |  | all |
| `$F678` | new | 76 | 276 |  | 22 |  |  |  |  | all |
| `$F78C` | new | 47 | 144 |  | 22 |  |  |  |  | all |
| `$F81C` | new | 4 | 8 |  | 22 |  |  |  |  | all |
| `$F824` | new | 8 | 30 |  | 22 |  |  |  |  | all |
| `$F842` | new | 19 | 62 |  | 22 |  |  |  |  | all |
| `$F880` | new | 10 | 32 |  | 22 |  |  |  |  | all |
| `$F8A0` | new | 9 | 28 |  | 22 |  |  |  |  | all |
| `$F8BC` | new | 8 | 22 |  | 22 |  |  |  |  | all |
| `$F8D2` | new | 14 | 50 |  | 22 |  |  |  |  | all |
| `$F904` | new | 15 | 56 |  | 22 |  |  |  |  | all |
| `$F93C` | new | 13 | 38 |  | 22 |  |  |  |  | all |
| `$F962` | new | 8 | 26 |  | 22 |  |  |  |  | all |
| `$F97C` | new | 9 | 30 |  | 22 |  |  |  |  | all |
| `$F99A` | new | 13 | 46 |  | 22 |  |  |  |  | all |
| `$F9C8` | new | 6 | 22 |  | 22 |  |  |  |  | all |
| `$F9DE` | new | 2 | 8 |  | 22 |  |  |  |  | all |
| `$F9E6` | new | 5 | 22 |  | 22 |  |  |  |  | all |
| `$F9FC` | new | 2 | 8 |  | 22 |  |  |  |  | all |
| `$FA04` | new | 7 | 16 |  | 22 |  |  |  |  | all |
| `$FA14` | new | 3 | 6 |  | 22 |  |  |  |  | all |
| `$FA22` `Unpack` | same | 4 | 12 | `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 |  |
| `$FA2E` | same | 35 | 96 | in `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 | 1 |
| `$FA8E` | same | 5 | 12 | in `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 |  |
| `$FA9A` | same | 29 | 68 | in `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 |  |
| `$FAE6` | same | 5 | 10 | in `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 |  |
| `$FAF0` | same | 17 | 42 | in `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 |  |
| `$FB24` | same | 39 | 92 | in `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 |  |
| `$FB8E` `PackLookup` | same | 7 | 20 | `PackLookup`, bank.c | 04 | 8 | 8 | 8 | 8 |  |
| `$10224` | near | 2 | 8 | `DiskRead`, bank.c | 04 |  |  |  |  | all |

## Game flow, menus and high scores

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|
| `$4F04` `TaskGameFlow` | near | 45 | 170 | `TaskGameFlow`, flow.c | 02 | 1 | 1 | 1 | 1 |  |
| `$4FAE` `Attract` | same | 27 | 108 | `Attract`, flow.c | 04 | 389 | 389 | 389 | 389 |  |
| `$501A` `RunDemo` | near | 28 | 104 | `RunDemo`, flow.c | 05 | 3152 | 855 | 855 | 855 |  |
| `$508A` `PlayGame` | same | 40 | 144 | `PlayGame`, flow.c | 05 | 3153 | 855 | 855 | 855 | 2 |
| `$5132` | same | 19 | 52 | `LevelPictures`, flow.c | 12 | 4133 |  |  | 3536 |  |
| `$5166` `PictureScreen` | same | 8 | 36 | `PictureScreen`, flow.c | 05 |  | 855 | 855 | 855 |  |
| `$518A` `LevelAfter` | near | 11 | 34 | `LevelAfter`, flow.c | 12 | 4133 |  |  | 3536 |  |
| `$51AC` `BossStage` | near | 72 | 286 | `BossStage`, flow.c | 12 | 4133 |  |  | 3536 |  |
| `$52CA` `LevelBanksRef` | same | 8 | 24 | `LevelBanksRef`, flow.c | 06 | 3157 | 1642 | 1642 | 1410 |  |
| `$52E2` | same | 9 | 28 | `LevelBanksUnref`, flow.c | 12 | 4133 |  |  | 3536 |  |
| `$52FE` `LevelPlay` | near | 109 | 394 | `LevelPlay`, flow.c | 06 | 3153 | 1637 | 1637 | 1405 |  |
| `$5488` `LevelSong` | same | 5 | 18 | `LevelSong`, flow.c | 08 |  | 2230 | 2222 | 1994 |  |
| `$54A2` | same | 9 | 26 | `ExtraCheck`, flow.c | 12 | 4133 |  |  | 3536 |  |
| `$54BC` | same | 7 | 26 | in `ExtraCheck`, flow.c | 12 |  |  |  | 3536 | 2 |
| `$54D6` | same | 1 | 2 | in `ExtraCheck`, flow.c | 05 | 2501 | 1206 | 1206 | 1202 |  |
| `$55EE` `BossClear` | same | 33 | 154 | `BossClear`, flow.c | 13 |  |  |  | 10152 |  |
| `$5688` | same | 4 | 14 | in `BossClear`, flow.c | 13 |  |  |  | 10222 |  |
| `$5718` `TitleScreen` | same | 10 | 46 | `TitleScreen`, flow.c | 02 | 1 | 1 | 1 | 1 |  |
| `$57C2` | near | 19 | 86 | `GameOverScreen`, flow.c | 12 | 4150 |  |  | 33325 |  |
| `$5D5C` `ObjectLinkChild` | same | 10 | 28 | `ObjectLinkChild`, flow.c | 21 |  |  |  |  | all |
| `$5D78` `ObjectUnlinkParent` | same | 13 | 38 | `ObjectUnlinkParent`, flow.c | 07 | 2391 | 2201 | 2193 | 1965 | 10 |
| `$5DBA` `ObjectUnlinkChildren` | same | 9 | 24 | `ObjectUnlinkChildren`, flow.c | 07 | 2391 | 2201 | 2193 | 1965 | 4 |
| `$A2B2` `TaskFireworks` | same | 17 | 58 | `TaskFireworks`, flow.c | 13 |  |  |  | 10222 |  |
| `$A2EC` `TaskBurst` | same | 5 | 12 | `TaskBurst`, flow.c | 13 |  |  |  | 10223 |  |
| `$A2F8` | same | 9 | 24 | in `TaskBurst`, flow.c | 13 |  |  |  | 10223 |  |
| `$A310` `TaskSpark` | same | 32 | 114 | `TaskSpark`, flow.c | 13 |  |  |  | 10223 |  |
| `$A4DE` | near | 3 | 8 | `ExtraLetterX`, flow.c | 18 |  |  |  |  | all |
| `$BCAE` `PlayersInit` | near | 25 | 76 | `PlayersInit`, flow.c | 02 | 1 | 1 | 1 | 1 |  |
| `$BCFA` `PlayerInit` | same | 23 | 84 | `PlayerInit`, flow.c | 02 | 1 | 1 | 1 | 1 |  |
| `$BD4E` `TaskPlayer` | same | 14 | 40 | `TaskPlayer`, flow.c | 03 | 2 | 2 | 2 | 2 |  |
| `$BD76` `PlayerGame` | near | 25 | 88 | `PlayerGame`, flow.c | 05 | 3153 | 851 | 851 | 851 |  |
| `$BDCE` `PlayerLife` | same | 35 | 136 | `PlayerLife`, flow.c | 05 | 3155 | 856 | 856 | 856 |  |
| `$BE56` | same | 3 | 10 | `PlayerStreamsOff`, flow.c | 08 | 3717 | 2231 | 2223 | 1995 |  |
| `$BE60` `DemoStreamStart` | same | 19 | 62 | `DemoStreamStart`, flow.c | 08 | 3717 | 2231 | 2223 | 1995 | 2 |
| `$BE9E` `PlayerReadInput` | same | 25 | 76 | `PlayerReadInput`, flow.c | 03 | 4 | 4 | 4 | 4 | 9 |
| `$DA6C` `HiScoreInit` | same | 14 | 44 | `HiScoreInit`, flow.c | 04 | 276 | 276 | 276 | 276 |  |
| `$DA98` `HiScoreNew` | same | 15 | 64 | `HiScoreNew`, flow.c | 04 | 276 | 276 | 276 | 276 |  |
| `$DAD8` `HiScoreShow` | near | 22 | 82 | `HiScoreShow`, flow.c | 06 | 1520 | 855 | 855 | 855 |  |
| `$DB2A` `HiScoreSave` | near | 28 | 90 | `HiScoreSave`, flow.c | 16 |  |  |  | 34190 | 9 |
| `$DB84` | same, 1 constant | 8 | 24 | `HiScoreWrite`, flow.c | 16 |  |  |  | 34190 |  |
| `$DB9C` `HiScoreLoad` | near | 24 | 82 | `HiScoreLoad`, flow.c | 04 | 276 | 276 | 276 | 276 |  |
| `$DBEE` | same | 32 | 118 | `GameOver`, flow.c | 16 |  |  |  | 33528 |  |
| `$DC64` | same | 13 | 32 | `HiScoreRank`, flow.c | 16 |  |  |  | 33528 |  |
| `$DC84` | same | 14 | 54 | `HiScoreEnter`, flow.c | 16 |  |  |  | 33528 |  |
| `$DCBA` | same | 9 | 26 | in `HiScoreEnter`, flow.c | 16 |  |  |  | 33528 |  |
| `$DCD4` | same | 25 | 72 | `HiScoreSort`, flow.c | 16 |  |  |  | 33528 |  |
| `$DD1C` | same | 12 | 42 | `HiScoreTable`, flow.c | 06 | 1531 |  |  | 33532 |  |
| `$DD46` | same, 2 constants | 23 | 84 | `TaskHiScoreReveal`, flow.c | 06 | 1539 |  |  | 33540 |  |
| `$DD9A` | same | 20 | 76 | `HiScoreText`, flow.c | 06 | 1531 |  |  | 33532 |  |
| `$DE04` | same | 29 | 92 | `HiScoreLine`, flow.c | 06 | 1532 |  |  | 33533 |  |
| `$DE64` | same | 2 | 6 | `TaskNameEntry2`, flow.c | 16 |  |  |  | 33542 |  |
| `$DE6A` | same | 19 | 56 | in `TaskNameEntry2`, flow.c | 16 |  |  |  | 33542 |  |
| `$DEA2` | same | 31 | 88 | `EntryChar`, flow.c | 16 |  |  |  | 33542 | 1 |
| `$DEFA` | same | 19 | 58 | `EntryShow`, flow.c | 16 |  |  |  | 33542 | 1 |
| `$DF70` | near | 8 | 22 | `EntryCursor`, flow.c | 16 |  |  |  | 33542 |  |
| `$DF86` | same | 15 | 40 | `EntryWait`, flow.c | 16 |  |  |  | 33546 |  |
| `$DFAE` | same | 2 | 4 | `EntryRepeat`, flow.c | 16 |  |  |  | 33559 |  |
| `$DFB2` | same | 12 | 26 | in `EntryRepeat`, flow.c | 16 |  |  |  | 33549 |  |
| `$DFCC` | same | 8 | 18 | `EntryFireRelease`, flow.c | 16 |  |  |  | 33542 |  |
| `$DFDE` | same | 4 | 14 | in `EntryFireRelease`, flow.c | 16 |  |  |  | 33542 |  |
| `$DFEC` | same, 2 constants | 15 | 70 | `TaskWalkDrop`, flow.c | 16 |  |  |  |  | all |
| `$E032` | same, 3 constants | 9 | 46 | `TaskWalker2`, flow.c | 06 | 1741 |  |  |  |  |
| `$E060` | same, 2 constants | 8 | 42 | `TaskWalker2`, flow.c | 06 | 1741 |  |  |  |  |
| `$E08A` | same, 6 constants | 49 | 188 | `TaskWalker2`, flow.c | 06 | 1741 |  |  |  | 4 |
| `$E1B6` | same | 9 | 26 | `TaskExtraFlash`, flow.c | 18 |  |  |  |  | all |
| `$E1D0` | same | 3 | 12 | in `TaskExtraFlash`, flow.c | 18 |  |  |  |  | all |
| `$E1DC` | same | 3 | 12 | in `TaskExtraFlash`, flow.c | 18 |  |  |  |  | all |
| `$E1E8` | near | 77 | 300 | `ExtraBonus`, flow.c | 18 |  |  |  |  | all |
| `$E34C` | same | 11 | 36 | `ExtraLetterIn`, flow.c | 18 |  |  |  |  | all |
| `$E370` | same | 4 | 10 | `ExtraLetterX`, flow.c | 18 |  |  |  |  | all |
| `$E37A` | same | 4 | 10 | `ExtraLetterT`, flow.c | 18 |  |  |  |  | all |
| `$E384` | same | 4 | 10 | `ExtraLetterR`, flow.c | 18 |  |  |  |  | all |
| `$E38E` | same | 4 | 10 | `ExtraLetterA`, flow.c | 18 |  |  |  |  | all |
| `$E398` | same, 1 constant | 48 | 156 | `ExtraBadge`, flow.c | 18 |  |  |  |  | all |
| `$E434` | same | 7 | 30 | `ExtraOrbit`, flow.c | 18 |  |  |  |  | all |
| `$E452` | same, 1 constant | 11 | 44 | in `ExtraOrbit`, flow.c | 18 |  |  |  |  | all |
| `$E4A0` | same | 13 | 48 | in `ExtraOrbit`, flow.c | 18 |  |  |  |  | all |
| `$E4D0` | near | 10 | 36 | in `ExtraOrbit`, flow.c | 18 |  |  |  |  | all |
| `$E514` | near | 4 | 14 | in `ExtraOrbit`, flow.c | 18 |  |  |  |  | all |
| `$E522` `TitlePictureLoad` | same | 13 | 50 | `TitlePictureLoad`, flow.c | 04 | 478 | 478 | 478 | 478 |  |
| `$E554` `TitlePictureFree` | same | 3 | 12 | `TitlePictureFree`, flow.c | 05 |  | 855 | 855 | 855 |  |
| `$E560` `AttractTitle` | same | 17 | 64 | `AttractTitle`, flow.c | 05 | 705 | 705 | 705 | 705 |  |
| `$E5A0` | same, 3 constants | 7 | 28 | in `AttractTitle`, flow.c | 05 | 710 | 710 | 710 | 710 |  |
| `$E5BC` `TitleText` | same | 5 | 24 | `TitleText`, flow.c | 05 | 712 | 712 | 712 | 712 |  |
| `$E6BE` `PictureLoad` | same | 32 | 108 | `PictureLoad`, flow.c | 05 | 1218 | 855 | 855 | 855 |  |
| `$E72A` `PictureFree` | same | 4 | 16 | `PictureFree`, flow.c | 05 | 3152 | 855 | 855 | 855 |  |
| `$E73A` `PictureShow` | same | 47 | 168 | `PictureShow`, flow.c | 05 | 2391 | 855 | 855 | 855 |  |
| `$E7E2` `PictureShowImage` | same, 1 constant | 7 | 26 | `PictureShowImage`, flow.c | 05 | 2396 | 1121 | 1121 | 1121 |  |
| `$E7FC` `PictureShowText` | same | 8 | 32 | `PictureShowText`, flow.c | 05 | 2397 | 1122 | 1122 | 1122 |  |
| `$F346` | near | 6 | 16 | `TaskBurst`, flow.c | 11 |  | 3211 | 3031 | 8876 |  |
| `$F44C` `TaskSfxB` | near | 6 | 16 | `TaskBurst`, flow.c | 17 |  |  |  |  |  |

## Levels and maps

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|
| `$58A8` `LoadingScreen` | same | 15 | 64 | `LoadingScreen`, level.c | 06 | 3153 | 1637 | 1637 | 1405 |  |
| `$6758` `BossRecordSet` | same | 8 | 26 | `BossRecordSet`, level.c | 13 |  |  |  | 9557 |  |
| `$6772` `LevelRecordSet` | same | 6 | 20 | `LevelRecordSet`, level.c | 06 | 3157 | 1642 | 1642 | 1410 |  |
| `$6786` | same | 6 | 22 | `LevelLifts`, level.c | 07 | 3691 | 2206 | 2198 | 1970 |  |
| `$679C` | same | 11 | 34 | `LiftSpawn`, level.c | 07 | 3691 | 2206 | 2198 | 1970 |  |
| `$67BE` `LevelCellPairs` | same | 6 | 22 | `LevelCellPairs`, level.c | 07 | 3691 | 2206 | 2198 | 1970 |  |
| `$67D4` | same | 7 | 14 | `LevelCellPair`, level.c | 07 | 3691 | 2206 | 2198 | 1970 |  |
| `$67E2` `CellPairEnd` | same | 16 | 36 | `CellPairEnd`, level.c | 14 |  |  |  | 15540 |  |
| `$6806` | same | 15 | 38 | in `CellPairEnd`, level.c | 14 |  |  |  | 15540 |  |
| `$682C` | same | 2 | 6 | in `CellPairEnd`, level.c | 14 |  |  |  | 15540 |  |
| `$6832` | same | 4 | 14 | in `CellPairEnd`, level.c | 07 | 3692 | 2206 | 2198 | 1970 |  |
| `$6840` | same | 16 | 44 | `BobberSpawn`, level.c | 07 | 3692 | 2206 | 2198 | 1970 |  |
| `$686C` `EnemiesSpawn` | same | 11 | 34 | `EnemiesSpawn`, level.c | 07 | 3692 | 2206 | 2198 | 1970 |  |
| `$688E` `EnemySpawn` | near | 37 | 120 | `EnemySpawn`, level.c | 07 | 3692 | 2206 | 2198 | 1970 |  |
| `$6906` `TileMasksBuild` | same | 16 | 56 | `TileMasksBuild`, level.c | 02 | 1 | 1 | 1 | 1 |  |
| `$693E` `MapPackLoad` | near | 37 | 138 | `MapPackLoad`, level.c | 07 | 3505 | 1946 | 1947 | 1704 | 5 |
| `$69C8` `ExtraStageMapPack` | same | 6 | 16 | `ExtraStageMapPack`, level.c | 13 |  |  |  | 9557 |  |
| `$69D8` `LevelMapPack` | same | 20 | 48 | `LevelMapPack`, level.c | 06 | 3157 | 1642 | 1642 | 1410 |  |
| `$6A08` `MapPackRequest` | same | 2 | 6 | `MapPackRequest`, level.c | 06 | 3157 | 1642 | 1642 | 1410 |  |
| `$6A0E` | same | 2 | 6 | `MapPackUnref`, level.c | 12 | 4133 |  |  | 3536 |  |
| `$6A14` `MapPackFreeStale` | same | 6 | 16 | `MapPackFreeStale`, level.c | 05 | 1218 | 855 | 855 | 855 |  |
| `$6A24` `MapPackLoadPending` | same | 6 | 18 | `MapPackLoadPending`, level.c | 07 | 3505 | 1946 | 1947 | 1704 |  |
| `$6A36` `MapPackFree` | same | 9 | 34 | `MapPackFree`, level.c | 12 | 4133 |  |  | 4193 |  |
| `$6A58` `LevelFloors` | same | 9 | 28 | `LevelFloors`, level.c | 07 | 3691 | 2205 | 2197 | 1969 |  |
| `$6A74` `LevelFlowers` | same | 38 | 114 | `LevelFlowers`, level.c | 07 | 3691 | 2205 | 2197 | 1969 |  |
| `$6AE6` `LevelLadders` | same | 32 | 80 | `LevelLadders`, level.c | 07 | 3691 | 2205 | 2197 | 1969 |  |
| `$6B36` `LadderDraw` | same | 12 | 32 | `LadderDraw`, level.c | 07 | 3691 | 2205 | 2197 | 1969 |  |
| `$6B56` | same | 2 | 6 | in `LadderDraw`, level.c | 07 | 3691 | 2205 | 2197 | 1969 |  |
| `$A6AE` | same | 35 | 136 | `TaskLift`, level.c | 12 | 3692 |  |  | 5943 |  |
| `$A736` | near | 13 | 38 | `LiftShot`, level.c | 12 | 3718 |  |  | 6000 |  |
| `$A75C` | same | 33 | 132 | `TaskBobber`, level.c | 15 |  |  |  | 22741 |  |
| `$A7E0` | same | 6 | 32 | `TaskBobberMount`, level.c | 15 |  |  |  | 22797 |  |
| `$C996` `MapDraw` | same | 5 | 16 | `MapDraw`, level.c | 07 | 3688 | 2202 | 2194 | 1966 |  |
| `$C9A6` `MapDrawList` | near | 22 | 60 | `MapDrawList`, level.c | 07 | 3688 | 2202 | 2194 | 1966 |  |
| `$C9E2` `TileCopy` | new | 12 | 34 |  | 07 | 3688 | 2202 | 2194 | 1966 |  |
| `$CA04` | same | 24 | 58 | `FlowersAnimate`, level.c | 08 | 3717 | 2231 | 2223 | 1995 |  |
| `$CA3E` `TileDraw` | near | 41 | 112 | `TileDraw`, level.c | 07 | 3691 | 2205 | 2197 | 1969 |  |
| `$CAAE` | same, 1 constant | 7 | 22 | in `TileDraw`, level.c | 08 | 3717 | 2231 | 2223 | 1995 |  |
| `$CAE4` `TileBlit` | new | 29 | 76 |  | 07 | 3691 | 2205 | 2197 | 1969 |  |
| `$CBA2` | new | 17 | 50 |  | 06 | 1539 |  |  | 3543 |  |

## Players

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|
| `$A3B8` | same | 7 | 20 | `PlayerFlowers`, player.c | 08 | 3735 | 2249 | 2241 | 2013 |  |
| `$A3CC` | near | 49 | 154 | `FlowerPick`, player.c | 08 | 3735 | 2249 | 2241 | 2013 | 4 |
| `$A59E` | same | 28 | 106 | `TaskCarried`, player.c | 11 | 4022 | 3124 | 2944 | 2892 |  |
| `$A60C` `TaskRodTip` | same | 7 | 30 | `TaskRodTip`, player.c | 10 | 3814 | 2908 | 2908 | 2207 |  |
| `$B0E0` | same | 13 | 46 | `ScorePopup`, player.c | 11 | 3813 | 3150 | 2970 | 3233 |  |
| `$B10E` | same | 21 | 72 | `TaskScorePopup`, player.c | 11 | 3814 | 3151 | 2971 | 3234 |  |
| `$B180` | same | 2 | 6 | `TaskLadderDown`, player.c | 10 |  |  |  |  |  |
| `$B186` | same | 47 | 164 | `TaskLadder`, player.c | 10 | 7313 | 2791 | 2792 | 2694 |  |
| `$B27A` | same | 30 | 126 | `TaskPlayerObject`, player.c | 08 | 3717 | 2231 | 2223 | 1995 |  |
| `$B2F8` | same | 8 | 18 | `PlayerSteps`, player.c | 10 | 3807 | 2901 | 2901 | 2201 |  |
| `$B30A` | near | 30 | 98 | `PlayerStep`, player.c | 08 | 3735 | 2249 | 2241 | 2013 |  |
| `$B36C` | same | 24 | 76 | `PlayerControl`, player.c | 08 | 3735 | 2249 | 2241 | 2013 |  |
| `$B3B8` | same | 5 | 12 | `CellPairHere`, player.c | 10 | 3878 | 2743 | 2743 | 2601 |  |
| `$B3C4` | same | 11 | 26 | `PairEndHere`, player.c | 10 | 3878 | 2743 | 2743 | 2601 |  |
| `$B3DE` `PlayerDie` | same | 26 | 82 | `PlayerDie`, player.c | 11 | 4024 | 3333 | 3319 | 3002 |  |
| `$B430` | same | 22 | 90 | `PlayerFlyStep`, player.c | 11 | 4055 | 3365 | 3352 | 3034 |  |
| `$B4BC` | same | 12 | 40 | `PlayerAppear`, player.c | 08 | 3717 | 2231 | 2223 | 1995 |  |
| `$B4E8` `PlayerRod` | same | 70 | 254 | `PlayerRod`, player.c | 10 | 3807 | 2901 | 2901 | 2201 |  |
| `$B5EC` `PlayerSmash` | same | 93 | 308 | `PlayerSmash`, player.c | 10 | 7313 | 2791 | 2791 | 2693 |  |
| `$B748` | near | 98 | 298 | `PlayerTerrain`, player.c | 08 | 3735 | 2249 | 2241 | 2013 |  |
| `$B878` | same | 61 | 230 | `PlayerMove`, player.c | 08 | 3735 | 2249 | 2241 | 2013 |  |

## Enemies and bosses

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|
| `$5E4A` | same | 1 | 2 | `EnemyShoot`, enemy.c | 11 | 3813 | 3121 | 2938 | 2886 |  |
| `$6B5C` `TaskBoss19` | same | 33 | 150 | `TaskBoss19`, enemy.c | 16 |  |  |  | 32517 |  |
| `$6BF2` | same | 81 | 290 | `Boss19Think`, enemy.c | 16 |  |  |  | 32681 | 9 |
| `$6D14` | same | 13 | 44 | `Boss19Hit`, enemy.c | 16 |  |  |  | 32781 | 5 |
| `$6D40` | same | 11 | 36 | in `Boss19Hit`, enemy.c | 16 |  |  |  | 32781 |  |
| `$6D64` | same | 12 | 46 | `Boss19Move`, enemy.c | 16 |  |  |  | 32781 |  |
| `$6D92` `Boss19Beaten` | same | 4 | 16 | `Boss19Beaten`, enemy.c | 19 |  |  |  |  | all |
| `$6DA2` | same | 30 | 114 | `TaskBoss19Fall`, enemy.c | 19 |  |  |  |  | all |
| `$6E14` | same | 10 | 30 | `Boss19Flicker`, enemy.c | 19 |  |  |  |  | all |
| `$6E38` | same | 12 | 36 | `Boss19Parts`, enemy.c | 19 |  |  |  |  | all |
| `$6E9C` | same | 15 | 62 | `TaskBoss19Part`, enemy.c | 19 |  |  |  |  | all |
| `$6EDA` | same | 7 | 20 | in `TaskBoss19Part`, enemy.c | 16 |  |  |  | 32781 |  |
| `$6EEE` | same | 24 | 108 | `TaskBoss19B`, enemy.c | 19 |  |  |  |  | all |
| `$6F5A` | same | 132 | 502 | `Boss19BThink`, enemy.c | 19 |  |  |  |  | all |
| `$715C` | same | 13 | 44 | `Boss19Hit`, enemy.c | 19 |  |  |  |  | all |
| `$7188` | same | 13 | 44 | in `Boss19Hit`, enemy.c | 19 |  |  |  |  | all |
| `$71B4` | new | 13 | 50 |  | 19 |  |  |  |  | all |
| `$71E6` | same | 12 | 50 | `Boss19Drift`, enemy.c | 19 |  |  |  |  | all |
| `$7218` | same | 7 | 20 | in `Boss19Drift`, enemy.c | 19 |  |  |  |  | all |
| `$722C` | same | 27 | 120 | `TaskBoss19C`, enemy.c | 19 |  |  |  |  | all |
| `$72A4` | same | 74 | 294 | `Boss19CThink`, enemy.c | 19 |  |  |  |  | all |
| `$73CA` | same | 35 | 110 | in `Boss19Next`, enemy.c | 19 |  |  |  |  | all |
| `$7438` | same | 13 | 44 | `Boss19Hit`, enemy.c | 20 |  |  |  |  | all |
| `$7464` | same | 12 | 40 | in `Boss19Hit`, enemy.c | 20 |  |  |  |  | all |
| `$748C` | same | 2 | 8 | in `Boss19Hit`, enemy.c | 20 |  |  |  |  | all |
| `$7494` | same | 16 | 60 | `TaskBoss19Halo`, enemy.c | 20 |  |  |  |  | all |
| `$74E4` | same | 2 | 8 | in `TaskBoss19Halo`, enemy.c | 20 |  |  |  |  | all |
| `$74EC` | same | 34 | 122 | `Boss19Hand`, enemy.c | 20 |  |  |  |  | all |
| `$756E` | same | 23 | 86 | `Boss19Shots`, enemy.c | 20 |  |  |  |  | all |
| `$75C4` | same | 4 | 12 | `Boss19WaitPose`, enemy.c | 20 |  |  |  |  | all |
| `$75D0` | same | 2 | 8 | in `Boss19WaitPose`, enemy.c | 20 |  |  |  |  | all |
| `$75D8` | same | 34 | 122 | `Boss19Hand`, enemy.c | 20 |  |  |  |  | all |
| `$768C` | same | 7 | 20 | in `Boss19Hand`, enemy.c | 20 |  |  |  |  | all |
| `$76A0` | same | 26 | 116 | `TaskBoss19D`, enemy.c | 20 |  |  |  |  | all |
| `$7714` | same | 48 | 184 | `Boss19DThink`, enemy.c | 20 |  |  |  |  | all |
| `$77CC` | same | 13 | 44 | `Boss19Hit`, enemy.c | 20 |  |  |  |  | all |
| `$77F8` | same | 12 | 40 | in `Boss19Hit`, enemy.c | 20 |  |  |  |  | all |
| `$7820` | same | 2 | 8 | in `Boss19Hit`, enemy.c | 20 |  |  |  |  | all |
| `$7828` | same | 30 | 106 | `TaskBoss19Mouth`, enemy.c | 20 |  |  |  |  | all |
| `$7892` | same | 2 | 8 | in `TaskBoss19Mouth`, enemy.c | 20 |  |  |  |  | all |
| `$789A` | same | 36 | 128 | `TaskBoss19Eyes`, enemy.c | 20 |  |  |  |  | all |
| `$794C` | same | 12 | 34 | `Boss19Rain`, enemy.c | 20 |  |  |  |  | all |
| `$796E` | same | 38 | 140 | `TaskBoss19Drop`, enemy.c | 20 |  |  |  |  | all |
| `$79FE` | same | 26 | 92 | `Boss19Fire`, enemy.c | 20 |  |  |  |  | all |
| `$7A5A` | same | 45 | 164 | `TaskBoss19Fireball`, enemy.c | 20 |  |  |  |  | all |
| `$7B02` `TaskBoss18` | same | 49 | 204 | `TaskBoss18`, enemy.c | 15 |  |  |  | 24910 |  |
| `$7BCE` | same | 159 | 590 | `Boss18Think`, enemy.c | 15 |  |  |  | 25074 | 22 |
| `$7E1C` | same | 21 | 68 | `Boss18Swing`, enemy.c | 15 |  |  |  |  |  |
| `$7E60` | same | 17 | 54 | `Boss18HoverCheck`, enemy.c | 15 |  |  |  |  |  |
| `$7E96` | same | 7 | 30 | in `Boss18HoverCheck`, enemy.c | 15 |  |  |  | 25074 |  |
| `$7EB4` | same | 14 | 62 | `TaskBoss18Arm`, enemy.c | 15 |  |  |  | 25074 | 1 |
| `$7EF2` | same | 2 | 8 | in `TaskBoss18Arm`, enemy.c | 15 |  |  |  | 25074 |  |
| `$7EFC` | same | 42 | 156 | `TaskBoss18Mouth`, enemy.c | 15 |  |  |  | 25074 |  |
| `$7F98` | same | 2 | 8 | in `TaskBoss18Mouth`, enemy.c | 15 |  |  |  | 25074 |  |
| `$7FA0` | same | 28 | 104 | `TaskBoss18Eye`, enemy.c | 15 |  |  |  | 25074 | 3 |
| `$801E` | same | 2 | 8 | in `TaskBoss18Eye`, enemy.c | 15 |  |  |  | 25074 |  |
| `$8026` | same | 33 | 118 | `TaskBoss18Eye`, enemy.c | 15 |  |  |  | 25074 | 3 |
| `$80AC` | same | 14 | 48 | `Boss18Hit`, enemy.c | 15 |  |  |  |  | 5 |
| `$80DC` | same | 12 | 40 | `Boss18RodCheck`, enemy.c | 15 |  |  |  |  |  |
| `$8104` `BossHitFlash` | same, 1 constant | 3 | 10 | `BossHitFlash`, enemy.c | 15 |  |  |  |  |  |
| `$810E` | same | 7 | 20 | in `BossHitFlash`, enemy.c | 15 |  |  |  |  |  |
| `$8122` `TaskBoss17` | same | 26 | 118 | `TaskBoss17`, enemy.c | 14 |  |  |  | 17746 |  |
| `$8198` `Boss17Think` | same | 72 | 272 | `Boss17Think`, enemy.c | 14 |  |  |  | 17910 | 1 |
| `$82A8` `Boss17Move` | same | 45 | 162 | `Boss17Move`, enemy.c | 14 |  |  |  |  |  |
| `$834A` `BossPartsOut` | same | 14 | 54 | `BossPartsOut`, enemy.c | 14 |  |  |  |  |  |
| `$8380` `TaskBossPart` | same | 28 | 98 | `TaskBossPart`, enemy.c | 14 |  |  |  |  |  |
| `$8416` `BossPartStep` | same | 17 | 62 | `BossPartStep`, enemy.c | 14 |  |  |  |  |  |
| `$8454` `BossSpoutOut` | same | 13 | 42 | `BossSpoutOut`, enemy.c | 14 |  |  |  |  |  |
| `$847E` `TaskBossSpout` | near | 26 | 102 | `TaskBossSpout`, enemy.c | 14 |  |  |  |  |  |
| `$84EA` | same | 7 | 30 | in `TaskBossSpout`, enemy.c | 14 |  |  |  |  |  |
| `$8508` `Boss17Hit` | same | 14 | 48 | `Boss17Hit`, enemy.c | 14 |  |  |  |  |  |
| `$8538` | same | 17 | 58 | in `Boss17Hit`, enemy.c | 14 |  |  |  |  |  |
| `$8572` `BossPartCheck` | same | 12 | 40 | `BossPartCheck`, enemy.c | 14 |  |  |  |  |  |
| `$859A` `TaskBoss16` | same | 26 | 100 | `TaskBoss16`, enemy.c | 13 |  |  |  | 9824 |  |
| `$85FE` | near | 116 | 408 | `BossThink`, enemy.c | 13 |  |  |  | 9870 | 1 |
| `$8796` | same | 38 | 124 | `BossMove`, enemy.c | 13 |  |  |  | 9936 |  |
| `$8812` | same | 4 | 12 | in `BossMove`, enemy.c | 13 |  |  |  |  |  |
| `$881E` | same | 8 | 22 | in `BossMove`, enemy.c | 13 |  |  |  | 10076 |  |
| `$8834` | same | 4 | 12 | `BossPlayerPast`, enemy.c | 13 |  |  |  | 10076 |  |
| `$8840` | same | 8 | 22 | in `BossPlayerPast`, enemy.c | 13 |  |  |  | 10076 |  |
| `$8856` | same | 9 | 26 | `BossSlot`, enemy.c | 13 |  |  |  | 10076 |  |
| `$8870` | same | 15 | 52 | `BossLetOutCheck`, enemy.c | 13 |  |  |  | 9936 |  |
| `$88A4` | same | 31 | 110 | `BossHit`, enemy.c | 13 |  |  |  | 9936 |  |
| `$8912` | same | 7 | 20 | `BossTouch`, enemy.c | 13 |  |  |  | 9936 |  |
| `$8926` `TaskBossMinion` | same | 29 | 118 | `TaskBossMinion`, enemy.c | 13 |  |  |  | 9958 |  |
| `$899C` | same | 98 | 360 | `MinionThink`, enemy.c | 13 |  |  |  | 9958 | 7 |
| `$8B18` `MinionDrop` | same | 106 | 368 | `MinionDrop`, enemy.c | 13 |  |  |  |  | 17 |
| `$8C88` | same | 7 | 20 | `BossTouch`, enemy.c | 13 |  |  |  | 9958 |  |
| `$8C9C` | same | 17 | 64 | `MinionCaught`, enemy.c | 13 |  |  |  | 9958 |  |
| `$8CDC` | same | 16 | 60 | in `MinionCaught`, enemy.c | 13 |  |  |  | 9998 |  |
| `$8D18` | same | 6 | 18 | in `MinionCaught`, enemy.c | 13 |  |  |  | 9998 |  |
| `$8D2A` `TaskEnemy` | same | 57 | 218 | `TaskEnemy`, enemy.c | 08 | 3693 | 2207 | 2199 | 1971 |  |
| `$8E04` | same | 207 | 720 | `EnemyThink`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 7 |
| `$90DC` `EnemyCaught` | same | 56 | 200 | `EnemyCaught`, enemy.c | 11 | 4016 | 3122 | 2940 | 2887 | 1 |
| `$91A4` `EnemySmashed` | same | 299 | 1000 | `EnemySmashed`, enemy.c | 11 | 3875 | 3151 | 2971 | 3003 | 2 |
| `$9608` | same | 9 | 24 | `EnemyChargeTimer`, enemy.c | 08 | 3717 | 2231 | 2223 | 1995 |  |
| `$9620` | same | 10 | 30 | `EnemyWaitTimer`, enemy.c | 08 | 3717 | 2231 | 2223 | 1995 |  |
| `$963E` | same | 19 | 50 | `EnemyFall`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$9670` | same | 10 | 34 | `EnemyLifts`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$9692` | same | 3 | 8 | in `EnemyLifts`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 |  |
| `$969A` | same | 3 | 8 | in `EnemyLifts`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$96A2` | same | 22 | 60 | in `EnemyLifts`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$96DE` `EnemyHitSwung` | same | 15 | 50 | `EnemyHitSwung`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$9710` `EnemyHitHeld` | same | 36 | 126 | `EnemyHitHeld`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$978E` | same | 19 | 74 | `EnemyLook`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 6 |
| `$97D8` | same | 11 | 36 | `EnemyHitBeam`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$97FC` `PlayerHolding` | same | 6 | 20 | `PlayerHolding`, enemy.c | 09 | 3718 | 2271 | 2263 | 2035 |  |
| `$9810` | same | 20 | 46 | in `PlayerHolding`, enemy.c | 09 | 3718 | 2271 | 2263 | 2035 |  |
| `$983E` `PlayerSwinging` | same | 6 | 20 | `PlayerSwinging`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$9852` | same | 22 | 52 | in `PlayerSwinging`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$9886` | same | 4 | 12 | `BeamOn`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$9892` | same | 30 | 74 | in `BeamOn`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$98DC` | same | 6 | 20 | in `BeamOn`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$98F0` | same | 21 | 56 | in `BeamOn`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$9928` `EnemyTouch` | same | 15 | 52 | `EnemyTouch`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$995C` `PlayerTouching` | same | 6 | 20 | `PlayerTouching`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$9970` | same | 18 | 42 | in `PlayerTouching`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 |  |
| `$999A` | same | 6 | 20 | `PlayerNear`, enemy.c | 11 |  | 3237 | 3057 | 8901 |  |
| `$99AE` | same | 18 | 40 | in `PlayerNear`, enemy.c | 11 |  | 3237 | 3057 | 8901 |  |
| `$99D6` | same | 15 | 58 | `TaskCaughtGlow`, enemy.c | 11 | 4016 | 3122 | 2939 | 2887 |  |
| `$9A1A` | same | 80 | 290 | `EnemyWaitTick`, enemy.c | 09 | 3782 | 2305 | 2297 | 2069 |  |
| `$9B3C` | same | 5 | 14 | `SeenBy`, enemy.c | 12 | 3874 |  |  | 5054 |  |
| `$9B4A` | same | 13 | 38 | `SeenAbove`, enemy.c | 12 | 3896 |  |  | 5054 |  |
| `$9B70` | same | 16 | 50 | `SeenAheadBelow`, enemy.c | 12 | 3874 |  |  | 5054 |  |
| `$9BA2` | same | 13 | 42 | `SeenLevel`, enemy.c | 12 | 7331 |  |  | 11613 |  |
| `$9BCC` | same | 15 | 50 | `SeenFar`, enemy.c | 14 | 14347 |  |  | 22029 |  |
| `$9BFE` | same | 50 | 164 | `EnemyChargeTick`, enemy.c | 09 | 3782 | 2305 | 2297 | 2069 |  |
| `$9CA2` | near | 36 | 106 | `EnemyTurn`, enemy.c | 09 | 3782 | 2305 | 2297 | 2069 |  |
| `$9D0C` | same | 54 | 146 | `EnemyChooseDir`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 |  |
| `$9D9E` | same | 7 | 22 | `EnemyTry`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 |  |
| `$9DB4` | same | 61 | 208 | `EnemyGo`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 |  |
| `$9E84` | same | 29 | 94 | `EnemyLevelWith`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 | 5 |
| `$9EE2` | same | 13 | 42 | `EnemyLiftChase`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 |  |
| `$9F0C` | same | 6 | 20 | `LiftBelow`, enemy.c | 11 | 4006 | 2876 | 2932 | 3093 |  |
| `$9F20` | same | 16 | 38 | in `LiftBelow`, enemy.c | 11 | 4006 | 2876 | 2932 | 3093 |  |
| `$9F5E` | same | 6 | 22 | in `LiftBelow`, enemy.c | 12 | 3883 |  | 3452 | 6156 |  |
| `$9F74` | near | 10 | 38 | `EnemyTargetY`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 |  |
| `$9F9A` | same | 10 | 26 | `EnemyClampX`, enemy.c | 15 |  |  |  | 20173 | 2 |
| `$9FB4` | same | 35 | 142 | `TaskThrow`, enemy.c | 12 | 3915 |  |  | 5165 |  |
| `$A046` | same | 22 | 82 | `TaskShotUp`, enemy.c | 15 |  |  |  |  |  |
| `$A09C` | same | 44 | 178 | `TaskBoomerang`, enemy.c | 15 |  |  |  | 22685 |  |
| `$A154` | same | 18 | 76 | `TaskEnemyLetOut`, enemy.c | 13 |  |  |  | 9452 |  |
| `$A1A0` | same | 31 | 96 | in `TaskEnemyLetOut`, enemy.c | 15 |  |  |  | 19656 |  |
| `$A204` | same | 36 | 120 | `Reach`, enemy.c | 12 | 7682 |  |  |  |  |
| `$A27C` | same | 14 | 54 | `TaskReachMiddle`, enemy.c | 12 | 7682 |  |  |  |  |
| `$A630` | same | 8 | 30 | `TaskSmashPieces`, enemy.c | 11 | 3814 | 3211 | 3031 | 6089 |  |
| `$B22A` | same | 21 | 76 | `EnemyAppear`, enemy.c | 08 | 3723 | 2247 | 2239 | 2011 |  |
| `$BEEA` | same | 8 | 22 | `PlayerPick`, enemy.c | 08 | 3717 | 2231 | 2223 | 1995 | 1 |
| `$BF00` | same | 9 | 22 | `PlayerOther`, enemy.c | 08 | 3717 | 2231 | 2223 | 1995 |  |
| `$C744` `TaskFlash` | same | 8 | 28 | `TaskFlash`, enemy.c | 13 |  |  |  |  |  |

## Bonuses

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|
| `$A800` | same | 25 | 96 | `TaskBonusBlast`, bonus.c | 11 |  |  | 3031 |  |  |
| `$A860` | same | 4 | 10 | in `TaskBonusBlast`, bonus.c | 17 |  |  |  |  |  |
| `$A86A` | same | 4 | 20 | `BlastStep`, bonus.c | 17 |  |  |  |  |  |
| `$A87E` | same | 43 | 164 | `TaskBonusBeam`, bonus.c | 12 |  | 3211 |  |  |  |
| `$A92A` `TaskBonusBall` | same | 66 | 240 | `TaskBonusBall`, bonus.c | 12 |  |  |  | 8876 |  |
| `$AA22` `TaskBonus6` | near | 30 | 104 | `TaskBonus6`, bonus.c | 15 |  |  |  | 19629 |  |
| `$AA8A` | same | 17 | 50 | `BonusBolt`, bonus.c | 17 |  |  |  |  |  |
| `$AABC` | same | 14 | 42 | `BoltAim`, bonus.c | 17 |  |  |  |  |  |
| `$AAE6` | same | 26 | 98 | `TaskBonusBolt`, bonus.c | 17 |  |  |  |  |  |
| `$AB48` `TaskBonus4` | same | 21 | 70 | `TaskBonus4`, bonus.c | 16 |  |  |  | 31552 |  |
| `$AB8E` | same | 12 | 38 | in `TaskBonus4`, bonus.c | 17 |  |  |  |  |  |
| `$ABB4` | same, 4 constants | 60 | 192 | `TaskBonusBall4`, bonus.c | 17 |  |  |  |  |  |
| `$AC74` | same | 14 | 38 | `BallWall`, bonus.c | 17 |  |  |  |  |  |
| `$ACA0` `TaskBonus5` | same | 31 | 108 | `TaskBonus5`, bonus.c | 17 |  |  |  |  |  |
| `$AD10` | same | 20 | 60 | `BonusSpark`, bonus.c | 17 |  |  |  |  |  |
| `$AD4C` | same | 27 | 100 | `TaskBonusSpark`, bonus.c | 17 |  |  |  |  |  |
| `$ADB0` `TaskBonusSpread` | same | 23 | 86 | `TaskBonusSpread`, bonus.c | 17 |  |  |  |  | all |
| `$AE06` | same | 10 | 34 | `BonusHalf`, bonus.c | 17 |  |  |  |  | all |
| `$AE28` `TaskBonusHalf` | same | 20 | 70 | `TaskBonusHalf`, bonus.c | 17 |  |  |  |  | all |
| `$AE72` | same | 41 | 120 | `BonusOut`, bonus.c | 11 |  | 3211 | 3031 | 8876 |  |
| `$AEEA` | same | 26 | 84 | `BonusTaken`, bonus.c | 11 |  | 3237 | 3057 | 8901 |  |
| `$AF3E` | same | 40 | 126 | in `BonusTaken`, bonus.c | 18 |  |  |  |  | all |
| `$AFBC` | same | 17 | 70 | `ExtraShow`, bonus.c | 18 |  |  |  |  | all |
| `$B002` | same, 1 constant | 19 | 60 | `ExtraTaken`, bonus.c | 18 |  |  |  |  | all |
| `$B03E` | same | 38 | 118 | `TaskBonusPoints`, bonus.c | 17 |  |  |  |  |  |
| `$B0B4` | same, 1 constant | 11 | 34 | `PointsTaken`, bonus.c | 17 |  |  |  |  |  |

## HUD and text

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|
| `$B978` `TaskHud` | same | 14 | 38 | `TaskHud`, hud.c | 03 | 2 | 2 | 2 | 2 |  |
| `$B9A2` `HudDrawLevel` | near | 30 | 110 | `HudDrawLevel`, hud.c | 03 | 2 | 2 | 2 | 2 | 3 |
| `$BA1E` `HudDrawScores` | same | 3 | 10 | `HudDrawScores`, hud.c | 03 | 2 | 2 | 2 | 2 |  |
| `$BA28` `HudDrawScore` | near | 27 | 98 | `HudDrawScore`, hud.c | done | 2 | 2 | 2 | 2 | 3 |
| `$BA92` `HudDrawLives` | same | 3 | 10 | `HudDrawLives`, hud.c | 03 | 2 | 2 | 2 | 2 |  |
| `$BA9C` `HudDrawLivesOne` | new | 52 | 196 |  | 03 | 2 | 2 | 2 | 2 | 22 |
| `$BB60` `HudDrawExtras` | same | 3 | 10 | `HudDrawExtras`, hud.c | 03 | 2 | 2 | 2 | 2 |  |
| `$BB6A` `HudDrawExtra` | near | 40 | 132 | `HudDrawExtra`, hud.c | 03 | 2 | 2 | 2 | 2 |  |
| `$BBF4` `HudDrawPaused` | near | 21 | 82 | `HudDrawPaused`, hud.c | 03 | 2 | 2 | 2 | 2 |  |
| `$BC56` `HudDrawCheat` | near | 21 | 82 | `HudDrawPaused`, hud.c | 03 | 2 | 2 | 2 | 2 |  |
| `$D7D6` `TextNumber` | same | 7 | 26 | `TextNumber`, gfx.c | 08 |  | 2219 | 2211 | 1981 |  |
| `$D7F0` `TextPrint` | same | 10 | 20 | `TextPrint`, gfx.c | 08 | 3703 | 2217 | 2209 | 1981 |  |
| `$D804` `TextChar` | same | 11 | 44 | `TextChar`, gfx.c | 08 | 3703 | 2217 | 2209 | 1981 | 1 |
| `$D830` `TextInit` | near | 4 | 18 | `TextInit`, gfx.c | 02 | 1 | 1 | 1 | 1 |  |
| `$D842` `HudPanelDraw` | new | 10 | 36 |  | 08 | 3703 | 2217 | 2209 | 1981 |  |
| `$D866` `TextGlyph` | new | 7 | 22 |  | 08 | 3703 | 2217 | 2209 | 1981 |  |
| `$D8DC` `BigGlyph` | new | 4 | 16 |  | 03 | 6 | 6 | 6 | 6 |  |
| `$D8EC` | new | 53 | 134 |  | 03 | 6 | 6 | 6 | 6 |  |
| `$D972` `TextToLists` | same | 4 | 20 | `TextToLists`, gfx.c | 02 | 1 | 1 | 1 | 1 |  |
| `$D986` `TextToScreen` | same | 5 | 18 | `TextToScreen`, gfx.c | 05 | 712 | 712 | 712 | 712 |  |
| `$D998` `NumberFormat` | same | 19 | 54 | `NumberFormat`, gfx.c | 06 | 1532 | 2219 | 2211 | 1981 |  |
| `$D9CE` `NumberDigit` | same | 16 | 34 | `NumberDigit`, gfx.c | 06 | 1532 | 2219 | 2211 | 1981 |  |
| `$D9F0` | same | 4 | 12 | `PrintNumber`, gfx.c | 06 | 1532 |  |  | 33533 |  |
| `$D9FC` `PrintString` | same | 13 | 34 | `PrintString`, gfx.c | 03 | 6 | 6 | 6 | 6 |  |
| `$DA1E` | same | 1 | 2 | `PrintSpace`, gfx.c | 06 | 1532 |  |  | 33533 |  |
| `$DA20` `PrintChar` | same | 16 | 54 | `PrintChar`, gfx.c | 03 | 6 | 6 | 6 | 6 |  |
| `$DA56` `ToUpper` | same | 6 | 18 | `ToUpper`, gfx.c | 03 | 6 | 6 | 6 | 6 |  |

## Music and sound

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|
| `$EDB6` `PaletteSplitsClear` | same | 2 | 6 | `PaletteSplitsClear`, music.c | 05 | 1218 | 855 | 855 | 855 |  |
| `$EEF4` `PlaySfx` | near | 36 | 112 | `PlaySfx`, music.c | 10 | 3813 | 2791 | 2792 | 2207 |  |
| `$EF64` `SfxWaitFrame` | same | 1 | 4 | `SfxWaitFrame`, music.c | 10 | 3814 | 2792 | 2793 | 2208 |  |
| `$EF68` | near | 5 | 16 | `SfxCheck`, music.c | 10 | 3814 | 2792 | 2793 | 2208 |  |
| `$EF78` `SfxEnd` | same | 2 | 8 | `SfxEnd`, music.c | 10 | 3826 | 2804 | 2805 | 2220 |  |
| `$EF80` `AudioInit` | near | 10 | 32 | `AudioInit`, music.c | 02 | 1 | 1 | 1 | 1 |  |
| `$EFA0` `ChannelInit` | new | 23 | 62 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$EFDE` `ChannelStop` | new | 6 | 20 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$EFF2` `ChannelAlloc` | new | 32 | 106 |  | 05 | 707 | 707 | 707 | 707 |  |
| `$F05C` `ChannelPeriodSet` | new | 9 | 28 |  | 05 | 707 | 707 | 707 | 707 |  |
| `$F078` `ChannelNoteSet` | new | 10 | 24 |  | 05 | 707 | 707 | 707 | 707 |  |
| `$F210` `ChannelVolumeSet` | new | 5 | 16 |  | 05 | 707 | 707 | 707 | 707 |  |
| `$F220` `ChannelToneOn` | new | 6 | 22 |  | 03 |  |  |  |  | all |
| `$F236` `ChannelToneOff` | new | 6 | 22 |  | 10 | 3814 | 2792 | 2793 | 2695 |  |
| `$F24C` `ChannelNoiseOn` | new | 6 | 22 |  | 10 | 3814 | 2792 | 2793 | 2695 |  |
| `$F262` `ChannelNoiseOff` | new | 6 | 22 |  | 03 |  |  |  |  | all |
| `$F278` | new | 15 | 44 |  | 10 | 3814 | 2908 | 2908 | 2208 |  |
| `$F2A4` | new | 13 | 40 |  | 11 | 3816 |  |  | 2814 |  |
| `$F2CC` | new | 19 | 58 |  | 11 |  | 3222 | 3042 | 8887 |  |
| `$F306` | new | 8 | 20 |  | 11 |  | 3151 | 2971 | 3234 |  |
| `$F31A` | new | 11 | 32 |  | 11 |  | 3151 | 2971 | 3234 |  |
| `$F356` | new | 10 | 28 |  | 11 |  | 3211 | 3031 | 8876 |  |
| `$F380` | near | 6 | 16 | `TaskSfxBonusTaken`, music.c | 12 | 3915 |  |  | 7585 |  |
| `$F390` | new | 10 | 28 |  | 12 | 3915 |  |  | 7585 |  |
| `$F3BC` `TaskSfxLiftShot` | new | 13 | 44 |  | 12 | 3814 |  |  | 6089 |  |
| `$F3E8` | new | 17 | 54 |  | 14 |  |  |  | 15354 |  |
| `$F41E` `TaskSfx9` | new | 16 | 46 |  | 17 |  |  |  |  |  |
| `$F45C` | new | 6 | 20 |  | 17 |  |  |  |  |  |
| `$F470` | same | 2 | 8 | `SfxEnd`, music.c | 17 |  |  |  |  |  |
| `$F478` `TaskSfxBounce` | new | 14 | 48 |  | 14 |  |  |  | 15310 |  |
| `$F4A8` | new | 16 | 50 |  | 10 | 7314 | 2792 | 2793 | 2695 |  |
| `$FD0A` `TaskMusic` | near | 33 | 112 | `TaskMusic`, music.c | 03 | 2 | 2 | 2 | 2 | 14 |
| `$FD7A` `MusicSetSong` | near | 13 | 44 | `MusicSetSong`, music.c | 03 | 2 | 2 | 2 | 2 |  |
| `$FE46` `MusicInitVoices` | same | 22 | 62 | `MusicInitVoices`, music.c | 03 | 2 | 2 | 2 | 2 |  |
| `$FE84` `VoiceInit` | near | 25 | 122 | `VoiceInit`, music.c | 03 | 2 | 2 | 2 | 2 |  |
| `$FEFE` `MusicTick` | same | 7 | 22 | `MusicTick`, music.c | 03 | 3 | 3 | 3 | 3 |  |
| `$FF14` `MusicStep` | same | 7 | 22 | `MusicStep`, music.c | 03 | 3 | 3 | 3 | 3 |  |
| `$FF2A` | same | 3 | 10 | in `MusicStep`, music.c | 03 | 3 | 3 | 3 | 3 |  |
| `$FF34` `VoiceSequence` | same | 20 | 54 | `VoiceSequence`, music.c | 03 | 3 | 3 | 3 | 3 |  |
| `$FF6A` `VoiceNoteOn` | near | 28 | 98 | `VoiceNoteOn`, music.c | 05 | 707 | 707 | 707 | 707 |  |
| `$FFCC` `VoiceUpdate` | near | 49 | 164 | `VoiceUpdate`, music.c | 03 | 3 | 3 | 3 | 3 | 1 |
| `$10170` `MusicCmdLoop` | same | 8 | 24 | `MusicCmdLoop`, music.c | 05 | 711 | 711 | 711 | 711 |  |
| `$10188` | same | 10 | 30 | `MusicCmdLoopEnd`, music.c | 07 | 1863 | 2616 | 2608 | 2380 |  |
| `$101A6` `MusicCmdEnd` | same | 10 | 28 | `MusicCmdEnd`, music.c | 03 | 3 | 3 | 3 | 3 |  |
| `$101C2` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  | 2232 | 2224 | 1996 |  |
| `$101C8` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  |  |  |  | all |
| `$101CE` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  |  |  |  | all |
| `$101D4` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  |  |  |  | all |
| `$101DA` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 | 867 | 867 | 867 | 867 |  |
| `$101E0` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  |  |  | 4245 |  |
| `$101E6` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 | 707 | 707 | 707 | 707 |  |
| `$101EC` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  |  |  |  | all |
| `$101F2` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  |  |  |  | all |
| `$101F8` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  | 2232 | 2224 | 1996 |  |
| `$101FE` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  | 2232 | 2224 | 1996 |  |
| `$10204` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  | 2232 | 2224 | 1996 |  |
| `$1020A` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 | 707 | 707 | 707 | 707 |  |
| `$10210` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 | 707 | 707 | 707 | 707 |  |
| `$10216` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 | 707 | 707 | 707 | 707 |  |
| `$1021C` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 | 707 | 707 | 707 | 707 |  |

## Drawing, screens and colours

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|
| `$551E` `TaskRender` | same | 14 | 56 | `TaskRenderLoop`, gfx.c | 03 | 2 | 2 | 2 | 2 |  |
| `$5556` `TaskCopperSwap` | near | 14 | 48 | `TaskCopperSwapLoop`, gfx.c | 03 | 2 | 2 | 2 | 2 |  |
| `$5586` | same | 5 | 12 | in `TaskCopperSwapLoop`, gfx.c | 05 | 3153 | 855 | 855 | 855 |  |
| `$5D18` `TaskListSort` | same | 24 | 68 | `TaskListSort`, gfx.c | 03 | 2 | 2 | 2 | 2 |  |
| `$A4E6` | new | 9 | 38 |  | 18 |  |  |  |  | all |
| `$C5BA` | new | 16 | 46 |  | 05 | 710 | 710 | 710 | 710 |  |
| `$C5E8` `PictureBlit` | new | 30 | 82 |  | 05 | 710 | 710 | 710 | 710 | 3 |
| `$C63A` | near | 4 | 14 | in `PictureBlit`, gfx.c | 05 |  |  |  |  | all |
| `$C648` `CopperInit` | same | 11 | 46 | `CopperInit`, gfx.c | 02 | 1 | 1 | 1 | 1 |  |
| `$C676` `ScreenInit` | new | 14 | 44 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C6A2` `BossScreenAlloc` | same | 4 | 16 | `BossScreenAlloc`, gfx.c | 13 |  |  |  | 9807 |  |
| `$C6B2` `BossScreenFree` | new | 6 | 24 |  | 13 |  |  |  | 10512 |  |
| `$C6CA` `PaletteSet` | new | 10 | 30 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C6E8` `ColorToSte` | new | 9 | 20 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C6FC` | new | 3 | 8 |  | 06 | 1527 |  |  | 33325 |  |
| `$C704` `ScreenClear` | new | 16 | 50 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$C736` | same | 4 | 14 | in `ScreenBlit`, gfx.c | 05 |  |  |  |  |  |
| `$C760` `FadeOut` | same | 6 | 26 | `FadeOut`, gfx.c | 05 | 3692 | 1101 | 1101 | 1101 |  |
| `$C77A` `PaletteRefresh` | same | 2 | 8 | `PaletteRefresh`, gfx.c | 03 | 7 | 7 | 7 | 7 |  |
| `$C782` `FadeIn` | same | 6 | 20 | `FadeInFrom`, gfx.c | 03 | 7 | 7 | 7 | 7 |  |
| `$C796` `ColorTint` | same | 5 | 12 | `ColorTint`, gfx.c | 02 | 1 | 1 | 1 | 1 |  |
| `$C7A2` `ColorScale` | same | 1 | 4 | `ColorScale`, gfx.c | 02 | 1 | 1 | 1 | 1 |  |
| `$C7A6` `ColorScaleBy` | same | 7 | 14 | `ColorScaleBy`, gfx.c | 02 | 1 | 1 | 1 | 1 |  |
| `$C7B4` `ColorScaleNibble` | same | 10 | 22 | `ColorScaleNibble`, gfx.c | 02 | 1 | 1 | 1 | 1 |  |
| `$C7CA` `BlitQueueAdd` | near | 10 | 32 | `BlitQueueAdd`, gfx.c | 03 | 2 | 2 | 2 | 2 |  |
| `$C7EA` `BlitQueuePut` | same | 7 | 18 | `BlitQueuePut`, gfx.c | 03 | 2 | 2 | 2 | 2 |  |
| `$C7FC` `BlitQueueWait` | same | 9 | 28 | `BlitQueueWait`, gfx.c | 02 | 1 | 1 | 1 | 1 |  |
| `$CB30` | near | 11 | 38 | in `LevelSlideIn`, gfx.c | 12 |  |  |  | 3542 |  |
| `$CB56` `TaskScrollIn` | near | 14 | 40 | `TaskScrollIn`, gfx.c | 12 |  |  |  | 3543 |  |
| `$CB7E` | near | 12 | 36 | `ScrollRun`, gfx.c | 12 |  |  |  | 3543 |  |
| `$CBD4` | near | 7 | 24 | `PlayAreaRestore`, gfx.c | 07 | 1739 |  |  | 3598 |  |
| `$CBEC` `QueueClearBoth` | new | 5 | 16 |  | 08 | 3703 | 2217 | 2209 | 1981 |  |
| `$CC90` `SpriteDraw` | new | 42 | 120 |  | 06 | 1741 | 1643 | 1643 | 1411 |  |
| `$CE98` `SpriteDrawWide` | new | 224 | 500 |  | 10 | 3818 | 2913 | 2913 | 2213 | 2 |
| `$D08C` `SpriteDraw32` | new | 437 | 1050 |  | done | 1741 | 1643 | 1643 | 1411 |  |
| `$D4A6` `SpriteDraw16` | new | 241 | 560 |  | 08 | 3717 | 2231 | 2223 | 1995 |  |
| `$D6D6` `LinesCopy` | new | 44 | 124 |  | 06 | 1539 | 1645 | 1645 | 1413 |  |
| `$D752` `BlockCopy` | new | 21 | 46 |  | 03 | 3 | 3 | 3 | 3 |  |
| `$D780` `BlitQueueRun` | new | 15 | 40 |  | 03 | 2 | 2 | 2 | 2 |  |
| `$D7A8` `QueueInit` | same | 4 | 12 | `QueueInit`, gfx.c | 02 | 1 | 1 | 1 | 1 |  |
| `$E652` `ColorCycle` | near | 9 | 26 | `ColorCycle`, gfx.c | 03 | 2 | 2 | 2 | 2 |  |
| `$E66C` `ColorRotate` | near | 7 | 18 | `ColorRotate`, gfx.c | 05 | 724 | 724 | 724 | 724 |  |
| `$E69E` | same | 2 | 8 | in `ColorRotate`, gfx.c | 05 | 710 | 710 | 710 | 710 |  |
| `$E6A6` | same | 2 | 8 | in `ColorRotate`, gfx.c | 05 | 1218 | 855 | 855 | 855 |  |
| `$E6AE` | same | 2 | 8 | in `ColorRotate`, gfx.c | 05 | 2396 | 1121 | 1121 | 1121 |  |
| `$E6B6` | same | 2 | 8 | in `ColorRotate`, gfx.c | 06 | 3152 | 1637 | 1637 | 1405 |  |
| `$EDA8` `PaletteSplitsSet` | new | 3 | 14 |  | 05 | 710 | 710 | 710 | 710 |  |
| `$EDBC` `VblPalette` | new | 14 | 58 |  | 02 | 1 | 1 | 1 | 1 |  |
| `$EDF6` `TimerBInt` | new | 25 | 86 |  | 05 | 711 | 711 | 711 | 711 |  |
