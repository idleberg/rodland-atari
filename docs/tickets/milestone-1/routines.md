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
| Enemies and bosses | 150 | 3,741 | 188 | 0 | 3,929 | 13,818 |
| Bonuses | 26 | 629 | 30 | 0 | 659 | 2,232 |
| HUD and text | 27 | 135 | 143 | 126 | 404 | 1,330 |
| Music and sound | 60 | 126 | 205 | 277 | 608 | 1,946 |
| Drawing, screens and colours | 49 | 127 | 88 | 1,184 | 1,399 | 3,640 |
| All | 602 | 7,440 | 1,970 | 2,363 | 11,773 | 38,600 |

## Start, memory and the VBL

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `$4EB4` `MainInit` | near | 18 | 74 | `MainInit`, frame.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$4EFE` | same | 2 | 6 | `MainInit`, frame.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$55D6` `VarsClear` | same, 1 constant | 7 | 24 | `VarsClear`, frame.c | 02 |  |  |  |  |  |  | all |
| `$59AA` `HardwareInit` | new | 19 | 66 |  | 02 |  |  |  |  |  |  | all |
| `$59FA` `MemInit` | same | 6 | 24 | `MemInit`, frame.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$5A56` `AllocMemClear` | same | 13 | 30 | `AllocMemClear`, frame.c | 04 | 276 | 276 | 276 | 276 | 276 | 276 |  |
| `$5A74` `AllocMemWait` | near | 8 | 20 | `AllocMemWait`, frame.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 | 3 |
| `$5A88` `AllocMem` | near | 25 | 68 | `AllocMem`, frame.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$5ACC` `FreeMem` | near | 25 | 64 | `FreeMem`, frame.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$5B0C` `MemMerge` | same | 8 | 24 | `MemMerge`, frame.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$5B24` `MemLargest` | new | 3 | 8 |  | 04 | 8 | 8 | 8 | 8 | 8 | 8 |  |
| `$5B2C` | new | 18 | 46 |  | 04 | 8 | 8 | 8 | 8 | 8 | 8 |  |
| `$5B5A` `MemAddRegion` | same | 8 | 22 | `MemAddRegion`, frame.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$5B70` `FreeListsInit` | near | 4 | 12 | `FreeListsInit`, frame.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C45A` `KeyboardInt` | new | 32 | 96 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 | 4 |
| `$C4BA` | new | 3 | 10 |  | 02 |  |  |  |  |  |  | all |
| `$C4C4` | new | 5 | 14 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 | 3 |
| `$C4D2` | new | 4 | 12 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C4DE` | new | 4 | 10 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C4E8` `JoyReplyByte` | new | 15 | 48 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 | 1 |
| `$C528` `KeyboardInit` | new | 13 | 50 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C55A` `KeyboardSend` | new | 4 | 14 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C568` | same | 1 | 2 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C56A` `ReadJoysticks` | new | 20 | 78 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C5B8` `Quake` | same | 1 | 2 |  | 05 |  |  |  |  |  | 61876 |  |
| `$C820` `VblHandler` | new | 38 | 120 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C898` `UnusedInt` | new | 1 | 2 |  | 03 | 4 | 4 | 4 | 4 | 4 | 4 |  |
| `$C89A` `VblRunTick` | near | 4 | 12 | `VblRunTick`, object.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C8A6` `VblFrame` | new | 8 | 28 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C8C2` `InstallVblHandler` | new | 5 | 18 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C8D4` `VblKeyCommands` | near | 34 | 108 | `VblKeyCommands`, frame.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 | 2 |
| `$C940` `QuitGame` | same, 1 constant | 26 | 86 | `QuitGame`, frame.c | 11 |  |  |  | 2707 |  | 2389 | 9 |
| `$F4DA` `DiskInit` | near | 4 | 16 | `DiskInit`, frame.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$10222` `MusicCmdNone` | same | 1 | 2 |  | 04 |  |  |  |  |  |  | all |

## Scheduler

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `$511A` `AttractAbortCheck` | same | 3 | 8 | `AttractAbortCheck`, sched.c | 05 | 714 | 714 | 714 | 714 |  | 714 | 1 |
| `$5122` `AnyPlayerActive` | same | 5 | 16 | `AnyPlayerActive`, sched.c | 04 | 389 | 389 | 389 | 389 | 389 | 389 |  |
| `$54D8` `WaitTicksAbortable` | same | 16 | 48 | `WaitTicksAbortable`, sched.c | 05 | 714 | 714 | 714 | 714 | 708 | 714 |  |
| `$5508` `RandomNext` | same | 7 | 22 | `RandomNext`, core.c | 07 | 3691 | 2205 | 2197 | 1969 | 1341 | 2289 |  |
| `$5592` `FireEdge` | same | 10 | 36 | `FireEdge`, sched.c | 05 | 2397 | 855 | 855 | 855 | 389 | 929 |  |
| `$5BAC` `RunTaskListMain` | same | 3 | 8 | `RunTaskList`, sched.c | done | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$5BB4` `RunTaskListVbl` | same | 3 | 8 | `RunTaskList`, sched.c | done | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$5BBC` `RunTaskListFrame` | same | 3 | 8 | `RunTaskList`, sched.c | done | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$5BC4` `Yield` | same | 4 | 12 | `Yield`, sched.c | done | 1 | 1 | 1 | 1 | 2 | 2 |  |
| `$5BD0` `TaskExit` | same | 13 | 42 | `TaskExit`, sched.c | done | 1740 | 2201 | 2193 | 1965 | 1337 | 2285 |  |
| `$5BFA` `WaitFrame` | same | 1 | 2 | `WaitFrame`, sched.c | done | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$5BFC` `WaitTicks` | same | 9 | 22 | `WaitTicks`, sched.c | done | 2 | 2 | 2 | 2 | 644 | 1201 |  |
| `$5C12` `YieldN` | same | 6 | 12 | `YieldN`, sched.c | done | 1741 |  |  |  |  | 102522 |  |
| `$5C1E` `TaskListsInit` | same | 5 | 16 | `TaskListsInit`, sched.c | done | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$5C2E` `TaskListInit` | same | 6 | 20 | `TaskListInit`, sched.c | done | 1 | 1 | 1 | 1 |  |  |  |
| `$5C42` `SpawnTaskMainRetry` | same | 12 | 30 | `SpawnTaskVblRetry`, sched.c | 02 |  |  |  |  |  |  | all |
| `$5C60` `SpawnTaskMain` | same | 2 | 6 | `SpawnTaskMain`, sched.c | done | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$5C66` `SpawnTaskVblRetry` | same | 12 | 30 | `SpawnTaskVblRetry`, sched.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 | 5 |
| `$5C84` `SpawnTaskVbl` | same | 2 | 6 | `SpawnTaskMain`, sched.c | done | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$5C8A` `SpawnTaskFrameRetry` | same | 12 | 30 | `SpawnTaskVblRetry`, sched.c | 02 |  |  |  |  |  |  | all |
| `$5CA8` `SpawnTaskFrame` | same | 1 | 4 | `SpawnTaskMain`, sched.c | done | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$5CAC` `SpawnTask` | near | 35 | 108 | `SpawnTask`, sched.c | done | 1 | 1 | 1 | 1 |  |  | 3 |
| `$B99E` | same | 1 | 4 | `SpawnTaskMain`, sched.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |

## Objects

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `$5914` `TaskLoading` | same, 1 constant | 34 | 120 | `TaskLoading`, object.c | done | 3158 | 1643 | 1643 | 1411 |  |  |  |
| `$5B7C` `ObjectExpired` | same | 4 | 12 | `ObjectExpired`, object.c | 06 | 1741 | 1643 | 1643 | 1411 | 783 | 1722 |  |
| `$5B88` `ObjectExpire` | same | 2 | 6 | in `ObjectExpired`, object.c | 10 | 3825 | 2918 | 2918 | 2218 | 1505 | 2495 |  |
| `$5B8E` `ObjectRewatch` | same | 3 | 10 | in `ObjectExpired`, object.c | 11 | 7695 | 3335 | 3451 | 3003 | 1519 | 2609 |  |
| `$5BA2` `ObjectWatch` | same | 3 | 10 | `ObjectWatch`, object.c | 06 | 3158 | 1643 | 1643 | 1411 | 783 | 1722 |  |
| `$5DD2` `ObjectSpawn` | near | 5 | 14 | `ObjectSpawn`, object.c | 06 | 1740 | 1642 | 1642 | 1410 | 782 | 1721 |  |
| `$5DE2` `ObjectSpawnPrio` | near | 19 | 60 | `ObjectSpawnPrio`, object.c | 06 | 1740 | 1642 | 1642 | 1410 | 782 | 1721 | 5 |
| `$5E1E` `ObjectSpawnLinked` | same | 3 | 6 | `ObjectSpawnLinked`, object.c | 21 |  |  |  |  |  |  | all |
| `$5E24` `ObjectAllocLinked` | same | 6 | 14 | `ObjectAllocLinked`, object.c | 21 |  |  |  |  |  |  | all |
| `$5E32` `ObjectSpawnChildRetry` | same | 1 | 2 | `ObjectSpawnChild`, object.c | 10 | 3813 | 2791 | 2791 | 2207 | 1395 | 2485 |  |
| `$5E34` `ObjectAllocRetry` | same | 8 | 22 | in `ObjectSpawnChild`, object.c | 06 | 1740 | 1642 | 1642 | 1410 | 782 | 1721 | 3 |
| `$5E4C` `ObjectAlloc` | near | 31 | 126 | `ObjectAlloc`, object.c | 06 | 1740 | 1642 | 1642 | 1410 | 782 | 1721 | 5 |
| `$5ECA` `ObjectExit` | same | 3 | 12 | `ObjectExit`, object.c | 07 | 2391 | 2201 | 2193 | 1965 | 1337 | 2285 |  |
| `$5EF2` `ObjectSteps` | same | 8 | 18 | `ObjectSteps`, object.c | 08 | 3717 | 2231 | 2223 | 1995 | 1367 | 2315 |  |
| `$5F04` `ObjectStepUntil` | same | 5 | 12 | `ObjectStepUntil`, object.c | 10 | 2236 | 2801 | 2802 | 2207 | 1405 | 2485 |  |
| `$5F10` `ObjectStep` | same | 12 | 42 | `ObjectStep`, object.c | 06 | 1741 | 1643 | 1643 | 1411 | 783 | 1722 |  |
| `$5F3A` `ObjectDraw` | near | 70 | 226 | `ObjectDraw`, object.c | 06 | 1741 | 1643 | 1643 | 1411 | 783 | 1722 |  |
| `$601C` `ObjectAnimStep` | same | 20 | 60 | `ObjectAnimStep`, object.c | 06 | 1741 | 1643 | 1643 | 1411 | 783 | 1722 |  |
| `$6058` `ObjectAnimStop` | same | 5 | 18 | `ObjectAnimStop`, object.c | 09 | 3747 | 2271 | 2263 | 2035 | 1395 | 2355 |  |
| `$606A` `ObjectAnim` | same | 5 | 20 | `ObjectAnim`, object.c | 06 | 1741 | 1643 | 1643 | 1411 | 783 | 1722 |  |
| `$64EE` `CirclePoint` | same | 9 | 28 | in `ExtraOrbit`, flow.c | 18 |  |  |  |  | 4702 | 5573 |  |
| `$670A` `ObjectVanish` | same | 8 | 32 | `ObjectVanish`, object.c | 13 |  |  |  | 9936 |  | 18117 |  |
| `$672A` `ObjectReappear` | same | 9 | 34 | `ObjectReappear`, object.c | 13 |  |  |  | 9949 |  | 18124 |  |
| `$674C` `ObjectStepShown` | same | 1 | 4 | `ObjectStepShown`, object.c | 13 |  |  |  | 9936 |  | 18117 |  |
| `$6750` | same | 3 | 8 | in `ObjectStepShown`, object.c | 13 |  |  |  | 9936 |  | 18117 |  |
| `$A466` `TaskFlowersAll` | same | 33 | 120 | `TaskFlowersAll`, object.c | 18 |  |  |  |  | 1959 | 3127 |  |
| `$A50C` `TaskHurry` | same | 20 | 70 | `TaskHurry`, object.c | done | 3693 | 2207 | 2199 | 1971 |  |  |  |
| `$A552` `TaskLevelEnd` | same | 21 | 66 | `TaskLevelEnd`, object.c | 08 | 3693 | 2207 | 2199 | 1971 | 1343 | 2291 |  |
| `$A594` `PlayerInput` | same | 3 | 10 | in `PlayerControl`, player.c | 08 | 3735 | 2249 | 2241 | 2013 | 1385 | 2333 |  |
| `$A652` `ObjectOnLift` | same | 5 | 16 | `ObjectOnLift`, object.c | 08 | 3735 | 2249 | 2241 | 2013 | 1385 | 2333 |  |
| `$A662` | same | 24 | 76 | in `ObjectOnLift`, object.c | 08 | 3735 | 2249 | 2241 | 2013 | 1385 | 2333 |  |

## Disk, banks and unpacking

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `$BF16` `BankFrame` | same | 14 | 34 | `BankFrame`, bank.c | 04 | 252 | 252 | 252 | 252 | 252 | 252 |  |
| `$BF38` `BankRef` | same | 5 | 12 | `BankRef`, bank.c | 04 | 8 | 8 | 8 | 8 | 8 | 8 |  |
| `$BF44` `BankUnref` | same | 5 | 12 | `BankUnref`, bank.c | 05 | 4133 | 855 | 855 | 855 | 2960 | 929 |  |
| `$BF50` `BankFreeAll` | same | 14 | 38 | `BankFreeAll`, bank.c | 21 |  |  |  |  |  |  | all |
| `$BF76` `BankFreeUnused` | near | 24 | 70 | `BankFreeUnused`, bank.c | 04 | 8 | 8 | 8 | 8 | 8 | 8 | 3 |
| `$BFBC` `BankLoadPending` | near | 32 | 92 | `BankLoadPending`, bank.c | 04 | 8 | 8 | 8 | 8 | 8 | 8 | 2 |
| `$C018` `BankLoad` | near | 46 | 146 | `BankLoad`, bank.c | 04 | 8 | 8 | 8 | 8 | 8 | 8 | 5 |
| `$C0AA` `FrameInit` | same | 49 | 130 | `FrameInit`, bank.c | 04 | 129 | 129 | 129 | 129 | 129 | 129 |  |
| `$C12C` `BankMirror` | same | 11 | 28 | `BankMirror`, bank.c | 04 | 252 | 252 | 252 | 252 | 252 | 252 |  |
| `$C148` `FrameMirrorGet` | same | 5 | 14 | `FrameMirrorGet`, bank.c | 04 | 252 | 252 | 252 | 252 | 252 | 252 |  |
| `$C156` `FrameMirror` | near | 32 | 110 | `FrameMirror`, bank.c | 04 | 252 | 252 | 252 | 252 | 252 | 252 |  |
| `$C1C4` `MirrorPlane` | new | 72 | 214 |  | 04 | 252 | 252 | 252 | 252 | 252 | 252 |  |
| `$C39A` `MirrorPlaneWide` | near | 29 | 74 | `MirrorPlane`, bank.c | 10 | 3818 | 2913 | 2913 | 2213 | 1499 | 2491 |  |
| `$C3E4` `BankFree` | near | 20 | 68 | `BankFree`, bank.c | 05 | 4133 | 855 | 855 | 855 | 4596 | 929 |  |
| `$C428` `FrameFree` | same | 19 | 50 | `FrameFree`, bank.c | 05 | 4133 | 855 | 855 | 855 | 4596 | 929 |  |
| `$CBFC` `FrameInterleave` | new | 55 | 148 |  | 04 | 129 | 129 | 129 | 129 | 129 | 129 |  |
| `$F4EA` `DiskReadRetry` | same | 7 | 20 | `DiskReadRetry`, bank.c | 04 | 8 | 8 | 8 | 8 | 8 | 8 |  |
| `$F4FE` `DiskMotorOff` | new | 10 | 26 |  | 04 | 528 | 528 | 528 | 528 | 471 | 528 |  |
| `$F518` `DiskIo` | new | 7 | 22 |  | 22 |  |  |  | 8 | 8 | 8 | 6 |
| `$F52E` | new | 85 | 268 |  | 22 |  |  |  |  |  |  | all |
| `$F63A` | new | 19 | 62 |  | 22 |  |  |  |  |  |  | all |
| `$F678` | new | 76 | 276 |  | 22 |  |  |  |  |  |  | all |
| `$F78C` | new | 47 | 144 |  | 22 |  |  |  |  |  |  | all |
| `$F81C` | new | 4 | 8 |  | 22 |  |  |  |  |  |  | all |
| `$F824` | new | 8 | 30 |  | 22 |  |  |  |  |  |  | all |
| `$F842` | new | 19 | 62 |  | 22 |  |  |  |  |  |  | all |
| `$F880` | new | 10 | 32 |  | 22 |  |  |  |  |  |  | all |
| `$F8A0` | new | 9 | 28 |  | 22 |  |  |  |  |  |  | all |
| `$F8BC` | new | 8 | 22 |  | 22 |  |  |  |  |  |  | all |
| `$F8D2` | new | 14 | 50 |  | 22 |  |  |  |  |  |  | all |
| `$F904` | new | 15 | 56 |  | 22 |  |  |  |  |  |  | all |
| `$F93C` | new | 13 | 38 |  | 22 |  |  |  |  |  |  | all |
| `$F962` | new | 8 | 26 |  | 22 |  |  |  |  |  |  | all |
| `$F97C` | new | 9 | 30 |  | 22 |  |  |  |  |  |  | all |
| `$F99A` | new | 13 | 46 |  | 22 |  |  |  |  |  |  | all |
| `$F9C8` | new | 6 | 22 |  | 22 |  |  |  |  |  |  | all |
| `$F9DE` | new | 2 | 8 |  | 22 |  |  |  |  |  |  | all |
| `$F9E6` | new | 5 | 22 |  | 22 |  |  |  |  |  |  | all |
| `$F9FC` | new | 2 | 8 |  | 22 |  |  |  |  |  |  | all |
| `$FA04` | new | 7 | 16 |  | 22 |  |  |  |  |  |  | all |
| `$FA14` | new | 3 | 6 |  | 22 |  |  |  |  |  |  | all |
| `$FA22` `Unpack` | same | 4 | 12 | `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 | 99 | 99 |  |
| `$FA2E` | same | 35 | 96 | in `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 | 99 | 99 | 1 |
| `$FA8E` | same | 5 | 12 | in `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 | 99 | 99 |  |
| `$FA9A` | same | 29 | 68 | in `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 | 99 | 99 |  |
| `$FAE6` | same | 5 | 10 | in `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 | 99 | 99 |  |
| `$FAF0` | same | 17 | 42 | in `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 | 99 | 99 |  |
| `$FB24` | same | 39 | 92 | in `Unpack`, bank.c | 04 | 99 | 99 | 99 | 99 | 99 | 99 |  |
| `$FB8E` `PackLookup` | same | 7 | 20 | `PackLookup`, bank.c | 04 | 8 | 8 | 8 | 8 | 8 | 8 |  |
| `$10224` `MusicCmdGreen` | near | 2 | 8 |  | 04 |  |  |  |  |  |  | all |

## Game flow, menus and high scores

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `$4F04` `TaskGameFlow` | near | 45 | 170 | `TaskGameFlow`, flow.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$4FAE` `Attract` | same | 27 | 108 | `Attract`, flow.c | 04 | 389 | 389 | 389 | 389 | 389 | 389 |  |
| `$501A` `RunDemo` | near | 28 | 104 | `RunDemo`, flow.c | 05 | 3152 | 855 | 855 | 855 |  | 929 |  |
| `$508A` `PlayGame` | same | 40 | 144 | `PlayGame`, flow.c | 05 | 3153 | 855 | 855 | 855 | 389 | 929 |  |
| `$5132` `LevelPictures` | same | 19 | 52 | `LevelPictures`, flow.c | 12 | 4133 |  |  | 3536 | 2960 | 4445 |  |
| `$5166` `PictureScreen` | same | 8 | 36 | `PictureScreen`, flow.c | 05 |  | 855 | 855 | 855 | 389 | 929 |  |
| `$518A` `LevelAfter` | near | 11 | 34 | `LevelAfter`, flow.c | 12 | 4133 |  |  | 3536 | 2960 | 4445 |  |
| `$51AC` `BossStage` | near | 72 | 286 | `BossStage`, flow.c | 12 | 4133 |  |  | 3536 | 2960 | 4445 |  |
| `$52CA` `LevelBanksRef` | same | 8 | 24 | `LevelBanksRef`, flow.c | 06 | 3157 | 1642 | 1642 | 1410 | 782 | 1721 |  |
| `$52E2` `LevelBanksUnref` | same | 9 | 28 | `LevelBanksUnref`, flow.c | 12 | 4133 |  |  | 3536 | 2960 | 4445 |  |
| `$52FE` `LevelPlay` | near | 109 | 394 | `LevelPlay`, flow.c | 06 | 3153 | 1637 | 1637 | 1405 | 777 | 1716 |  |
| `$5488` `LevelSong` | same | 5 | 18 | `LevelSong`, flow.c | 08 |  | 2230 | 2222 | 1994 | 1366 | 2314 |  |
| `$54A2` `ExtraCheck` | same | 9 | 26 | `ExtraCheck`, flow.c | 12 | 4133 |  |  | 3536 | 2960 | 4445 |  |
| `$54BC` `PlayerExtraCheck` | same | 7 | 26 | in `ExtraCheck`, flow.c | 12 |  |  |  | 3536 | 2960 | 4445 |  |
| `$54D6` | same | 1 | 2 | in `ExtraCheck`, flow.c | 05 | 2501 | 1206 | 1206 | 1202 | 708 | 1285 |  |
| `$55EE` `BossClear` | same | 33 | 154 | `BossClear`, flow.c | 13 |  |  |  | 10152 |  | 21635 |  |
| `$5688` | same | 4 | 14 | in `BossClear`, flow.c | 13 |  |  |  | 10222 |  | 21705 |  |
| `$5718` `TitleScreen` | same | 10 | 46 | `TitleScreen`, flow.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$57C2` `GameOverScreen` | near | 19 | 86 | `GameOverScreen`, flow.c | 12 | 4150 |  |  | 33325 | 6790 | 100068 |  |
| `$5D5C` `ObjectLinkChild` | same | 10 | 28 | `ObjectLinkChild`, flow.c | 21 |  |  |  |  |  |  | all |
| `$5D78` `ObjectUnlinkParent` | same | 13 | 38 | `ObjectUnlinkParent`, flow.c | 07 | 2391 | 2201 | 2193 | 1965 | 1337 | 2285 | 10 |
| `$5DBA` `ObjectUnlinkChildren` | same | 9 | 24 | `ObjectUnlinkChildren`, flow.c | 07 | 2391 | 2201 | 2193 | 1965 | 1337 | 2285 | 4 |
| `$A2B2` `TaskFireworks` | same | 17 | 58 | `TaskFireworks`, flow.c | 13 |  |  |  | 10222 |  | 21705 |  |
| `$A2EC` `TaskBurst` | same | 5 | 12 | `TaskBurst`, flow.c | 13 |  |  |  | 10223 |  | 21706 |  |
| `$A2F8` | same | 9 | 24 | in `TaskBurst`, flow.c | 13 |  |  |  | 10223 |  | 21706 |  |
| `$A310` `TaskSpark` | same | 32 | 114 | `TaskSpark`, flow.c | 13 |  |  |  | 10223 |  | 21706 |  |
| `$A4DE` `TaskFlowersMessage1` | near | 3 | 8 | `TaskFlowersMessage1`, object.c | 18 |  |  |  |  | 1960 | 3128 |  |
| `$BCAE` `PlayersInit` | near | 25 | 76 | `PlayersInit`, flow.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$BCFA` `PlayerInit` | same | 23 | 84 | `PlayerInit`, flow.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$BD4E` `TaskPlayer` | same | 14 | 40 | `TaskPlayer`, flow.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$BD76` `PlayerGame` | near | 25 | 88 | `PlayerGame`, flow.c | 05 | 3153 | 851 | 851 | 851 | 82 | 925 |  |
| `$BDCE` `PlayerLife` | same | 35 | 136 | `PlayerLife`, flow.c | 05 | 3155 | 856 | 856 | 856 | 390 | 930 |  |
| `$BE56` `PlayerStreamsOff` | same | 3 | 10 | `PlayerStreamsOff`, flow.c | 08 | 3717 | 2231 | 2223 | 1995 | 1367 | 2315 |  |
| `$BE60` `DemoStreamStart` | same | 19 | 62 | `DemoStreamStart`, flow.c | 08 | 3717 | 2231 | 2223 | 1995 | 1367 | 2315 | 2 |
| `$BE9E` `PlayerReadInput` | same | 25 | 76 | `PlayerReadInput`, flow.c | 03 | 4 | 4 | 4 | 4 | 4 | 4 | 9 |
| `$DA6C` `HiScoreInit` | same | 14 | 44 | `HiScoreInit`, flow.c | 04 | 276 | 276 | 276 | 276 | 276 | 276 |  |
| `$DA98` `HiScoreNew` | same | 15 | 64 | `HiScoreNew`, flow.c | 04 | 276 | 276 | 276 | 276 | 276 | 276 |  |
| `$DAD8` `HiScoreShow` | near | 22 | 82 | `HiScoreShow`, flow.c | 06 | 1520 | 855 | 855 | 855 |  | 929 |  |
| `$DB2A` `HiScoreSave` | near | 28 | 90 | `HiScoreSave`, flow.c | 16 |  |  |  | 34190 |  | 100996 | 9 |
| `$DB84` `HiScoreWrite` | same, 1 constant | 8 | 24 | `HiScoreWrite`, flow.c | 16 |  |  |  | 34190 |  | 100996 |  |
| `$DB9C` `HiScoreLoad` | near | 24 | 82 | `HiScoreLoad`, flow.c | 04 | 276 | 276 | 276 | 276 | 276 | 276 |  |
| `$DBEE` `GameOver` | same | 32 | 118 | `GameOver`, flow.c | 16 |  |  |  | 33528 | 6993 | 100219 |  |
| `$DC64` `HiScoreRank` | same | 13 | 32 | `HiScoreRank`, flow.c | 16 |  |  |  | 33528 | 6993 | 100219 |  |
| `$DC84` `HiScoreEnter` | same | 14 | 54 | `HiScoreEnter`, flow.c | 16 |  |  |  | 33528 | 6993 | 100219 |  |
| `$DCBA` | same | 9 | 26 | in `HiScoreEnter`, flow.c | 16 |  |  |  | 33528 | 6993 | 100219 |  |
| `$DCD4` `HiScoreSort` | same | 25 | 72 | `HiScoreSort`, flow.c | 16 |  |  |  | 33528 | 6993 | 100219 |  |
| `$DD1C` `HiScoreTable` | same | 12 | 42 | `HiScoreTable`, flow.c | 06 | 1531 |  |  | 33532 | 6997 | 100223 |  |
| `$DD46` `TaskHiScoreReveal` | same, 2 constants | 23 | 84 | `TaskHiScoreReveal`, flow.c | 06 | 1539 |  |  | 33540 |  | 100231 |  |
| `$DD9A` `HiScoreText` | same | 20 | 76 | `HiScoreText`, flow.c | 06 | 1531 |  |  | 33532 | 6997 | 100223 |  |
| `$DE04` `HiScoreLine` | same | 29 | 92 | `HiScoreLine`, flow.c | 06 | 1532 |  |  | 33533 |  | 100224 |  |
| `$DE64` `TaskNameEntry1` | same | 2 | 6 | `TaskNameEntry1`, flow.c | 16 |  |  |  | 33542 |  | 100433 |  |
| `$DE6A` `TaskNameEntry2` | same | 19 | 56 | `TaskNameEntry2`, flow.c | 16 |  |  |  | 33542 |  | 100433 |  |
| `$DEA2` `EntryChar` | same | 31 | 88 | `EntryChar`, flow.c | 16 |  |  |  | 33542 |  | 100433 | 1 |
| `$DEFA` `EntryShow` | same | 19 | 58 | `EntryShow`, flow.c | 16 |  |  |  | 33542 |  | 100433 | 1 |
| `$DF70` `EntryCursor` | near | 8 | 22 | `EntryCursor`, flow.c | 16 |  |  |  | 33542 |  | 100433 |  |
| `$DF86` `EntryWait` | same | 15 | 40 | `EntryWait`, flow.c | 16 |  |  |  | 33546 |  | 100437 |  |
| `$DFAE` `EntryRepeat` | same | 2 | 4 | `EntryRepeat`, flow.c | 16 |  |  |  | 33559 |  | 100454 |  |
| `$DFB2` | same | 12 | 26 | in `EntryRepeat`, flow.c | 16 |  |  |  | 33549 |  | 100454 |  |
| `$DFCC` `EntryFireRelease` | same | 8 | 18 | `EntryFireRelease`, flow.c | 16 |  |  |  | 33542 |  | 100433 |  |
| `$DFDE` `EntryYield` | same | 4 | 14 | in `EntryFireRelease`, flow.c | 16 |  |  |  | 33542 |  | 100433 |  |
| `$DFEC` `TaskWalkDrop` | same, 2 constants | 15 | 70 | `TaskWalkDrop`, flow.c | 16 |  |  |  |  |  |  | all |
| `$E032` `TaskWalker2` | same, 3 constants | 9 | 46 | `TaskWalker2`, flow.c | 06 | 1741 |  |  |  |  | 102522 |  |
| `$E060` `TaskWalker0` | same, 2 constants | 8 | 42 | `TaskWalker0`, flow.c | 06 | 1741 |  |  |  |  | 102522 |  |
| `$E08A` `TaskWalker1` | same, 6 constants | 49 | 188 | `TaskWalker1`, flow.c | 06 | 1741 |  |  |  |  | 102522 | 4 |
| `$E1B6` `TaskExtraFlash` | same | 9 | 26 | `TaskExtraFlash`, flow.c | 18 |  |  |  |  | 4974 | 5996 |  |
| `$E1D0` | same | 3 | 12 | in `TaskExtraFlash`, flow.c | 18 |  |  |  |  | 4974 | 5996 |  |
| `$E1DC` | same | 3 | 12 | in `TaskExtraFlash`, flow.c | 18 |  |  |  |  | 4974 | 5996 |  |
| `$E1E8` `ExtraBonus` | near | 77 | 300 | `ExtraBonus`, flow.c | 18 |  |  |  |  | 4596 | 5467 |  |
| `$E34C` `ExtraLetterIn` | same | 11 | 36 | `ExtraLetterIn`, flow.c | 18 |  |  |  |  | 4612 | 5483 |  |
| `$E370` `ExtraLetterE` | same | 4 | 10 | `ExtraLetterE`, flow.c | 18 |  |  |  |  | 4613 | 5484 |  |
| `$E37A` `ExtraLetterX` | same | 4 | 10 | `ExtraLetterX`, flow.c | 18 |  |  |  |  | 4633 | 5504 |  |
| `$E384` `ExtraLetterT` | same | 4 | 10 | `ExtraLetterT`, flow.c | 18 |  |  |  |  | 4653 | 5524 |  |
| `$E38E` `ExtraLetterR` | same | 4 | 10 | `ExtraLetterR`, flow.c | 18 |  |  |  |  | 4673 | 5544 |  |
| `$E398` `ExtraLetterA` | same, 1 constant | 48 | 156 | `ExtraLetterA`, flow.c | 18 |  |  |  |  | 4613 | 5484 |  |
| `$E434` `ExtraOrbit` | same | 7 | 30 | `ExtraOrbit`, flow.c | 18 |  |  |  |  | 4702 | 5573 |  |
| `$E452` `ExtraBadge` | same, 1 constant | 11 | 44 | `ExtraBadge`, flow.c | 18 |  |  |  |  | 4982 | 6005 |  |
| `$E4A0` `ExtraPictureLoad` | same | 13 | 48 | in `ExtraBonus`, flow.c | 18 |  |  |  |  | 4712 | 5583 |  |
| `$E4D0` `ExtraPictureShow` | near | 10 | 36 | in `ExtraBonus`, flow.c | 18 |  |  |  |  | 4973 | 5995 |  |
| `$E514` `ExtraPictureFree` | near | 4 | 14 | in `ExtraBonus`, flow.c | 18 |  |  |  |  | 4980 | 6003 |  |
| `$E522` `TitlePictureLoad` | same | 13 | 50 | `TitlePictureLoad`, flow.c | 04 | 478 | 478 | 478 | 478 |  | 478 |  |
| `$E554` `TitlePictureFree` | same | 3 | 12 | `TitlePictureFree`, flow.c | 05 |  | 855 | 855 | 855 |  | 929 |  |
| `$E560` `AttractTitle` | same | 17 | 64 | `AttractTitle`, flow.c | 05 | 705 | 705 | 705 | 705 |  | 705 |  |
| `$E5A0` | same, 3 constants | 7 | 28 | in `AttractTitle`, flow.c | 05 | 710 | 710 | 710 | 710 |  | 710 |  |
| `$E5BC` `TitleText` | same | 5 | 24 | `TitleText`, flow.c | 05 | 712 | 712 | 712 | 712 |  | 712 |  |
| `$E6BE` `PictureLoad` | same | 32 | 108 | `PictureLoad`, flow.c | 05 | 1218 | 855 | 855 | 855 | 389 | 929 |  |
| `$E72A` `PictureFree` | same | 4 | 16 | `PictureFree`, flow.c | 05 | 3152 | 855 | 855 | 855 | 389 | 929 |  |
| `$E73A` `PictureShow` | same | 47 | 168 | `PictureShow`, flow.c | 05 | 2391 | 855 | 855 | 855 | 638 | 929 |  |
| `$E7E2` `PictureShowImage` | same, 1 constant | 7 | 26 | `PictureShowImage`, flow.c | 05 | 2396 | 1121 | 1121 | 1121 | 643 | 1200 |  |
| `$E7FC` `PictureShowText` | same | 8 | 32 | `PictureShowText`, flow.c | 05 | 2397 | 1122 | 1122 | 1122 | 644 | 1201 |  |
| `$F346` `TaskSfxLastSmash` | near | 6 | 16 | `TaskSfxLastSmash`, music.c | 11 |  | 3211 | 3031 | 8876 | 2093 | 3275 |  |
| `$F44C` `TaskSfxRebound` | near | 6 | 16 | `TaskSfxRebound`, music.c | 17 |  |  |  |  |  | 23637 |  |

## Levels and maps

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `$58A8` `LoadingScreen` | same | 15 | 64 | `LoadingScreen`, level.c | 06 | 3153 | 1637 | 1637 | 1405 | 777 | 1716 |  |
| `$6758` `BossRecordSet` | same | 8 | 26 | `BossRecordSet`, level.c | 13 |  |  |  | 9557 |  | 17727 |  |
| `$6772` `LevelRecordSet` | same | 6 | 20 | `LevelRecordSet`, level.c | 06 | 3157 | 1642 | 1642 | 1410 | 782 | 1721 |  |
| `$6786` `LevelLifts` | same | 6 | 22 | `LevelLifts`, level.c | 07 | 3691 | 2206 | 2198 | 1970 | 1342 | 2290 |  |
| `$679C` `LiftSpawn` | same | 11 | 34 | `LiftSpawn`, level.c | 07 | 3691 | 2206 | 2198 | 1970 | 1342 | 2290 |  |
| `$67BE` `LevelCellPairs` | same | 6 | 22 | `LevelCellPairs`, level.c | 07 | 3691 | 2206 | 2198 | 1970 | 1342 | 2290 |  |
| `$67D4` `LevelCellPair` | same | 7 | 14 | `LevelCellPair`, level.c | 07 | 3691 | 2206 | 2198 | 1970 | 1342 | 2290 |  |
| `$67E2` `CellPairEnd` | same | 16 | 36 | `CellPairEnd`, level.c | 14 |  |  |  | 15540 |  | 36112 |  |
| `$6806` | same | 15 | 38 | in `CellPairEnd`, level.c | 14 |  |  |  | 15540 |  | 36112 |  |
| `$682C` | same | 2 | 6 | in `CellPairEnd`, level.c | 14 |  |  |  | 15540 |  | 36112 |  |
| `$6832` `LevelBobbers` | same | 4 | 14 | in `CellPairEnd`, level.c | 07 | 3692 | 2206 | 2198 | 1970 | 1342 | 2290 |  |
| `$6840` `BobberSpawn` | same | 16 | 44 | `BobberSpawn`, level.c | 07 | 3692 | 2206 | 2198 | 1970 | 1342 | 2290 |  |
| `$686C` `EnemiesSpawn` | same | 11 | 34 | `EnemiesSpawn`, level.c | 07 | 3692 | 2206 | 2198 | 1970 | 1342 | 2290 |  |
| `$688E` `EnemySpawn` | near | 37 | 120 | `EnemySpawn`, level.c | 07 | 3692 | 2206 | 2198 | 1970 | 1342 | 2290 |  |
| `$6906` `TileMasksBuild` | same | 16 | 56 | `TileMasksBuild`, level.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$693E` `MapPackLoad` | near | 37 | 138 | `MapPackLoad`, level.c | 07 | 3505 | 1946 | 1947 | 1704 | 1085 | 2031 | 5 |
| `$69C8` `ExtraStageMapPack` | same | 6 | 16 | `ExtraStageMapPack`, level.c | 13 |  |  |  | 9557 |  | 17727 |  |
| `$69D8` `LevelMapPack` | same | 20 | 48 | `LevelMapPack`, level.c | 06 | 3157 | 1642 | 1642 | 1410 | 782 | 1721 |  |
| `$6A08` `MapPackRequest` | same | 2 | 6 | `MapPackRequest`, level.c | 06 | 3157 | 1642 | 1642 | 1410 | 782 | 1721 |  |
| `$6A0E` `MapPackUnref` | same | 2 | 6 | `MapPackUnref`, level.c | 12 | 4133 |  |  | 3536 | 2960 | 4445 |  |
| `$6A14` `MapPackFreeStale` | same | 6 | 16 | `MapPackFreeStale`, level.c | 05 | 1218 | 855 | 855 | 855 | 389 | 929 |  |
| `$6A24` `MapPackLoadPending` | same | 6 | 18 | `MapPackLoadPending`, level.c | 07 | 3505 | 1946 | 1947 | 1704 | 1085 | 2031 |  |
| `$6A36` `MapPackFree` | same | 9 | 34 | `MapPackFree`, level.c | 12 | 4133 |  |  | 4193 | 4596 | 5467 |  |
| `$6A58` `LevelFloors` | same | 9 | 28 | `LevelFloors`, level.c | 07 | 3691 | 2205 | 2197 | 1969 | 1341 | 2289 |  |
| `$6A74` `LevelFlowers` | same | 38 | 114 | `LevelFlowers`, level.c | 07 | 3691 | 2205 | 2197 | 1969 | 1341 | 2289 |  |
| `$6AE6` `LevelLadders` | same | 32 | 80 | `LevelLadders`, level.c | 07 | 3691 | 2205 | 2197 | 1969 | 1341 | 2289 |  |
| `$6B36` `LadderDraw` | same | 12 | 32 | `LadderDraw`, level.c | 07 | 3691 | 2205 | 2197 | 1969 | 1341 | 2289 |  |
| `$6B56` | same | 2 | 6 | in `LadderDraw`, level.c | 07 | 3691 | 2205 | 2197 | 1969 | 1341 | 2289 |  |
| `$A6AE` `TaskLift` | same | 35 | 136 | `TaskLift`, level.c | 12 | 3692 |  |  | 5943 |  | 9219 |  |
| `$A736` `LiftShot` | near | 13 | 38 | `LiftShot`, level.c | 12 | 3718 |  |  | 6000 |  | 9276 |  |
| `$A75C` `TaskBobber` | same | 33 | 132 | `TaskBobber`, level.c | 15 |  |  |  | 22741 |  | 55100 |  |
| `$A7E0` `TaskBobberMount` | same | 6 | 32 | `TaskBobberMount`, level.c | 15 |  |  |  | 22797 |  | 55156 |  |
| `$C996` `MapDraw` | same | 5 | 16 | `MapDraw`, level.c | 07 | 3688 | 2202 | 2194 | 1966 | 1338 | 2286 |  |
| `$C9A6` `MapDrawList` | near | 22 | 60 | `MapDrawList`, level.c | 07 | 3688 | 2202 | 2194 | 1966 | 1338 | 2286 |  |
| `$C9E2` `TileCopy` | new | 12 | 34 |  | 07 | 3688 | 2202 | 2194 | 1966 | 1338 | 2286 |  |
| `$CA04` `FlowersAnimate` | same | 24 | 58 | `FlowersAnimate`, level.c | 08 | 3717 | 2231 | 2223 | 1995 | 1367 | 2315 |  |
| `$CA3E` `TileDraw` | near | 41 | 112 | `TileDraw`, level.c | 07 | 3691 | 2205 | 2197 | 1969 | 1341 | 2289 |  |
| `$CAAE` | same, 1 constant | 7 | 22 | in `TileDraw`, level.c | 08 | 3717 | 2231 | 2223 | 1995 | 1367 | 2315 |  |
| `$CAE4` `TileBlit` | new | 29 | 76 |  | 07 | 3691 | 2205 | 2197 | 1969 | 1341 | 2289 |  |
| `$CBA2` `ScrollDownFrom` | new | 17 | 50 |  | 06 | 1539 |  |  | 3543 | 2967 | 4452 |  |

## Players

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `$A3B8` `PlayerFlowers` | same | 7 | 20 | `PlayerFlowers`, player.c | 08 | 3735 | 2249 | 2241 | 2013 | 1385 | 2333 |  |
| `$A3CC` `FlowerPick` | near | 49 | 154 | `FlowerPick`, player.c | 08 | 3735 | 2249 | 2241 | 2013 | 1385 | 2333 |  |
| `$A59E` `TaskCarried` | same | 28 | 106 | `TaskCarried`, player.c | 11 | 4022 | 3124 | 2944 | 2892 | 2036 | 2821 |  |
| `$A60C` `TaskRodTip` | same | 7 | 30 | `TaskRodTip`, player.c | 10 | 3814 | 2908 | 2908 | 2207 | 1495 | 2485 |  |
| `$B0E0` `ScorePopup` | same | 13 | 46 | `ScorePopup`, player.c | 11 | 3813 | 3150 | 2970 | 3233 | 1436 | 2552 |  |
| `$B10E` `TaskScorePopup` | same | 21 | 72 | `TaskScorePopup`, player.c | 11 | 3814 | 3151 | 2971 | 3234 | 1437 | 2553 |  |
| `$B180` `TaskLadderDown` | same | 2 | 6 | `TaskLadderDown`, player.c | 10 |  |  |  |  | 2492 | 3340 |  |
| `$B186` `TaskLadder` | same | 47 | 164 | `TaskLadder`, player.c | 10 | 7313 | 2791 | 2792 | 2694 | 1395 | 2511 |  |
| `$B27A` `TaskPlayerObject` | same | 30 | 126 | `TaskPlayerObject`, player.c | 08 | 3717 | 2231 | 2223 | 1995 | 1367 | 2315 |  |
| `$B2F8` `PlayerSteps` | same | 8 | 18 | `PlayerSteps`, player.c | 10 | 3807 | 2901 | 2901 | 2201 | 1488 | 2479 |  |
| `$B30A` `PlayerStep` | near | 30 | 98 | `PlayerStep`, player.c | 08 | 3735 | 2249 | 2241 | 2013 | 1385 | 2333 |  |
| `$B36C` `PlayerControl` | same | 24 | 76 | `PlayerControl`, player.c | 08 | 3735 | 2249 | 2241 | 2013 | 1385 | 2333 |  |
| `$B3B8` `CellPairHere` | same | 5 | 12 | `CellPairHere`, player.c | 10 | 3878 | 2743 | 2743 | 2601 | 1501 | 2499 |  |
| `$B3C4` `PairEndHere` | same | 11 | 26 | `PairEndHere`, player.c | 10 | 3878 | 2743 | 2743 | 2601 | 1501 | 2499 |  |
| `$B3DE` `PlayerDie` | same | 26 | 82 | `PlayerDie`, player.c | 11 | 4024 | 3333 | 3319 | 3002 | 3430 | 27283 |  |
| `$B430` `PlayerFlyStep` | same | 22 | 90 | `PlayerFlyStep`, player.c | 11 | 4055 | 3365 | 3352 | 3034 | 2916 | 4401 |  |
| `$B4BC` `PlayerAppear` | same | 12 | 40 | `PlayerAppear`, player.c | 08 | 3717 | 2231 | 2223 | 1995 | 1367 | 2315 |  |
| `$B4E8` `PlayerRod` | same | 70 | 254 | `PlayerRod`, player.c | 10 | 3807 | 2901 | 2901 | 2201 | 1488 | 2479 |  |
| `$B5EC` `PlayerSmash` | same | 93 | 308 | `PlayerSmash`, player.c | 10 | 7313 | 2791 | 2791 | 2693 | 1395 | 2492 |  |
| `$B748` `PlayerTerrain` | near | 98 | 298 | `PlayerTerrain`, player.c | 08 | 3735 | 2249 | 2241 | 2013 | 1385 | 2333 |  |
| `$B878` `PlayerMove` | same | 61 | 230 | `PlayerMove`, player.c | 08 | 3735 | 2249 | 2241 | 2013 | 1385 | 2333 |  |

## Enemies and bosses

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `$5E4A` `ObjectSpawnChild` | same | 1 | 2 | `EnemyShoot`, enemy.c | 11 | 3813 | 3121 | 2938 | 2886 | 2030 | 2815 |  |
| `$6B5C` `TaskBoss19` | same | 33 | 150 | `TaskBoss19`, enemy.c | 16 |  |  |  | 32517 |  | 91358 |  |
| `$6BF2` `Boss19Think` | same | 81 | 290 | `Boss19Think`, enemy.c | 16 |  |  |  | 32681 |  | 91522 | 1 |
| `$6D14` `Boss19Hit` | same | 13 | 44 | `Boss19Hit`, enemy.c | 16 |  |  |  | 32781 |  | 91622 |  |
| `$6D40` `Boss19RodCheck` | same | 11 | 36 | in `Boss19Hit`, enemy.c | 16 |  |  |  | 32781 |  | 91622 |  |
| `$6D64` `Boss19Move` | same | 12 | 46 | `Boss19Move`, enemy.c | 16 |  |  |  | 32781 |  | 91622 |  |
| `$6D92` `Boss19Beaten` | same | 4 | 16 | `Boss19Beaten`, enemy.c | 19 |  |  |  |  |  | 97978 |  |
| `$6DA2` `TaskBoss19Fall` | same | 30 | 114 | `TaskBoss19Fall`, enemy.c | 19 |  |  |  |  |  | 97980 |  |
| `$6E14` `Boss19Flicker` | same | 10 | 30 | `Boss19Flicker`, enemy.c | 19 |  |  |  |  |  | 97980 |  |
| `$6E38` `Boss19Parts` | same | 12 | 36 | `Boss19Parts`, enemy.c | 19 |  |  |  |  |  | 93162 |  |
| `$6E9C` `TaskBoss19Part` | same | 15 | 62 | `TaskBoss19Part`, enemy.c | 19 |  |  |  |  |  | 93162 |  |
| `$6EDA` | same | 7 | 20 | in `TaskBoss19Part`, enemy.c | 16 |  |  |  | 32781 |  | 91622 |  |
| `$6EEE` `TaskBoss19B` | same | 24 | 108 | `TaskBoss19B`, enemy.c | 19 |  |  |  |  |  | 93162 |  |
| `$6F5A` `Boss19BThink` | same | 132 | 502 | `Boss19BThink`, enemy.c | 19 |  |  |  |  |  | 93162 | 6 |
| `$715C` `Boss19BHit` | same | 13 | 44 | `Boss19Hit`, enemy.c | 19 |  |  |  |  |  | 93363 |  |
| `$7188` `Boss19BRodCheck` | same | 13 | 44 | in `Boss19Hit`, enemy.c | 19 |  |  |  |  |  | 93363 |  |
| `$71B4` `TaskBoss19Spark` | same | 13 | 50 | `TaskBoss19Spark`, enemy.c | 19 |  |  |  |  |  | 93677 |  |
| `$71E6` `Boss19Drift` | same | 12 | 50 | `Boss19Drift`, enemy.c | 19 |  |  |  |  |  | 93363 |  |
| `$7218` | same | 7 | 20 | in `Boss19Drift`, enemy.c | 19 |  |  |  |  |  | 93363 |  |
| `$722C` `TaskBoss19C` | same | 27 | 120 | `TaskBoss19C`, enemy.c | 19 |  |  |  |  |  | 95259 |  |
| `$72A4` `Boss19CThink` | same | 74 | 294 | `Boss19CThink`, enemy.c | 19 |  |  |  |  |  | 95259 | 3 |
| `$73CA` `Boss19Jump` | same | 35 | 110 | `Boss19Jump`, enemy.c | 19 |  |  |  |  |  | 95612 |  |
| `$7438` `Boss19CHit` | same | 13 | 44 | `Boss19Hit`, enemy.c | 20 |  |  |  |  |  | 95463 |  |
| `$7464` `Boss19CRodCheck` | same | 12 | 40 | in `Boss19Hit`, enemy.c | 20 |  |  |  |  |  | 95463 |  |
| `$748C` `Boss19HaloOut` | same | 2 | 8 | in `Boss19Hit`, enemy.c | 20 |  |  |  |  |  | 95259 |  |
| `$7494` `TaskBoss19Halo` | same | 16 | 60 | `TaskBoss19Halo`, enemy.c | 20 |  |  |  |  |  | 95260 |  |
| `$74E4` `Boss19HandLOut` | same | 2 | 8 | in `TaskBoss19Halo`, enemy.c | 20 |  |  |  |  |  | 95259 |  |
| `$74EC` `TaskBoss19HandL` | same | 34 | 122 | `Boss19Hand`, enemy.c | 20 |  |  |  |  |  | 95260 |  |
| `$756E` `Boss19Shots` | same | 23 | 86 | `Boss19Shots`, enemy.c | 20 |  |  |  |  |  | 95634 |  |
| `$75C4` `Boss19WaitPose` | same | 4 | 12 | `Boss19WaitPose`, enemy.c | 20 |  |  |  |  |  | 95260 |  |
| `$75D0` `Boss19HandROut` | same | 2 | 8 | in `Boss19WaitPose`, enemy.c | 20 |  |  |  |  |  | 95259 |  |
| `$75D8` `TaskBoss19HandR` | same | 34 | 122 | `Boss19Hand`, enemy.c | 20 |  |  |  |  |  | 95260 |  |
| `$768C` `Boss19CTouch` | same | 7 | 20 | in `Boss19Hand`, enemy.c | 20 |  |  |  |  |  | 95463 | 2 |
| `$76A0` `TaskBoss19D` | same | 26 | 116 | `TaskBoss19D`, enemy.c | 20 |  |  |  |  |  | 96294 |  |
| `$7714` `Boss19DThink` | same | 48 | 184 | `Boss19DThink`, enemy.c | 20 |  |  |  |  |  | 96294 | 4 |
| `$77CC` `Boss19DHit` | same | 13 | 44 | `Boss19Hit`, enemy.c | 20 |  |  |  |  |  | 96494 |  |
| `$77F8` `Boss19DRodCheck` | same | 12 | 40 | in `Boss19Hit`, enemy.c | 20 |  |  |  |  |  | 96494 |  |
| `$7820` `Boss19MouthOut` | same | 2 | 8 | in `Boss19Hit`, enemy.c | 20 |  |  |  |  |  | 96294 |  |
| `$7828` `TaskBoss19Mouth` | same | 30 | 106 | `TaskBoss19Mouth`, enemy.c | 20 |  |  |  |  |  | 96294 |  |
| `$7892` `Boss19EyesOut` | same | 2 | 8 | in `TaskBoss19Mouth`, enemy.c | 20 |  |  |  |  |  | 96294 |  |
| `$789A` `TaskBoss19Eyes` | same | 36 | 128 | `TaskBoss19Eyes`, enemy.c | 20 |  |  |  |  |  | 96294 |  |
| `$794C` `Boss19Rain` | same | 12 | 34 | `Boss19Rain`, enemy.c | 20 |  |  |  |  |  | 96724 |  |
| `$796E` `TaskBoss19Drop` | same | 38 | 140 | `TaskBoss19Drop`, enemy.c | 20 |  |  |  |  |  | 96724 |  |
| `$79FE` `Boss19Fire` | same | 26 | 92 | `Boss19Fire`, enemy.c | 20 |  |  |  |  |  | 96622 |  |
| `$7A5A` `TaskBoss19Fireball` | same | 45 | 164 | `TaskBoss19Fireball`, enemy.c | 20 |  |  |  |  |  | 96622 |  |
| `$7B02` `TaskBoss18` | same | 49 | 204 | `TaskBoss18`, enemy.c | 15 |  |  |  | 24910 |  | 60751 |  |
| `$7BCE` `Boss18Think` | same | 159 | 590 | `Boss18Think`, enemy.c | 15 |  |  |  | 25074 |  | 60915 | 1 |
| `$7E1C` `Boss18Swing` | same | 21 | 68 | `Boss18Swing`, enemy.c | 15 |  |  |  |  |  | 61254 |  |
| `$7E60` `Boss18HoverCheck` | same | 17 | 54 | `Boss18HoverCheck`, enemy.c | 15 |  |  |  |  |  | 61254 |  |
| `$7E96` `BossArmsOut` | same | 7 | 30 | in `TaskBoss18`, enemy.c | 15 |  |  |  | 25074 |  | 60915 |  |
| `$7EB4` `TaskBoss18Arm` | same | 14 | 62 | `TaskBoss18Arm`, enemy.c | 15 |  |  |  | 25074 |  | 60915 |  |
| `$7EF2` | same | 2 | 8 | in `TaskBoss18Arm`, enemy.c | 15 |  |  |  | 25074 |  | 60915 |  |
| `$7EFC` `TaskBoss18Mouth` | same | 42 | 156 | `TaskBoss18Mouth`, enemy.c | 15 |  |  |  | 25074 |  | 60915 |  |
| `$7F98` | same | 2 | 8 | in `TaskBoss18Mouth`, enemy.c | 15 |  |  |  | 25074 |  | 60915 |  |
| `$7FA0` `TaskBoss18EyeLow` | same | 28 | 104 | `TaskBoss18Eye`, enemy.c | 15 |  |  |  | 25074 |  | 60915 |  |
| `$801E` | same | 2 | 8 | in `TaskBoss18Eye`, enemy.c | 15 |  |  |  | 25074 |  | 60915 |  |
| `$8026` `TaskBoss18EyeHigh` | same | 33 | 118 | `TaskBoss18Eye`, enemy.c | 15 |  |  |  | 25074 |  | 60915 |  |
| `$80AC` `Boss18Hit` | same | 14 | 48 | `Boss18Hit`, enemy.c | 15 |  |  |  |  |  | 61254 |  |
| `$80DC` `Boss18RodCheck` | same | 12 | 40 | `Boss18RodCheck`, enemy.c | 15 |  |  |  |  |  | 61254 |  |
| `$8104` `BossHitFlash` | same, 1 constant | 3 | 10 | `BossHitFlash`, enemy.c | 15 |  |  |  |  |  | 18457 |  |
| `$810E` | same | 7 | 20 | `BossTouch`, enemy.c | 15 |  |  |  |  |  | 61254 |  |
| `$8122` `TaskBoss17` | same | 26 | 118 | `TaskBoss17`, enemy.c | 14 |  |  |  | 17746 |  | 39604 |  |
| `$8198` `Boss17Think` | same | 72 | 272 | `Boss17Think`, enemy.c | 14 |  |  |  | 17910 |  | 39768 | 1 |
| `$82A8` `Boss17Move` | same | 45 | 162 | `Boss17Move`, enemy.c | 14 |  |  |  |  |  | 39902 |  |
| `$834A` `BossPartsOut` | same | 14 | 54 | `BossPartsOut`, enemy.c | 14 |  |  |  |  |  | 39848 |  |
| `$8380` `TaskBossPart` | same | 28 | 98 | `TaskBossPart`, enemy.c | 14 |  |  |  |  |  | 39849 |  |
| `$8416` `BossPartStep` | same | 17 | 62 | `BossPartStep`, enemy.c | 14 |  |  |  |  |  | 39849 |  |
| `$8454` `BossSpoutOut` | same | 13 | 42 | `BossSpoutOut`, enemy.c | 14 |  |  |  |  |  | 39848 |  |
| `$847E` `TaskBossSpout` | near | 26 | 102 | `TaskBossSpout`, enemy.c | 14 |  |  |  |  |  | 39849 |  |
| `$84EA` | same | 7 | 30 | in `TaskBossSpout`, enemy.c | 14 |  |  |  |  |  | 39849 |  |
| `$8508` `Boss17Hit` | same | 14 | 48 | `Boss17Hit`, enemy.c | 14 |  |  |  |  |  | 39902 |  |
| `$8538` | same | 17 | 58 | in `Boss17Hit`, enemy.c | 14 |  |  |  |  |  | 39902 |  |
| `$8572` `BossPartCheck` | same | 12 | 40 | `BossPartCheck`, enemy.c | 14 |  |  |  |  |  | 39902 |  |
| `$859A` `TaskBoss16` | same | 26 | 100 | `TaskBoss16`, enemy.c | 13 |  |  |  | 9824 |  | 18005 |  |
| `$85FE` `BossThink` | near | 116 | 408 | `BossThink`, enemy.c | 13 |  |  |  | 9870 |  | 18051 | 1 |
| `$8796` `BossMove` | same | 38 | 124 | `BossMove`, enemy.c | 13 |  |  |  | 9936 |  | 18117 |  |
| `$8812` | same | 4 | 12 | in `BossMove`, enemy.c | 13 |  |  |  |  |  | 18359 |  |
| `$881E` | same | 8 | 22 | in `BossMove`, enemy.c | 13 |  |  |  | 10076 |  | 18211 |  |
| `$8834` `BossPlayerPast` | same | 4 | 12 | `BossPlayerPast`, enemy.c | 13 |  |  |  | 10076 |  | 18211 |  |
| `$8840` | same | 8 | 22 | in `BossPlayerPast`, enemy.c | 13 |  |  |  | 10076 |  | 18211 |  |
| `$8856` `BossSlot` | same | 9 | 26 | `BossSlot`, enemy.c | 13 |  |  |  | 10076 |  | 18211 |  |
| `$8870` `BossLetOutCheck` | same | 15 | 52 | `BossLetOutCheck`, enemy.c | 13 |  |  |  | 9936 |  | 18117 |  |
| `$88A4` `BossHit` | same | 31 | 110 | `BossHit`, enemy.c | 13 |  |  |  | 9936 |  | 18117 |  |
| `$8912` `BossTouch` | same | 7 | 20 | `BossTouch`, enemy.c | 13 |  |  |  | 9936 |  | 18117 |  |
| `$8926` `TaskBossMinion` | same | 29 | 118 | `TaskBossMinion`, enemy.c | 13 |  |  |  | 9958 |  | 18133 |  |
| `$899C` `MinionThink` | same | 98 | 360 | `MinionThink`, enemy.c | 13 |  |  |  | 9958 |  | 18133 | 1 |
| `$8B18` `MinionDrop` | same | 106 | 368 | `MinionDrop`, enemy.c | 13 |  |  |  |  |  | 18311 |  |
| `$8C88` | same | 7 | 20 | `BossTouch`, enemy.c | 13 |  |  |  | 9958 |  | 18133 |  |
| `$8C9C` `MinionCaught` | same | 17 | 64 | `MinionCaught`, enemy.c | 13 |  |  |  | 9958 |  | 18133 |  |
| `$8CDC` | same | 16 | 60 | in `MinionCaught`, enemy.c | 13 |  |  |  | 9998 |  | 18173 |  |
| `$8D18` | same | 6 | 18 | in `MinionCaught`, enemy.c | 13 |  |  |  | 9998 |  | 18173 |  |
| `$8D2A` `TaskEnemy` | same | 57 | 218 | `TaskEnemy`, enemy.c | 08 | 3693 | 2207 | 2199 | 1971 | 1343 | 2291 |  |
| `$8E04` `EnemyThink` | same | 207 | 720 | `EnemyThink`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 | 7 |
| `$90DC` `EnemyCaught` | same | 56 | 200 | `EnemyCaught`, enemy.c | 11 | 4016 | 3122 | 2940 | 2887 | 2031 | 2816 |  |
| `$91A4` `EnemySmashed` | same | 299 | 1000 | `EnemySmashed`, enemy.c | 11 | 3875 | 3151 | 2971 | 3003 | 2055 | 2835 | 2 |
| `$9608` `EnemyChargeTimer` | same | 9 | 24 | `EnemyChargeTimer`, enemy.c | 08 | 3717 | 2231 | 2223 | 1995 | 1367 | 2315 |  |
| `$9620` `EnemyWaitTimer` | same | 10 | 30 | `EnemyWaitTimer`, enemy.c | 08 | 3717 | 2231 | 2223 | 1995 | 1367 | 2315 |  |
| `$963E` `EnemyFall` | same | 19 | 50 | `EnemyFall`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$9670` `EnemyLifts` | same | 10 | 34 | `EnemyLifts`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$9692` `LadderNear` | same | 3 | 8 | in `EnemyLifts`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 | 1407 | 2473 |  |
| `$969A` `FloorNear` | same | 3 | 8 | in `EnemyLifts`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$96A2` `FloorLadderNear` | same | 22 | 60 | in `EnemyLifts`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$96DE` `EnemyHitSwung` | same | 15 | 50 | `EnemyHitSwung`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$9710` `EnemyHitHeld` | same | 36 | 126 | `EnemyHitHeld`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$978E` `EnemyLook` | same | 19 | 74 | `EnemyLook`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 | 2 |
| `$97D8` `EnemyHitBeam` | same | 11 | 36 | `EnemyHitBeam`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$97FC` `PlayerHolding` | same | 6 | 20 | `PlayerHolding`, enemy.c | 09 | 3718 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$9810` | same | 20 | 46 | in `PlayerHolding`, enemy.c | 09 | 3718 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$983E` `PlayerSwinging` | same | 6 | 20 | `PlayerSwinging`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$9852` | same | 22 | 52 | in `PlayerSwinging`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$9886` `BeamOn` | same | 4 | 12 | `BeamOn`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$9892` | same | 30 | 74 | in `BeamOn`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$98DC` `LiftUnder` | same | 6 | 20 | in `BeamOn`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$98F0` | same | 21 | 56 | in `BeamOn`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$9928` `EnemyTouch` | same | 15 | 52 | `EnemyTouch`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$995C` `PlayerTouching` | same | 6 | 20 | `PlayerTouching`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$9970` | same | 18 | 42 | in `PlayerTouching`, enemy.c | 09 | 3747 | 2271 | 2263 | 2035 | 1407 | 2355 |  |
| `$999A` `PlayerNear` | same | 6 | 20 | `PlayerNear`, enemy.c | 11 |  | 3237 | 3057 | 8901 | 2119 | 3301 |  |
| `$99AE` | same | 18 | 40 | in `PlayerNear`, enemy.c | 11 |  | 3237 | 3057 | 8901 | 2119 | 3301 |  |
| `$99D6` `TaskCaughtGlow` | same | 15 | 58 | `TaskCaughtGlow`, enemy.c | 11 | 4016 | 3122 | 2939 | 2887 | 2031 | 2816 |  |
| `$9A1A` `EnemyWaitTick` | same | 80 | 290 | `EnemyWaitTick`, enemy.c | 09 | 3782 | 2305 | 2297 | 2069 | 1441 | 2461 |  |
| `$9B3C` `SeenBy` | same | 5 | 14 | `SeenBy`, enemy.c | 12 | 3874 |  |  | 5054 | 5995 | 7786 |  |
| `$9B4A` `SeenAbove` | same | 13 | 38 | `SeenAbove`, enemy.c | 12 | 3896 |  |  | 5054 | 5995 | 7786 |  |
| `$9B70` `SeenAheadBelow` | same | 16 | 50 | `SeenAheadBelow`, enemy.c | 12 | 3874 |  |  | 5054 | 5995 | 7786 |  |
| `$9BA2` `SeenLevel` | same | 13 | 42 | `SeenLevel`, enemy.c | 12 | 7331 |  |  | 11613 |  | 22803 |  |
| `$9BCC` | same | 15 | 50 | `SeenFar`, enemy.c | 14 | 14347 |  |  | 22029 |  | 52257 |  |
| `$9BFE` `EnemyChargeTick` | same | 50 | 164 | `EnemyChargeTick`, enemy.c | 09 | 3782 | 2305 | 2297 | 2069 | 1441 | 2461 |  |
| `$9CA2` `EnemyTurn` | near | 36 | 106 | `EnemyTurn`, enemy.c | 09 | 3782 | 2305 | 2297 | 2069 | 1441 | 2461 |  |
| `$9D0C` `EnemyChooseDir` | same | 54 | 146 | `EnemyChooseDir`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 | 1453 | 2473 |  |
| `$9D9E` `EnemyTry` | same | 7 | 22 | `EnemyTry`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 | 1453 | 2473 |  |
| `$9DB4` `EnemyGo` | same | 61 | 208 | `EnemyGo`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 | 1453 | 2473 |  |
| `$9E84` `EnemyLevelWith` | same | 29 | 94 | `EnemyLevelWith`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 | 1453 | 2473 |  |
| `$9EE2` `EnemyLiftChase` | same | 13 | 42 | `EnemyLiftChase`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 | 1453 | 2473 |  |
| `$9F0C` `LiftBelow` | same | 6 | 20 | `LiftBelow`, enemy.c | 11 | 4006 | 2876 | 2932 | 3093 | 1739 | 2759 |  |
| `$9F20` | same | 16 | 38 | in `LiftBelow`, enemy.c | 11 | 4006 | 2876 | 2932 | 3093 | 1739 | 2759 |  |
| `$9F5E` `EnemyFaceRandom` | same | 6 | 22 | in `LiftBelow`, enemy.c | 12 | 3883 |  | 3452 | 6156 | 3243 | 3099 |  |
| `$9F74` `EnemyTargetY` | near | 10 | 38 | `EnemyTargetY`, enemy.c | 09 | 3791 | 2317 | 2309 | 2081 | 1453 | 2473 |  |
| `$9F9A` `EnemyClampX` | same | 10 | 26 | `EnemyClampX`, enemy.c | 15 |  |  |  | 20173 |  | 45474 | 2 |
| `$9FB4` `TaskThrow` | same | 35 | 142 | `TaskThrow`, enemy.c | 12 | 3915 |  |  | 5165 | 6201 | 10079 |  |
| `$A046` `TaskShotUp` | same | 22 | 82 | `TaskShotUp`, enemy.c | 15 |  |  |  |  |  |  |  |
| `$A09C` `TaskBoomerang` | same | 44 | 178 | `TaskBoomerang`, enemy.c | 15 |  |  |  | 22685 |  | 54487 |  |
| `$A154` `TaskEnemyLetOut` | same | 18 | 76 | `TaskEnemyLetOut`, enemy.c | 13 |  |  |  | 9452 |  | 68128 |  |
| `$A1A0` `TaskReachE` | same | 31 | 96 | `TaskReachE`, enemy.c | 15 |  |  |  | 19656 |  | 45292 |  |
| `$A204` `TaskReach7` | same | 36 | 120 | `Reach`, enemy.c | 12 | 7682 |  |  |  |  | 27271 |  |
| `$A27C` `TaskReachMiddle` | same | 14 | 54 | `TaskReachMiddle`, enemy.c | 12 | 7682 |  |  |  |  | 27271 |  |
| `$A630` `TaskSmashPieces` | same | 8 | 30 | `TaskSmashPieces`, enemy.c | 11 | 3814 | 3211 | 3031 | 6089 | 2093 | 3275 |  |
| `$B22A` `EnemyAppear` | same | 21 | 76 | `EnemyAppear`, enemy.c | 08 | 3723 | 2247 | 2239 | 2011 | 1383 | 2331 |  |
| `$BEEA` `PlayerPick` | same | 8 | 22 | `PlayerPick`, enemy.c | 08 | 3717 | 2231 | 2223 | 1995 | 1367 | 2315 | 1 |
| `$BF00` `PlayerOther` | same | 9 | 22 | `PlayerOther`, enemy.c | 08 | 3717 | 2231 | 2223 | 1995 | 1367 | 2315 |  |
| `$C744` `TaskFlash` | same | 8 | 28 | `TaskFlash`, enemy.c | 13 |  |  |  |  |  | 18457 |  |

## Bonuses

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `$A800` `TaskBonusBlast` | same | 25 | 96 | `TaskBonusBlast`, bonus.c | 11 |  |  | 3031 |  |  | 8177 |  |
| `$A860` | same | 4 | 10 | in `TaskBonusBlast`, bonus.c | 17 |  |  |  |  |  | 8223 |  |
| `$A86A` `BlastStep` | same | 4 | 20 | `BlastStep`, bonus.c | 17 |  |  |  |  |  | 8223 |  |
| `$A87E` `TaskBonusBeam` | same | 43 | 164 | `TaskBonusBeam`, bonus.c | 12 |  | 3211 |  |  |  | 9450 |  |
| `$A92A` `TaskBonusBall` | same | 66 | 240 | `TaskBonusBall`, bonus.c | 12 |  |  |  | 8876 |  | 7646 |  |
| `$AA22` `TaskBonus6` | near | 30 | 104 | `TaskBonus6`, bonus.c | 15 |  |  |  | 19629 |  | 46659 |  |
| `$AA8A` `BonusBolt` | same | 17 | 50 | `BonusBolt`, bonus.c | 17 |  |  |  |  |  | 46705 |  |
| `$AABC` `BoltAim` | same | 14 | 42 | `BoltAim`, bonus.c | 17 |  |  |  |  |  | 46705 |  |
| `$AAE6` `TaskBonusBolt` | same | 26 | 98 | `TaskBonusBolt`, bonus.c | 17 |  |  |  |  |  | 46707 |  |
| `$AB48` `TaskBonus4` | same | 21 | 70 | `TaskBonus4`, bonus.c | 16 |  |  |  | 31552 |  | 23538 |  |
| `$AB8E` `BonusBall4` | same | 12 | 38 | in `TaskBonus4`, bonus.c | 17 |  |  |  |  |  | 23633 |  |
| `$ABB4` `TaskBonusBall4` | same, 4 constants | 60 | 192 | `TaskBonusBall4`, bonus.c | 17 |  |  |  |  |  | 23633 |  |
| `$AC74` `BallWall` | same | 14 | 38 | `BallWall`, bonus.c | 17 |  |  |  |  |  | 23633 |  |
| `$ACA0` `TaskBonus5` | same | 31 | 108 | `TaskBonus5`, bonus.c | 17 |  |  |  |  |  | 24779 |  |
| `$AD10` `BonusSpark` | same | 20 | 60 | `BonusSpark`, bonus.c | 17 |  |  |  |  |  | 24863 |  |
| `$AD4C` `TaskBonusSpark` | same | 27 | 100 | `TaskBonusSpark`, bonus.c | 17 |  |  |  |  |  | 24865 |  |
| `$ADB0` `TaskBonusSpread` | same | 23 | 86 | `TaskBonusSpread`, bonus.c | 17 |  |  |  |  |  | 8816 |  |
| `$AE06` `BonusHalf` | same | 10 | 34 | `BonusHalf`, bonus.c | 17 |  |  |  |  |  | 8956 |  |
| `$AE28` `TaskBonusHalf` | same | 20 | 70 | `TaskBonusHalf`, bonus.c | 17 |  |  |  |  |  | 8957 |  |
| `$AE72` `BonusOut` | same | 41 | 120 | `BonusOut`, bonus.c | 11 |  | 3211 | 3031 | 8876 |  | 7646 |  |
| `$AEEA` `BonusTaken` | same | 26 | 84 | `BonusTaken`, bonus.c | 11 |  | 3237 | 3057 | 8901 |  | 7672 |  |
| `$AF3E` `TaskBonusExtra` | same | 40 | 126 | `TaskBonusExtra`, bonus.c | 18 |  |  |  |  | 2093 | 3275 |  |
| `$AFBC` `ExtraShow` | same | 17 | 70 | `ExtraShow`, bonus.c | 18 |  |  |  |  | 2119 | 3301 |  |
| `$B002` `ExtraTaken` | same, 1 constant | 19 | 60 | `ExtraTaken`, bonus.c | 18 |  |  |  |  | 2119 | 3301 |  |
| `$B03E` `TaskBonusPoints` | same | 38 | 118 | `TaskBonusPoints`, bonus.c | 17 |  |  |  |  |  | 7949 |  |
| `$B0B4` `PointsTaken` | same, 1 constant | 11 | 34 | `PointsTaken`, bonus.c | 17 |  |  |  |  |  | 7949 |  |

## HUD and text

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `$B978` `TaskHud` | same | 14 | 38 | `TaskHud`, hud.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$B9A2` `HudDrawLevel` | near | 30 | 110 | `HudDrawLevel`, hud.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 | 3 |
| `$BA1E` `HudDrawScores` | same | 3 | 10 | `HudDrawScores`, hud.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$BA28` `HudDrawScore` | near | 27 | 98 | `HudDrawScore`, hud.c | done | 2 | 2 | 2 | 2 | 2 | 2 | 3 |
| `$BA92` `HudDrawLives` | same | 3 | 10 | `HudDrawLives`, hud.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$BA9C` `HudDrawLivesOne` | new | 52 | 196 |  | 03 | 2 | 2 | 2 | 2 | 2 | 2 | 22 |
| `$BB60` `HudDrawExtras` | same | 3 | 10 | `HudDrawExtras`, hud.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$BB6A` `HudDrawExtra` | near | 40 | 132 | `HudDrawExtra`, hud.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$BBF4` `HudDrawPaused` | near | 21 | 82 | `HudDrawPaused`, hud.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$BC56` `HudDrawCheat` | near | 21 | 82 | `HudDrawPaused`, hud.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$D7D6` `TextNumber` | same | 7 | 26 | `TextNumber`, gfx.c | 08 |  | 2219 | 2211 | 1981 | 1355 | 2303 |  |
| `$D7F0` `TextPrint` | same | 10 | 20 | `TextPrint`, gfx.c | 08 | 3703 | 2217 | 2209 | 1981 | 1353 | 2301 |  |
| `$D804` `TextChar` | same | 11 | 44 | `TextChar`, gfx.c | 08 | 3703 | 2217 | 2209 | 1981 | 1353 | 2301 | 1 |
| `$D830` `TextInit` | near | 4 | 18 | `TextInit`, gfx.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$D842` `HudPanelDraw` | new | 10 | 36 |  | 08 | 3703 | 2217 | 2209 | 1981 | 1353 | 2301 |  |
| `$D866` `TextGlyph` | new | 7 | 22 |  | 08 | 3703 | 2217 | 2209 | 1981 | 1353 | 2301 |  |
| `$D8DC` `BigGlyph` | new | 4 | 16 |  | 03 | 6 | 6 | 6 | 6 | 6 | 6 |  |
| `$D8EC` `HudGlyph` | new | 53 | 134 |  | 03 | 6 | 6 | 6 | 6 | 6 | 6 |  |
| `$D972` `TextToLists` | same | 4 | 20 | `TextToLists`, gfx.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$D986` `TextToScreen` | same | 5 | 18 | `TextToScreen`, gfx.c | 05 | 712 | 712 | 712 | 712 | 6997 | 712 |  |
| `$D998` `NumberFormat` | same | 19 | 54 | `NumberFormat`, gfx.c | 06 | 1532 | 2219 | 2211 | 1981 | 1355 | 2303 |  |
| `$D9CE` `NumberDigit` | same | 16 | 34 | `NumberDigit`, gfx.c | 06 | 1532 | 2219 | 2211 | 1981 | 1355 | 2303 |  |
| `$D9F0` `PrintNumber` | same | 4 | 12 | `PrintNumber`, gfx.c | 06 | 1532 |  |  | 33533 |  | 100224 |  |
| `$D9FC` `PrintString` | same | 13 | 34 | `PrintString`, gfx.c | 03 | 6 | 6 | 6 | 6 | 6 | 6 |  |
| `$DA1E` `PrintSpace` | same | 1 | 2 | `PrintSpace`, gfx.c | 06 | 1532 |  |  | 33533 |  | 100224 |  |
| `$DA20` `PrintChar` | same | 16 | 54 | `PrintChar`, gfx.c | 03 | 6 | 6 | 6 | 6 | 6 | 6 |  |
| `$DA56` `ToUpper` | same | 6 | 18 | `ToUpper`, gfx.c | 03 | 6 | 6 | 6 | 6 | 6 | 6 |  |

## Music and sound

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `$EDB6` `PaletteSplitsClear` | same | 2 | 6 | `PaletteSplitsClear`, music.c | 05 | 1218 | 855 | 855 | 855 | 777 | 929 |  |
| `$EEF4` `PlaySfx` | near | 36 | 112 | `PlaySfx`, music.c | 10 | 3813 | 2791 | 2792 | 2207 | 1395 | 2485 |  |
| `$EF64` `SfxWaitFrame` | same | 1 | 4 | `SfxWaitFrame`, music.c | 10 | 3814 | 2792 | 2793 | 2208 | 1396 | 2486 |  |
| `$EF68` `SfxCheck` | near | 5 | 16 | `SfxCheck`, music.c | 10 | 3814 | 2792 | 2793 | 2208 | 1396 | 2486 |  |
| `$EF78` `SfxEnd` | same | 2 | 8 | `SfxEnd`, music.c | 10 | 3826 | 2804 | 2805 | 2220 | 1408 | 2498 |  |
| `$EF80` `AudioInit` | near | 10 | 32 | `AudioInit`, music.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$EFA0` `ChannelInit` | new | 23 | 62 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$EFDE` `ChannelStop` | new | 6 | 20 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$EFF2` `ChannelAlloc` | new | 32 | 106 |  | 05 | 707 | 707 | 707 | 707 | 1368 | 707 |  |
| `$F05C` `ChannelPeriodSet` | new | 9 | 28 |  | 05 | 707 | 707 | 707 | 707 | 1368 | 707 |  |
| `$F078` `ChannelNoteSet` | new | 10 | 24 |  | 05 | 707 | 707 | 707 | 707 | 1368 | 707 |  |
| `$F210` `ChannelVolumeSet` | new | 5 | 16 |  | 05 | 707 | 707 | 707 | 707 | 1368 | 707 |  |
| `$F220` `ChannelToneOn` | new | 6 | 22 |  | 03 |  |  |  |  |  |  | all |
| `$F236` `ChannelToneOff` | new | 6 | 22 |  | 10 | 3814 | 2792 | 2793 | 2695 | 1396 | 2512 |  |
| `$F24C` `ChannelNoiseOn` | new | 6 | 22 |  | 10 | 3814 | 2792 | 2793 | 2695 | 1396 | 2512 |  |
| `$F262` `ChannelNoiseOff` | new | 6 | 22 |  | 03 |  |  |  |  |  |  | all |
| `$F278` `TaskSfxRod` | new | 15 | 44 |  | 10 | 3814 | 2908 | 2908 | 2208 | 1495 | 2486 |  |
| `$F2A4` `TaskSfxFall` | new | 13 | 40 |  | 11 | 3816 |  |  | 2814 | 1908 | 2882 |  |
| `$F2CC` `TaskSfxBonusOut` | new | 19 | 58 |  | 11 |  | 3222 | 3042 | 8887 | 2104 | 3286 |  |
| `$F306` `TaskSfxSmash` | new | 8 | 20 |  | 11 |  | 3151 | 2971 | 3234 | 2055 | 2835 |  |
| `$F31A` `SfxSmashRun` | new | 11 | 32 |  | 11 |  | 3151 | 2971 | 3234 | 2055 | 2835 |  |
| `$F356` `SfxLastSmashRun` | new | 10 | 28 |  | 11 |  | 3211 | 3031 | 8876 | 2093 | 3275 |  |
| `$F380` `TaskSfxBonusTaken` | near | 6 | 16 | `TaskSfxBonusTaken`, music.c | 12 | 3915 |  |  | 7585 | 1437 | 2553 |  |
| `$F390` `SfxTakenRun` | new | 10 | 28 |  | 12 | 3915 |  |  | 7585 | 1437 | 2553 |  |
| `$F3BC` `TaskSfxLiftShot` | new | 13 | 44 |  | 12 | 3814 |  |  | 6089 |  | 10152 |  |
| `$F3E8` `TaskSfxBlast` | new | 17 | 54 |  | 14 |  |  |  | 15354 |  | 7733 |  |
| `$F41E` `TaskSfxBossHit` | new | 16 | 46 | `TaskSfxBossHit`, music.c | 17 |  |  |  |  |  | 18458 |  |
| `$F45C` `SfxReboundRun` | new | 6 | 20 | `SfxReboundRun`, music.c | 17 |  |  |  |  |  | 23637 |  |
| `$F470` | same | 2 | 8 | in `SfxReboundRun`, music.c | 17 |  |  |  |  |  | 23637 |  |
| `$F478` `TaskSfxBounce` | new | 14 | 48 |  | 14 |  |  |  | 15310 |  | 7694 |  |
| `$F4A8` `TaskSfxLadder` | new | 16 | 50 |  | 10 | 7314 | 2792 | 2793 | 2695 | 1396 | 2512 |  |
| `$FD0A` `TaskMusic` | near | 33 | 112 | `TaskMusic`, music.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 | 14 |
| `$FD7A` `MusicSetSong` | near | 13 | 44 | `MusicSetSong`, music.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$FE46` `MusicInitVoices` | same | 22 | 62 | `MusicInitVoices`, music.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$FE84` `VoiceInit` | near | 25 | 122 | `VoiceInit`, music.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$FEFE` `MusicTick` | same | 7 | 22 | `MusicTick`, music.c | 03 | 3 | 3 | 3 | 3 | 3 | 3 |  |
| `$FF14` `MusicStep` | same | 7 | 22 | `MusicStep`, music.c | 03 | 3 | 3 | 3 | 3 | 3 | 3 |  |
| `$FF2A` | same | 3 | 10 | in `MusicStep`, music.c | 03 | 3 | 3 | 3 | 3 | 3 | 3 |  |
| `$FF34` `VoiceSequence` | same | 20 | 54 | `VoiceSequence`, music.c | 03 | 3 | 3 | 3 | 3 | 3 | 3 |  |
| `$FF6A` `VoiceNoteOn` | near | 28 | 98 | `VoiceNoteOn`, music.c | 05 | 707 | 707 | 707 | 707 | 1368 | 707 |  |
| `$FFCC` `VoiceUpdate` | near | 49 | 164 | `VoiceUpdate`, music.c | 03 | 3 | 3 | 3 | 3 | 3 | 3 | 1 |
| `$10170` `MusicCmdLoop` | same | 8 | 24 | `MusicCmdLoop`, music.c | 05 | 711 | 711 | 711 | 711 | 1368 | 711 |  |
| `$10188` `MusicCmdLoopEnd` | same | 10 | 30 | `MusicCmdLoopEnd`, music.c | 07 | 1863 | 2616 | 2608 | 2380 | 1752 | 2700 |  |
| `$101A6` `MusicCmdEnd` | same | 10 | 28 | `MusicCmdEnd`, music.c | 03 | 3 | 3 | 3 | 3 | 3 | 3 |  |
| `$101C2` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  | 2232 | 2224 | 1996 | 1368 | 2316 |  |
| `$101C8` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  |  |  |  |  |  | all |
| `$101CE` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  |  |  |  |  |  | all |
| `$101D4` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  |  |  |  |  |  | all |
| `$101DA` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 | 867 | 867 | 867 | 867 |  | 867 |  |
| `$101E0` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  |  |  | 4245 | 5080 | 6116 |  |
| `$101E6` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 | 707 | 707 | 707 | 707 | 1368 | 707 |  |
| `$101EC` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  |  |  |  |  |  | all |
| `$101F2` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  |  |  |  |  |  | all |
| `$101F8` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  | 2232 | 2224 | 1996 | 1368 | 2316 |  |
| `$101FE` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  | 2232 | 2224 | 1996 | 1368 | 2316 |  |
| `$10204` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 |  | 2232 | 2224 | 1996 | 1368 | 2316 |  |
| `$1020A` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 | 707 | 707 | 707 | 707 | 1368 | 707 |  |
| `$10210` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 | 707 | 707 | 707 | 707 | 1368 | 707 |  |
| `$10216` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 | 707 | 707 | 707 | 707 | 1368 | 707 |  |
| `$1021C` | same | 2 | 6 | in `MusicCmdEnd`, music.c | 05 | 707 | 707 | 707 | 707 | 1368 | 707 |  |

## Drawing, screens and colours

| Address | Group | Instructions | Bytes | Amiga port | Ticket | `attract-loop` | `one-player` | `two-player` | `every-level` | `extra` | `whole-game-p1` | Never run |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `$551E` `TaskRender` | same | 14 | 56 | `TaskRenderLoop`, gfx.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$5556` `TaskCopperSwap` | near | 14 | 48 | `TaskCopperSwapLoop`, gfx.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$5586` `WaitFireUp` | same | 5 | 12 | in `TaskCopperSwapLoop`, gfx.c | 05 | 3153 | 855 | 855 | 855 | 389 | 929 |  |
| `$5D18` `TaskListSort` | same | 24 | 68 | `TaskListSort`, gfx.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$A4E6` `TaskFlowersMessage2` | new | 9 | 38 | `TaskFlowersMessage2`, object.c | 18 |  |  |  |  | 1960 | 3128 |  |
| `$C5BA` `PlanesCopy` | new | 16 | 46 |  | 05 | 710 | 710 | 710 | 710 | 643 | 710 |  |
| `$C5E8` `PictureBlit` | new | 30 | 82 |  | 05 | 710 | 710 | 710 | 710 | 643 | 710 |  |
| `$C63A` `TextErase` | near | 4 | 14 | in `PictureBlit`, gfx.c | 05 |  |  |  |  | 5011 | 6291 |  |
| `$C648` `CopperInit` | same | 11 | 46 | `CopperInit`, gfx.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C676` `ScreenInit` | new | 14 | 44 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C6A2` `BossScreenAlloc` | same | 4 | 16 | `BossScreenAlloc`, gfx.c | 13 |  |  |  | 9807 |  | 17988 |  |
| `$C6B2` `BossScreenFree` | new | 6 | 24 |  | 13 |  |  |  | 10512 |  | 21995 |  |
| `$C6CA` `PaletteSet` | new | 10 | 30 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C6E8` `ColorToSte` | new | 9 | 20 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C6FC` `ScreenFill` | new | 3 | 8 |  | 06 | 1527 |  |  | 33325 | 4973 | 5995 |  |
| `$C704` `ScreenClear` | new | 16 | 50 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C736` `FlashSpawn` | same | 4 | 14 | in `ScreenBlit`, gfx.c | 05 |  |  |  |  |  | 18457 |  |
| `$C760` `FadeOut` | same | 6 | 26 | `FadeOut`, gfx.c | 05 | 3692 | 1101 | 1101 | 1101 | 623 | 1180 |  |
| `$C77A` `PaletteRefresh` | same | 2 | 8 | `PaletteRefresh`, gfx.c | 03 | 7 | 7 | 7 | 7 | 7 | 7 |  |
| `$C782` `FadeIn` | same | 6 | 20 | `FadeInFrom`, gfx.c | 03 | 7 | 7 | 7 | 7 | 7 | 7 |  |
| `$C796` `ColorTint` | same | 5 | 12 | `ColorTint`, gfx.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C7A2` `ColorScale` | same | 1 | 4 | `ColorScale`, gfx.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C7A6` `ColorScaleBy` | same | 7 | 14 | `ColorScaleBy`, gfx.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C7B4` `ColorScaleNibble` | same | 10 | 22 | `ColorScaleNibble`, gfx.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$C7CA` `BlitQueueAdd` | near | 10 | 32 | `BlitQueueAdd`, gfx.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$C7EA` `BlitQueuePut` | same | 7 | 18 | `BlitQueuePut`, gfx.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$C7FC` `BlitQueueWait` | same | 9 | 28 | `BlitQueueWait`, gfx.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$CB30` `LevelSlideIn` | near | 11 | 38 | in `LevelSlideIn`, gfx.c | 12 |  |  |  | 3542 | 2966 | 4451 |  |
| `$CB56` `TaskScrollIn` | near | 14 | 40 | `TaskScrollIn`, gfx.c | 12 |  |  |  | 3543 | 2967 | 4452 |  |
| `$CB7E` `ScrollRun` | near | 12 | 36 | `ScrollRun`, gfx.c | 12 |  |  |  | 3543 | 2967 | 4452 |  |
| `$CBD4` `PlayAreaRestore` | near | 7 | 24 | `PlayAreaRestore`, gfx.c | 07 | 1739 |  |  | 3598 | 3022 | 4507 |  |
| `$CBEC` `QueueClearBoth` | new | 5 | 16 |  | 08 | 3703 | 2217 | 2209 | 1981 | 1353 | 2301 |  |
| `$CC90` `SpriteDraw` | new | 42 | 120 |  | 06 | 1741 | 1643 | 1643 | 1411 | 783 | 1722 |  |
| `$CE98` `SpriteDrawWide` | new | 224 | 500 |  | 10 | 3818 | 2913 | 2913 | 2213 | 1499 | 2491 | 2 |
| `$D08C` `SpriteDraw32` | new | 437 | 1050 |  | done | 1741 | 1643 | 1643 | 1411 | 783 | 1722 |  |
| `$D4A6` `SpriteDraw16` | new | 241 | 560 |  | 08 | 3717 | 2231 | 2223 | 1995 | 1367 | 2315 |  |
| `$D6D6` `LinesCopy` | new | 44 | 124 |  | 06 | 1539 | 1645 | 1645 | 1413 | 785 | 1724 |  |
| `$D752` `BlockCopy` | new | 21 | 46 |  | 03 | 3 | 3 | 3 | 3 | 3 | 3 |  |
| `$D780` `BlitQueueRun` | new | 15 | 40 |  | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$D7A8` `QueueInit` | same | 4 | 12 | `QueueInit`, gfx.c | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$E652` `ColorCycle` | near | 9 | 26 | `ColorCycle`, gfx.c | 03 | 2 | 2 | 2 | 2 | 2 | 2 |  |
| `$E66C` `ColorRotate` | near | 7 | 18 | `ColorRotate`, gfx.c | 05 | 724 | 724 | 724 | 724 |  | 724 |  |
| `$E69E` | same | 2 | 8 | in `ColorRotate`, gfx.c | 05 | 710 | 710 | 710 | 710 |  | 710 |  |
| `$E6A6` | same | 2 | 8 | in `ColorRotate`, gfx.c | 05 | 1218 | 855 | 855 | 855 |  | 929 |  |
| `$E6AE` | same | 2 | 8 | in `ColorRotate`, gfx.c | 05 | 2396 | 1121 | 1121 | 1121 | 643 | 1200 |  |
| `$E6B6` | same | 2 | 8 | in `ColorRotate`, gfx.c | 06 | 3152 | 1637 | 1637 | 1405 | 777 | 1716 |  |
| `$EDA8` `PaletteSplitsSet` | new | 3 | 14 |  | 05 | 710 | 710 | 710 | 710 | 643 | 710 |  |
| `$EDBC` `VblPalette` | new | 14 | 58 |  | 02 | 1 | 1 | 1 | 1 | 1 | 1 |  |
| `$EDF6` `TimerBInt` | new | 25 | 86 |  | 05 | 711 | 711 | 711 | 711 | 644 | 711 |  |
