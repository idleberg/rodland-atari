#ifndef GAME_H
#define GAME_H

/* The translated game, from the Amiga port's src/core.h and src/ram.h. Each routine is named as in
   re/symbols.txt. What the original passes in registers are its parameters, and what it leaves in
   A0 or in the Z flag is what it returns. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hw.h"
#include "mem.h"

/* --- Memory, named as in re/symbols.txt, or as in the Amiga port where it's part of something ---
 */

#define Vars 0x12470u
/* What's in the level, with a word for each row and its leftmost column in bit 0 */
#define LadderMap 0x12472u
#define FlowerMap 0x12490u
#define FloorMap 0x124AEu
#define JoyDirTable 0xC518u     /* the directions of a joystick's reply as the game has them */
#define KeyMatrix 0x124CAu      /* a bit for each key that's down */
#define DiskDriveInUse 0x124DAu /* its motor is on */
#define JoyPort1 0x124DCu       /* words: the second byte has the directions, and fire in bit 7 */
#define JoyPort0 0x124DEu
#define LastKeyCode 0x124E0u
#define FreeList 0x124EAu
/* The three screens, a record each: where it is, the end of its queue of blits, its block and that
   one's size, and the queue. A and B are shown in turns, and what doesn't move is in Screen. */
#define CopperListA 0x124F2u
#define CopperListB 0x1275Cu
#define Screen 0x129C6u
#define BossScreen 0x12C30u      /* one more in a boss's stage, for BlitSource2 */
#define CopperListOther 0x12E9Au /* which one of them it is that's drawn */
#define CopperList 0x12E9Eu      /* and shown */
#define BlitSource 0x12EA2u      /* and drawn from */
#define BlitSource2 0x12EA6u     /* and where what is in its own queue comes from */
#define TaskListMain 0x12EAAu
#define TaskListVbl 0x12FC0u
#define TaskListFrame 0x130D6u
#define TaskCount 0x131ECu
#define PictureCount 0x131EEu
#define FrameCount 0x131F2u
#define VblCount 0x131F6u
#define ObjectEpoch 0x131F8u /* goes up to end every object that watches it */
#define PlayerEpoch 0x131FAu
#define ShotEpoch 0x131FCu
#define EnemyEpoch 0x131FEu
#define LevelCount 0x13200u
#define IntsOffNest 0x13202u
#define VblRegSave 0x13204u
#define VblRegSaveNested 0x13244u /* for a VBL while the last one's ticks still run */
#define FrameSkip 0x13284u        /* a catch-up tick, so nothing is drawn */
#define BankPtrs 0x1328Au         /* each of the 32 banks that's loaded, or 0 */
#define BankRefs 0x1330Au         /* and how much refers to it: words */
#define DiskTrackBuf 0x1334Eu
#define LevelRecord 0x13352u   /* what's in the level */
#define MapFirstLevel 0x13356u /* the first one in the pack */
#define MapPackLoaded 0x13358u /* the maps in memory, or 0 */
#define MapPackWanted 0x1335Au
#define MapPackPtr 0x1335Cu  /* their block */
#define MapMaps 0x13360u     /* where the pack has its maps... */
#define MapTiles 0x13364u    /* ...their tiles... */
#define MapPalette 0x13368u  /* ...and its palette */
#define CellPairs 0x1336Cu   /* four ends, each with its X and Y, or 0 */
#define FlowerCells 0x1337Cu /* 16 places in any order, each a column and a row */
#define FlowerKind 0x133BCu  /* the first of its three tiles */
#define FlowerCount 0x133BEu
#define EnemiesLeft 0x133C0u
#define BonusesOut 0x133C2u /* a level waits longer for its end with one */
#define BossMinions 0x133C4u
#define LevelMap 0x133C6u
#define Trails 0x133CAu /* for each cell of the map, the way that the last enemy left it */
#define Player1 0x1358Cu
#define Player2 0x135DCu
#define PlayersAlive 0x1362Cu /* how many have an object */
#define Beams 0x1362Eu        /* two records of 26 bytes, of a bonus */
#define Lifts 0x13662u        /* two records of 6 bytes */
#define PointsCount 0x1366Eu  /* TaskBonusPoints in the level, up to 4 */
#define HurryOn 0x13670u      /* enemies are in a hurry (TaskHurry) */
#define HurryPaused 0x13671u  /* the time to that isn't counted */
#define HiScoreReset 0x13672u /* Del was pressed: HiScoreInit saves the new list */
#define FontAlt 0x13673u      /* text is in the second font */
#define CheatOn 0x13674u      /* Space skips the level */
#define CheatHelps 0x13675u   /* how often Help was pressed in a pause. 5 set CheatOn */
/* objects are drawn, and that's all */
#define ObjectsFrozen 0x13676u
#define Paused 0x13677u
#define BossBusy 0x13678u /* one of the first stage's bosses moves, or a minion comes out */
/* The third stage's boss: */
#define BossHalfRate 0x13679u /* the Amiga version is slower while it's there. Unused here */
#define BossFalling 0x1367Au  /* it's beaten, and falls out of the picture */
#define BossHover 0x1367Bu    /* it stays where it is, and its mouth is shut */
#define BossSlots 0x1367Cu    /* where they are: a bit for each of the six places */
/* The second stage's, and the third's has all of these but the first and the last, too: */
#define BossMiddle 0x1367Du  /* it came up in the middle, with a part on each side */
#define BossPartHit 0x1367Eu /* a rod has hit it, until the boss looks again */
#define BossBeaten 0x1367Fu
#define BossAt 0x13680u   /* its X and Y, for its parts */
#define BossRise 0x13684u /* 4 to 0, one less each time: how high it comes up. 0 is the highest */
#define QuakeY 0x13686u   /* how far the picture has moved: always 0, as Quake does nothing here */
/* The last stage's: how its parts look while it changes. 0 ends them */
#define BossPose 0x13688u
/* Where the shot of bank 13 is, as X and Y, or 0. And then which way it goes, as a word */
#define Shot 0x1368Au
#define PrintCol 0x13690u   /* where the next letter goes. A text sets it with $80 on top... */
#define PrintRow 0x13692u   /* ...and this with $A0 */
#define PrintDelay 0x13696u /* frames from one letter to the next */
#define PrintBack 0x13698u  /* where a letter goes: Screen's picture, B's and A's */
#define PrintPlanesB 0x1369Cu
#define PrintPlanesA 0x136A0u
#define PrintColours 0x136A4u
#define TextCol 0x136A8u /* bit 0: TextNumber starts with a space */
#define TextRow 0x136AAu
#define TextScreen 0x136ACu
#define TextColours 0x136B0u
#define HUD_COLOURS 0xD87Cu   /* for that */
#define HiScoreList 0x136B4u  /* a ring: its first entry and its last */
#define TableShown 0x136BCu   /* TaskHiScoreReveal is through */
#define EntryRunning 0x136BDu /* somebody types a name */
#define HiScoreBuf 0x136BEu   /* a sector, while they're loaded or saved */
#define PictureEntry 0x136C2u /* where the story's picture that's loaded is in the table */
#define PictureSize 0x136C8u
#define PictureBlock 0x136CCu /* or 0 */
#define PictureStrip 0x136D0u /* its next image */
#define TitlePictureSize 0x136D4u
#define TitlePicture 0x136D8u
#define ExtraPictureSize 0x136DCu
#define ExtraPicture 0x136E0u
#define ColorCycleCount 0x136E4u /* 0 to 7. Below 0 there is no ColorCycle */
#define RenderInGame 0x136E6u    /* TaskRender has a level to draw */
#define ExtraOut 0x136E9u        /* the letters of ExtraBonus go */
#define ExtraPlayer 0x136EAu     /* and whose they are */
#define TileMasks 0x136EEu       /* a block of a mask for each tile */
#define FadeTint 0x136F2u        /* $100: all white */
#define FadeDark 0x136F4u        /* $100: all black */
#define PaletteCurrent 0x136F6u  /* the last one of PaletteSet */
#define TextBuf 0x136FAu         /* what TextNumber prints */
#define DemoMode 0x13706u
#define FireReleased 0x13707u /* bit 7: fire has been up since this was cleared */
#define AttractAbort 0x13708u
#define AbortOnFire 0x13709u
#define InGame 0x1370Au
#define BossStageOn 0x1370Bu
#define GameWon 0x1370Cu
#define LevelOver 0x1370Du
#define GameQuit 0x1370Eu
#define PrintFireCuts 0x1370Fu /* fire ends the next PrintString */
#define JoinBlocked 0x13710u
#define SlideDone 0x13711u /* TaskScrollIn is through */
#define ScreenCleared 0x13712u
#define RandomSeed 0x13714u
#define LevelIndex 0x13718u
#define DemoIndex 0x1371Cu /* the next demo */
#define BonusPaths 0x31C4u /* and the enemies': a word for each, which is where it is from here */
#define DemoLevels 0x5082u /* the level of each demo, as a word */
#define MainStack 0x1371Eu /* MainLoop's own, $100 bytes */
#define FramesPerPicture 0x1381Eu
#define JoyPort0Reply 0x13820u /* what the joystick itself says, without the keys */
#define PaletteNext 0x13822u
#define TimerBRegSave 0x13842u
#define KeyboardRegSave 0x13882u
#define PaletteSplits 0x138C2u    /* the table of the colours that change on the way down, or 0 */
#define PaletteSplitNext 0x138C6u /* where TimerBInt is in that */
#define PaletteSplitsLeft 0x138CAu
#define KeyboardIntNext 0x138CCu /* where the next byte goes on, or 0 */
#define TicksRun 0x138D0u        /* up to this FrameCount */
#define SpriteMaskFirst 0x138D2u /* of a row's first word, and of its last */
#define SpriteMaskLast 0x138D4u
#define SpriteLeft 0x138D6u
/* SpriteDrawWide's: how many of the words that it draws aren't seen, and whether there's one more
   of them than in the frame. Left of the picture it's one, of 8 bytes. */
#define SpriteUnseenLeft 0x138D8u
#define SpriteUnseen 0x138DAu
#define SpriteSpill 0x138DCu
#define VblRunning 0x138DEu
#define HudOn 0x138DFu
#define SfxSerial 0x138E0u      /* for each sound another CH_OWNER */
#define FlowerSfxFrame 0x138E2u /* the FrameCount of its last sound, which a frame has once */
#define AudioChannels 0x138E4u  /* three records of 14 bytes */
#define PsgMixer 0x1390Eu
#define MusicVoices 0x13914u /* four records of $C2 bytes */
#define SongCurrent 0x13C1Cu
#define SongRequest 0x13C1Eu
#define SongLevel 0x13C20u
#define MusicVolume 0x13C22u /* up to 200, for all of it */
#define MusicOff 0x13C24u
#define SineTable 0x650Au   /* a word for each of 256 angles, with 256 for 1 */
#define PointsTable 0xB0D6u /* what each of TaskBonusPoints is worth */
#define SongTable 0xFDA6u   /* the four tracks of each of the 10 songs */
#define PackTable 0xFBA2u   /* 8 bytes a pack: its sector, how many there are, and its size */

/* A task's block, $116 bytes or more. The head of a list is one too. */
#define TASK_NEXT 0x0
#define TASK_PREV 0x4
#define TASK_SP 0xE
#define TASK_STACK 0x12 /* up to: */
#define TASK_PRIO 0x112
#define TASK_SIZE 0x114

/* An object's: a task in OBJ_SIZE bytes, with these among the task's and past them. */
#define OBJ_SIZE 0x18C
#define OBJ_WATCH 0x8   /* a word, which was... */
#define OBJ_WATCHED 0xC /* ...this. The object is over once it has changed */
#define OBJ_PARENT 0x116
#define OBJ_CHILDREN 0x11A
#define OBJ_SIBLING 0x11E
#define OBJ_X 0x122 /* 16.16 */
#define OBJ_Y 0x126
#define OBJ_DX 0x12A
#define OBJ_DY 0x12E
#define OBJ_WAY 0x13E /* the last one that it went: a direction as in P_INPUT, or $12 */
/* bit 0: mirrored, 1: OBJ_Y isn't its priority, 2: not drawn, 3: it falls, 4: it's in the
   background (ObjectVanish). For 5 and 6 see ObjectDraw */
#define OBJ_FLAGS 0x145
#define OBJ_FRAME 0x146 /* a word: the bank, then the frame */
#define OBJ_ANIM 0x148  /* where its next frame is, a byte each */
#define OBJ_ANIM_START 0x14C
#define OBJ_ANIM_LEFT 0x150  /* ticks until then */
#define OBJ_ANIM_TICKS 0x154 /* for each frame. 0: none any more */
#define OBJ_PATH 0x158       /* an enemy's: where it goes... */
#define OBJ_RECORD 0x15C     /* a player's: that player */
#define OBJ_HOME_X 0x164     /* ...and where it starts */
#define OBJ_HOME_Y 0x166
#define OBJ_ON_LIFT 0x169

/* What's at Screen, CopperListA and CopperListB: a picture, and what of it goes to the next one. */
#define SCREEN_AT 0x0 /* a multiple of 256, as the hardware wants it */
#define SCREEN_QUEUE_END 0x4
#define SCREEN_BLOCK 0x8
#define SCREEN_SIZE 0xC
#define SCREEN_QUEUE 0x10    /* 6 bytes for a blit, and a word of 0 at the end */
#define SCREEN_BYTES 160     /* a line. 16 pixels are 8 bytes, a word for each plane */
#define LINE_OFFSETS 0xCD08u /* how many bytes a line is from the first, as a word for each */
#define MAP_SIZE 0xE0        /* bytes: 14 rows of 16 cells */

/* A frame in a bank: this header, and then the picture. The pack has it in four planes, one after
   the other. */
#define F_WIDTH 0x0
#define F_HEIGHT 0x2
#define F_X 0x4 /* from the object's place to the picture */
#define F_Y 0x6
#define F_KEY 0x8 /* the colour that isn't drawn, and from FrameInit on: */
#define F_MASK 0x8
#define F_MIRROR 0xC /* the same one mirrored, or itself as long as there's none */
#define F_WORDS 0x10 /* in a row */
#define F_PLANE 0x12 /* bytes in each of them */
#define F_SPARE 0x14 /* pixels that aren't used at the end of a row */
#define F_DATA 0x16

/* A player's record. */
#define P_SMASH 0x1 /* set for a frame when a smash lands */
#define P_SWING 0x2 /* it swings the enemy that's on its rod */
#define P_OUT 0x3   /* its lives aren't shown */
#define P_BANK 0x4
#define P_DEAD 0x5 /* its object ended a life */
#define P_HIT 0x6  /* enemies can touch it */
#define P_DYING 0x7
#define P_BUSY 0x8         /* fire is still down from the last ladder or the rod */
#define P_LADDER_FRAME 0x9 /* the frame that its ladders have */
#define P_EXTRA 0xA        /* the letters of EXTRA that it has, as bits */
#define P_PLAYBACK 0xB     /* its input comes from a demo */
#define P_RECORDING 0xC
#define P_INPUT 0xD /* this frame's joystick */
#define P_INPUT_PREV 0xE
#define P_START_FLAGS 0xF /* its object's OBJ_FLAGS at a life's start */
#define P_START_X 0x10
#define P_COMBO 0x12   /* flowers in a row */
#define P_FLASH 0x14   /* frames until enemies can touch it */
#define P_JOY 0x16     /* where its joystick is: JoyPort0 or JoyPort1 */
#define P_LADDERS 0x1A /* goes up to end the ladder that it built */
#define P_X 0x1C
#define P_Y 0x1E
#define P_HOLD 0x20  /* where the end of its rod is, as X and Y, or 0 */
#define P_CARRY 0x24 /* and the enemy on it */
#define P_SCORE 0x28
#define P_HISCORE 0x2C
#define P_RANK 0x30  /* where its new high score is in the table: from 0, or -1 */
#define P_ENTRY 0x32 /* and that entry, or 0 */
#define P_HUD_ROW 0x36
#define P_LIFE_COLOURS 0x38
#define P_LIFE_CHAR 0x3C
#define P_NAME 0x40 /* the text for it */
#define P_LIVES 0x44
#define P_STREAMS 0x46     /* its demos, $100 bytes each */
#define P_STREAM_AT 0x4A   /* where it is in one: an input, and how many frames that's for */
#define P_STREAM_LEFT 0x4F /* of those */

/* --- What the host does (machine.c, and hybrid.c or release.c) --- */

/* Translated code calls this at the top of each basic block, with the block's address in the
   original and the cycles that tools/charges.c gives it (ADR 0008). Interrupts come here, before
   the block does anything: their handlers have run when it returns. A block that's longer than a
   line of the picture, 512 cycles, is split, because colours change between two lines. */
void charge(uint32_t block, int cycles);
/* What mulu.w takes, for a charge: 2 cycles more for each bit that is set in by, and operand for
   getting that. */
static inline int mulu_cycles(uint16_t by, int operand)
{
    int cycles = 38 + operand;
    for (; by; by &= (uint16_t)(by - 1))
        cycles += 2;
    return (cycles + 3) & ~3;
}

/* The same for muls.w of two registers: 2 more for each bit of by that differs from the next one */
static inline int muls_cycles(uint16_t by) { return mulu_cycles((uint16_t)(by ^ by << 1), 0); }

/* The CPU's interrupt mask: at 4 the VBL waits, and at 3 it comes. */
void cpu_mask(unsigned level);
/* The scheduler keeps the original's A7 and A5, because its tasks go on with them, and D0 too. */
uint32_t cpu_sp(void);
void cpu_set_sp(uint32_t sp);
uint32_t cpu_task(void);
void cpu_set_task(uint32_t task);
void cpu_set_d0(uint32_t v);
/* A3 and A4 as the original leaves them. A wait keeps no registers, and two routines write through
   what the last task left there: PlayerSmash through A4 ($B664), and the beam of a bonus through A3
   ($A916). So C sets them wherever the original ends up with something else in them. */
void cpu_set_a3(uint32_t v);
void cpu_set_a4(uint32_t v);
/* TaskExit works with A0 and A4, too, and leaves the last task's A4. */
void cpu_set_a0(uint32_t v);
void cpu_push_a0_a4(void);
void cpu_pull_a0_a4(void);

/* Goes on at an address of the original, in C if a task or MainLoop is translated there. It never
   comes back: tasks end with TaskExit. */
void go_on(uint32_t at);
/* A task is ending, and nothing uses its stack any more. */
void task_ends(uint32_t task);
/* Stops the program for good, with the reason. */
void stop(const char *format, ...);

/* The hardware's registers (hw.h). An access comes after the charge of its block, and counts from
   where that starts. So where the time matters, with the keyboard controller and the sound chip,
   the original's instruction starts a charge of its own. */
uint8_t hw_rd8(uint32_t a);
void hw_wr8(uint32_t a, uint8_t v);
static inline void hw_wr16(uint32_t a, uint16_t v)
{
    hw_wr8(a, (uint8_t)(v >> 8));
    hw_wr8(a + 1, (uint8_t)v);
}
void hw_set(uint32_t a, uint8_t bits); /* bset, and bclr: */
void hw_clear(uint32_t a, uint8_t bits);
/* movep.w to the sound chip: selects one of its registers, and writes it. */
void psg_write(uint8_t reg, uint8_t v);

/* A routine that C calls starts with this, because parity --original can leave it to the original
   all the same. It has the routine's address, and each register that a parameter is in with its
   value. If it's true, the original has run, and its result is in cpu_reg. */
#define ORIGINAL(...)                                                                              \
    original((const uint32_t[]){__VA_ARGS__}, sizeof (uint32_t[]){__VA_ARGS__} / sizeof(uint32_t))
bool original(const uint32_t *call, size_t n);
enum { D0, D1, D2, D3, D4, D5, D6, D7, A0, A1, A2, A3, A4, A5, A6, SR };
uint32_t cpu_reg(int r);
#define Z 4u /* in SR */

/* For what keeps the original's stack. */
static inline void cpu_push(uint32_t v)
{
    cpu_set_sp(cpu_sp() - 4);
    wr32(cpu_sp(), v);
}
static inline void cpu_drop(uint32_t bytes) { cpu_set_sp(cpu_sp() + bytes); }

/* What an interrupt found in the original's registers, as movem.l saves it: bit 0 of regs is D0,
   and bit 14 is A6. They're all as they were when a handler in C returns. */
static inline void cpu_store(uint32_t a, uint16_t regs)
{
    for (int r = D0; r <= A6; r++)
        if (regs >> r & 1)
            wr32(a, cpu_reg(r)), a += 4;
}

/* The original's critical sections. IntsOff is within a block, and at is the address of the subq.w
   that IntsOn starts with. */
static inline void IntsOff(void)
{
    cpu_mask(4);
    wr16(IntsOffNest, (uint16_t)(rd16(IntsOffNest) + 1));
}
static inline void IntsOn(uint32_t at)
{
    charge(at, 28);
    wr16(IntsOffNest, (uint16_t)(rd16(IntsOffNest) - 1));
    if (!rd16(IntsOffNest)) {
        charge(at + 6, -4 + 16);
        cpu_mask(3);
    }
}

/* --- core.c --- */

void MemInit(void);
void FreeListsInit(void);
void MemAddRegion(uint32_t start, uint32_t size);
uint32_t AllocMemWait(uint32_t size); /* never 0 */
uint32_t AllocMemClear(uint32_t size);
void FreeMem(uint32_t block, uint32_t size);
uint32_t MemLargest(void);
uint32_t RandomNext(void);

/* --- frame.c --- */

void MainInit(void);
void MainLoop(void);
void DiskInit(void);
void KeyboardInt(void);
void KeyboardInit(void);
void KeyboardSend(uint8_t byte);
void ReadJoysticks(void);
void VblHandler(void);
void InstallVblHandler(void);
void VblKeyCommands(void);
void VblPalette(void);
void TimerBInt(void);
void PaletteSplitsSet(uint32_t splits);
void PaletteSplitsClear(void);

/* --- bank.c --- */

typedef struct {
    uint32_t size; /* unpacked */
    uint16_t sector, count;
} pack_place;
#define PACK_SPACE 0x110 /* what Unpack needs behind a pack */
pack_place PackLookup(uint16_t pack);
void DiskReadRetry(uint16_t sector, uint16_t count, uint16_t flags, uint32_t to);
void DiskMotorOff(void);
uint32_t Unpack(uint32_t at); /* its size, or 0 if there's no pack */
void BankRef(uint16_t bank);
void BankUnref(uint16_t bank);
void BankFree(uint16_t bank, uint32_t at);
uint32_t BankFrame(uint16_t index); /* or 0 */
void BankFreeAll(void);
void BankFreeUnused(void);
void BankLoadPending(void);
void BankMirror(uint16_t bank);
void FrameInterleave(uint32_t frame);
uint32_t FrameMirrorGet(uint32_t frame);

/* --- sched.c --- */

#define CurrentTask cpu_task() /* its block, or a list's head while the scheduler is at work */
void TaskListsInit(void);
void RunTaskListMain(void);
void RunTaskListVbl(void);
void RunTaskListFrame(void);
void Yield(void);
void WaitFrame(void);
void WaitTicks(int16_t ticks);
void YieldN(uint16_t n);
void TaskExit(void); /* doesn't return */
/* A task is told by its address in the original, in C or not. They return its block. */
uint32_t SpawnTaskMain(int16_t prio, uint16_t size, uint32_t entry);
uint32_t SpawnTaskVbl(int16_t prio, uint16_t size, uint32_t entry);
uint32_t SpawnTaskFrame(int16_t prio, uint16_t size, uint32_t entry);
uint32_t SpawnTaskVblRetry(int16_t prio, uint16_t size, uint32_t entry);
/* CurrentTask's, if it's an object */
static inline int16_t obj_x(void) { return (int16_t)rd16(CurrentTask + OBJ_X); }
static inline int16_t obj_y(void) { return (int16_t)rd16(CurrentTask + OBJ_Y); }
static inline void set_flags(uint8_t bits)
{
    wr8(CurrentTask + OBJ_FLAGS, rd8(CurrentTask + OBJ_FLAGS) | bits);
}
static inline void clear_flags(uint8_t bits)
{
    wr8(CurrentTask + OBJ_FLAGS, (uint8_t)(rd8(CurrentTask + OBJ_FLAGS) & ~bits));
}

/* --- The other translated routines --- */

void TaskHud(void); /* hud.c */
/* object.c */
void TaskFlowersAll(void);
void TaskFlowersMessage1(void);
void TaskFlowersMessage2(void);
void TaskHurry(void);
void TaskLevelEnd(void);
void TaskLoading(void);
/* These return the object's block. entry is the original's address of its task. */
uint32_t ObjectSpawn(uint32_t entry); /* at 0, 0, until ObjectEpoch changes */
uint32_t ObjectSpawnPrio(int16_t prio, uint32_t entry);
uint32_t ObjectAlloc(int16_t prio, uint32_t entry); /* where CurrentTask is, and as long as that */
uint32_t ObjectAllocRetry(int16_t prio, uint32_t entry);
uint32_t ObjectSpawnChild(uint32_t entry); /* the same with priority 0 */
uint32_t ObjectSpawnChildRetry(uint32_t entry);
void ObjectWatch(uint32_t word);
bool ObjectExpired(void); /* the word that it watches has changed */
void ObjectExpire(void);
void ObjectRewatch(void);
void ObjectAnim(uint32_t anim, uint16_t ticks);
void ObjectAnimStop(void);
bool ObjectStep(void);        /* a frame. True once it has expired */
bool ObjectSteps(uint16_t n); /* or until then */
void ObjectStepUntil(void);   /* it has expired */
void ObjectOnLift(void);      /* sets OBJ_ON_LIFT, and Y with it */
void ObjectVanish(void);      /* it's in the background from now on, or ObjectReappear: not */
void ObjectReappear(void);
void ObjectExit(void); /* doesn't return */
typedef struct {
    uint32_t x, y; /* 16.16 */
} circle_point;
/* A place on a circle, from its middle. A whole turn is 256, and 256 is a radius of a pixel. */
circle_point CirclePoint(uint16_t angle, uint16_t radius);
/* player.c */
void TaskPlayerObject(void);
void TaskLadder(void);
void TaskLadderDown(void);
void TaskRodTip(void);
void TaskCarried(void);
void TaskScorePopup(void);
void ScorePopup(uint16_t points); /* the player gets them, too */
uint8_t PlayerInput(void);
bool PlayerStep(void);             /* a frame. True once its object has expired */
uint8_t PlayerTerrain(uint8_t in); /* what the level leaves of an input */
/* enemy.c */
void TaskEnemy(void);
void TaskCaughtGlow(void);
void TaskSmashPieces(void);
void TaskLiftPieces(void);
void TaskThrow(void);
void TaskShotUp(void);
void TaskBoomerang(void);
void TaskReachE(void);
void TaskReach7(void);
void TaskReachMiddle(void);
void TaskEnemyLetOut(void);
void TaskBoss16(void);
void TaskBoss17(void);
void TaskBossPart(void);
void TaskBossSpout(void);
void TaskBoss18(void);
void TaskBoss18Arm(void);
void TaskBoss18Mouth(void);
void TaskBoss18EyeLow(void);
void TaskBoss18EyeHigh(void);
void TaskBoss19(void);
void TaskBoss19B(void);
void TaskBoss19Spark(void);
void TaskBoss19C(void);
void TaskBoss19Halo(void);
void TaskBoss19HandL(void);
void TaskBoss19HandR(void);
void TaskBoss19D(void);
void TaskBoss19Mouth(void);
void TaskBoss19Eyes(void);
void TaskBoss19Drop(void);
void TaskBoss19Fireball(void);
void TaskBoss19Part(void);
void TaskBoss19Fall(void);
void Boss19Parts(void);  /* it changes, by BossPose */
void Boss19Beaten(void); /* for the last time, so the game is won */
void TaskBossMinion(void);
uint16_t BossHitFlash(void); /* returns what PlaySfx does */
void EnemyThink(void);
bool EnemyFall(void); /* a pixel down, if there's nothing under it */
/* Whether there's a ladder, a floor or one of them that far from the object, 6 pixels to both sides
 */
bool LadderNear(int16_t x, int16_t y);
bool FloorNear(int16_t x, int16_t y);
bool FloorLadderNear(int16_t x, int16_t y);
/* The first player that has something closer than dx and dy to the object, or 0: the end of a rod
   that's out, the player itself, if enemies can touch it, and the player itself in any case. */
uint32_t PlayerHolding(uint16_t dx, uint16_t dy);
uint32_t PlayerTouching(uint16_t dx, uint16_t dy);
uint32_t PlayerNear(uint16_t dx, uint16_t dy);
void EnemyChargeTimer(void);
void EnemyWaitTimer(void);
void EnemyAppear(void);
uint32_t PlayerPick(void);
uint32_t PlayerOther(uint32_t player); /* or the same one, if there's no other */
/* bonus.c */
void BonusOut(void); /* returns once a player has it */
void TaskBonusBlast(void);
void TaskBonusBeam(void);
void TaskBonusBall(void);
void TaskBonus4(void);
void TaskBonusBall4(void);
void TaskBonus5(void);
void TaskBonusSpark(void);
void TaskBonus6(void);
void TaskBonusBolt(void);
void TaskBonusSpread(void);
void TaskBonusHalf(void);
void TaskBonusExtra(void);
void TaskBonusPoints(void);
/* flow.c */
void TaskGameFlow(void);
void TitleScreen(void);
void PlayersInit(void);
void TaskPlayer(void);
bool AnyPlayerActive(void);
void WaitTicksAbortable(int16_t ticks); /* or until fire, with AbortOnFire, or AttractAbortCheck */
bool AttractAbortCheck(void);           /* a player is there, or AttractAbort is set */
bool FireEdge(void);                    /* fire is pressed, and wasn't before */
void WaitFireUp(void);
void HiScoreInit(void);
void HiScoreSave(void); /* to the disk */
void HiScoreShow(void);
void HiScoreTable(void); /* waits until it's all there */
void TaskHiScoreReveal(void);
void GameOver(void);
void TaskNameEntry1(void);
void TaskNameEntry2(void);
void TaskWalker0(void);
void TaskWalker1(void);
void TaskWalker2(void);
void TaskWalkDrop(void);
void TitlePictureLoad(void);
void Attract(void);
void AttractTitle(void);
void TitleText(void); /* PictureBlit can end with it */
void TitlePictureFree(void);
void PictureLoad(uint16_t picture); /* of the story, from 0 to 5 */
void PictureShow(void);
void PictureFree(void);
void PictureScreen(uint16_t picture); /* loads, shows and frees it */
void RunDemo(void);
void PlayGame(void);
void LevelPlay(void);
void ExtraCheck(void);
void ExtraBonus(uint32_t player); /* for all the letters of EXTRA */
void ExtraLetterE(void);
void ExtraLetterX(void);
void ExtraLetterT(void);
void ExtraLetterR(void);
void ExtraLetterA(void);
void ExtraBadge(void);
void TaskExtraFlash(void);
void LevelPictures(void);
void LevelAfter(void);
void GameOverScreen(void);
void BossClear(void);
void TaskFireworks(void);
void TaskBurst(void);
void TaskSpark(void);
void LevelBanksRef(uint32_t record);
void LevelBanksUnref(void); /* LevelRecord's */
void PlayerGame(void);
uint16_t PlayerReadInput(uint32_t player);

/* level.c */
void TileMasksBuild(void);
void MapPackFreeStale(void);
void MapPackRequest(uint16_t pack);
void MapPackUnref(void);
uint16_t LevelMapPack(uint16_t level, uint16_t *first);
uint32_t LevelRecordSet(void); /* of LevelIndex */
/* The same two for the boss after that level */
uint16_t ExtraStageMapPack(uint16_t level, uint16_t *first);
uint32_t BossRecordSet(void);
void LoadingScreen(void);
void MapPackLoadPending(void);
void MapDraw(void);
/* A tile of what's in the level, over the one that the map has there, into Screen. Below 0 it's the
   map's alone. With queue it goes on to the other two. */
void TileDraw(uint16_t col, uint16_t row, int16_t tile, bool queue);
void FlowersAnimate(void); /* one of them, by PictureCount */
/* What LevelRecord has for the level */
void LevelFloors(void);
void LevelFlowers(void);
void LevelLadders(void);
void LevelCellPairs(void);
void LevelLifts(void);
void TaskLift(void);
void LevelBobbers(void);
void TaskBobber(void);
void TaskBobberMount(void);
void EnemiesSpawn(void);
/* music.c */
void AudioInit(void);
void ChannelStop(uint32_t channel);
uint32_t ChannelAlloc(uint16_t priority, uint16_t owner); /* or 0 */
void ChannelNoteSet(uint32_t channel, uint16_t note);
void ChannelVolumeSet(uint32_t channel, uint8_t volume);
void ChannelToneOff(uint32_t channel);
void ChannelNoiseOn(uint32_t channel);
/* From 13 on there's none. It returns what's in D0 then: the priority of the sound's task, or 0 if
   it gets no channel. */
uint16_t PlaySfx(uint16_t sound);
/* The running sound's channel. If that's somebody else's by now, they end the task. */
uint32_t SfxCheck(void);
uint32_t SfxWaitFrame(void);
void SfxEnd(uint32_t channel); /* and the task with it */
void TaskSfxRod(void);
void TaskSfxFall(void);
void TaskSfxBonusOut(void);
void TaskSfxSmash(void);
void TaskSfxLastSmash(void);
void TaskSfxBonusTaken(void);
void TaskSfxLiftShot(void);
void TaskSfxBlast(void);
void TaskSfxBossHit(void);
void TaskSfxRebound(void);
void TaskSfxBounce(void);
void TaskSfxLadder(void);
void TaskMusic(void);
void VoiceNoteOn(uint32_t voice);
void VoiceUpdate(uint32_t voice);
void MusicCmdEnd(uint32_t voice);

/* gfx.c */
void TaskRender(void);
void TaskCopperSwap(void);
void BlockCopy(uint32_t from, uint32_t to, uint16_t size, uint16_t skip);
void BlitQueueRun(uint32_t source, uint32_t list);
void TaskListSort(uint32_t head);
void ColorCycle(void);
void BlitQueueAdd(uint16_t size, uint16_t skip, uint16_t at); /* copies from BlitSource */
void CopperInit(void);
void ScreenInit(uint32_t list, uint32_t size);
void BossScreenAlloc(void); /* BlitSource2 is BossScreen until BossScreenFree */
void BossScreenFree(void);
void QueueInit(uint32_t list);
void ScreenClear(void);    /* waits until the pictures that are shown are clear, too */
void ScreenFill(void);     /* the same with the last colour, and ScreenCleared stays */
void BlitQueueWait(void);  /* waits until all of the blits are done */
void QueueClearBoth(void); /* and then has Screen copied to the others */
/* Copies a picture to Screen, and from there to the others. from has it in four planes, one every
   so many bytes. at counts from 16 lines above the screen, and one that starts there has its first
   16 rows left out. TitleText may go on top of it. */
void PictureBlit(uint16_t at, uint16_t width, uint16_t rows, uint16_t plane, uint32_t from,
                 bool text);
void PlanesCopy(uint16_t words, uint16_t rows, uint16_t plane, uint16_t skip, uint32_t from,
                uint32_t to);
/* The first 256 pixels of so many lines, up to 200. */
void LinesCopy(uint32_t from, uint32_t to, uint16_t rows);
void PlayAreaRestore(void); /* these, from BlitSource to CopperListOther */
/* Moves the picture down by some rows, which come from from. */
void ScrollDownFrom(uint16_t rows, uint32_t from);
void LevelSlideIn(void);
void TaskScrollIn(void);
void TextErase(void);
void PaletteSet(uint32_t palette);
uint16_t ColorTint(uint16_t colour);  /* by FadeTint */
uint16_t ColorScale(uint16_t colour); /* by FadeDark */
void PaletteRefresh(void);            /* for a new FadeTint or FadeDark */
void FadeIn(void);                    /* and waits until it's over */
void FadeOut(void);
void FlashSpawn(void);
void TaskFlash(void);
void TextInit(void);
void TextToLists(void);  /* PrintString's letters go where the screens are now */
void TextToScreen(void); /* or only to Screen */
/* The HUD: its picture, and texts in TextColours. A place counts one letter, and a row 8 lines. */
void HudPanelDraw(void);
void TextPrint(uint32_t text);
void TextNumber(uint32_t value, uint16_t digits);
void BigGlyph(uint8_t c, uint16_t col, uint16_t row);
void HudGlyph(uint8_t c, uint16_t col, uint16_t row);
void PrintString(uint32_t text); /* at PrintDelay, in PrintColours */
void PrintChar(uint8_t c);
void PrintSpace(void);
uint32_t NumberFormat(uint32_t value, uint16_t digits, uint32_t to); /* where the text ends */
void PrintNumber(uint32_t value, uint16_t digits);
/* A frame into the picture of list, and its place into that one's queue. It's cut at bottom, a
   line. */
void SpriteDraw(uint32_t frame, int16_t x, int16_t y, int16_t bottom, uint32_t list);
/* SpriteDraw's ends for a frame that's one word wide, two, and more. spare is how many pixels of
   those it doesn't use, and at is where it goes in the picture of list, before it's cut at the
   left. */
void SpriteDraw16(int16_t x, int16_t spare, uint16_t rows, uint32_t list, uint32_t mask,
                  uint32_t data, uint32_t at);
void SpriteDraw32(int16_t x, int16_t spare, uint16_t rows, uint32_t list, uint32_t mask,
                  uint32_t data, uint32_t at);
void SpriteDrawWide(int16_t x, uint16_t words, int16_t spare, uint16_t rows, uint32_t list,
                    uint32_t mask, uint32_t data, uint32_t at);

/* --- From the host (original.c or release.c) --- */

/* DiskIo, which waits until the load is over. flags has 0 to read and 1 to write, and maybe
   DISK_MOTOR_OFF, for when it's over. It returns whether it has failed, which it never does here.
 */
#define DISK_MOTOR_OFF 0x8000u
bool DiskIo(uint16_t sector, uint16_t count, uint16_t flags, uint32_t at);
void FreeMemOnNext(uint32_t addr, uint32_t size); /* what TaskExit has left to do */

#endif
