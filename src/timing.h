#ifndef TIMING_H
#define TIMING_H

/* 68000 cycles (ADR 0008): Musashi's, corrected for the instructions that it counts wrong, and
   rounded up as the Atari does. The hybrid times untranslated code with them, and the charges of
   translated code are counted with the same ones. The waits for the hardware are in machine.c.
   Never shipped. */

#include <stdbool.h>
#include <stdint.h>

/* The last instruction left 2 cycles over (timing.c). */
extern bool TimingLeftOver;

/* Initialises Musashi as a 68000 and corrects its cycle table. */
void timing_init(void);

/* Runs one instruction on Musashi and returns its cycles. */
int timing_step(void);

/* The count for the instruction at pc, without running it. */
typedef struct {
    unsigned len;    /* bytes */
    int cycles;      /* the taken path, for a conditional branch */
    int not_taken;   /* what it takes on top of that when it falls through */
    bool cond;       /* a conditional branch: Bcc or DBcc */
    bool ends;       /* ends a basic block: a branch, jump, call or return */
    bool dynamic;    /* depends on data too: the C charges the rest at run time */
    uint32_t target; /* of a branch, or 0 */
} timing_insn;

/* left_over is TimingLeftOver before it, and then after it. */
timing_insn timing_count(uint32_t pc, bool *left_over);

/* Marks the basic blocks' first instructions in [start, end): leader[(a - start) / 2] for address
   a. A block starts at start, at each branch target inside, and after each instruction that ends
   one. */
void timing_leaders(uint32_t start, uint32_t end, bool *leader);

#endif
