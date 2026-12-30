#ifndef GAME_H
#define GAME_H

/* The translated game, from the Amiga port's src/core.h and src/ram.h. Each routine is named as in
   re/symbols.txt. What the original passes in registers are its parameters, and what it leaves in
   A0 or in the Z flag is what it returns. */

#include <stdbool.h>
#include <stdint.h>

#include "mem.h"

/* --- Memory, named as in re/symbols.txt, or as in the Amiga port where it's part of something ---
 */

#define Vars 0x12470u
#define TaskListMain 0x12EAAu
#define TaskListVbl 0x12FC0u
#define TaskListFrame 0x130D6u
#define TaskCount 0x131ECu
#define FrameCount 0x131F2u
#define ObjectEpoch 0x131F8u /* goes up to end every object that watches it */
#define EnemyEpoch 0x131FEu
#define LevelCount 0x13200u
#define IntsOffNest 0x13202u
#define Player1 0x1358Cu
#define Player2 0x135DCu
#define HurryOn 0x13670u     /* enemies are in a hurry (TaskHurry) */
#define HurryPaused 0x13671u /* the time to that isn't counted */
#define FontAlt 0x13673u     /* text is in the second font */
#define TextCol 0x136A8u     /* bit 0: TextNumber starts with a space */
#define TextRow 0x136AAu
#define TextColours 0x136B0u
#define DemoMode 0x13706u
#define MainStack 0x1371Eu       /* MainLoop's own, $100 bytes */
#define SpriteMaskFirst 0x138D2u /* of a row's first word, and of its last */
#define SpriteMaskLast 0x138D4u
#define SpriteLeft 0x138D6u
#define HudOn 0x138DFu

/* A task's block, $116 bytes or more. The head of a list is one too. */
#define TASK_NEXT 0x0
#define TASK_PREV 0x4
#define TASK_SP 0xE
#define TASK_STACK 0x12 /* up to: */
#define TASK_PRIO 0x112
#define TASK_SIZE 0x114

/* An object's: a task in $18C bytes, with these past the task's. */
#define OBJ_X 0x122 /* 16.16 */
#define OBJ_Y 0x126
#define OBJ_DX 0x12A
#define OBJ_FLAGS 0x145 /* bit 0: mirrored */
#define OBJ_FRAME 0x146 /* a word: the bank, then the frame */

/* A player's record. */
#define P_BANK 0x4
#define P_RECORDING 0xC
#define P_SCORE 0x28
#define P_HUD_ROW 0x36

/* --- What the host does (hybrid.c) --- */

/* Translated code calls this at the top of each basic block, with the block's address in the
   original and the cycles that tools/charges.c gives it (ADR 0008). Interrupts come here, before
   the block does anything: their handlers have run when it returns. A block that's longer than a
   line of the picture, 512 cycles, is split, because colours change between two lines. */
void charge(uint32_t block, int cycles);

/* The CPU's interrupt mask: at 4 the VBL waits, and at 3 it comes. */
void cpu_mask(unsigned level);
/* The scheduler keeps the original's A7 and A5, because its tasks go on with them, and D0 too. */
uint32_t cpu_sp(void);
void cpu_set_sp(uint32_t sp);
uint32_t cpu_task(void);
void cpu_set_task(uint32_t task);
void cpu_set_d0(uint32_t v);
/* TaskExit works with A0 and A4, too, and leaves the last task's A4 (LeftA4). */
void cpu_set_a0(uint32_t v);
void cpu_set_a4(uint32_t v);
void cpu_push_a0_a4(void);
void cpu_pull_a0_a4(void);

/* Runs the task that starts at an address of the original, in C if it's translated. It never comes
   back: tasks end with TaskExit. */
void run_task(uint32_t entry);
/* A task is ending, and nothing uses its stack any more. */
void task_ends(uint32_t task);
/* Stops the program for good, with the reason. */
void stop(const char *format, ...);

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

/* --- The other translated routines --- */

void TaskHurry(void);               /* object.c */
void TaskLoading(void);             /* object.c */
void HudDrawScore(uint32_t player); /* hud.c */
/* gfx.c: SpriteDraw's end for a frame that's two words wide. spare is how many pixels of those it
   doesn't use, and at is where it goes in the picture of list, before it's cut at the left. */
void SpriteDraw32(int16_t x, int16_t spare, uint16_t rows, uint32_t list, uint32_t mask,
                  uint32_t data, uint32_t at);
/* gfx.c: A3 and A4 as the original's last sprite leaves them. A wait keeps no registers, and two
   routines write through what the last task left there: PlayerSmash through A4 ($B664), and the
   beam of a bonus through A3 ($A916). */
extern uint32_t LeftA3, LeftA4;

/* --- Still the original's (traps.c) --- */

uint32_t AllocMemWait(uint32_t size);
void FreeMemOnNext(uint32_t addr, uint32_t size); /* for TaskExit */
void ObjectWatch(uint32_t word);
bool ObjectExpired(void); /* the word that it watches has changed */
void ObjectAnim(uint32_t anim, uint16_t ticks);
bool ObjectStep(void); /* a frame. True once it has expired */
void ObjectExit(void); /* doesn't return */
void TextNumber(uint32_t value, uint16_t digits);
void TextPrint(uint32_t text);

#endif
