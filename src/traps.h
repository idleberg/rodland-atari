#ifndef TRAPS_H
#define TRAPS_H

#include <stdint.h>

/* Where the original goes on in C (ADR 0005). */
typedef struct {
    uint32_t addr, end; /* of the original's code */
    enum {
        TRAP_ROUTINE,   /* what it leaves in registers, but for its results, can differ */
        TRAP_EXACT,     /* the registers and the stack are the original's all the way */
        TRAP_TASK,      /* a task from its start to its end, and so are MainInit and MainLoop */
        TRAP_INTERRUPT, /* a handler, up to its rte. It leaves every register as it was */
        TRAP_PART, /* more of the code of the next one that isn't a part, from somewhere else */
    } kind;
    void (*fn)(void);          /* or, with parameters or results: */
    void (*with)(uint32_t *r); /* r has D0-D7, A0-A6 and SR */
} trap;
extern const trap Traps[];
extern const int TrapCount;

/* The one that t is a part of, or t itself. */
static inline const trap *trap_whole(const trap *t)
{
    while (t->kind == TRAP_PART)
        t++;
    return t;
}

/* --- The hybrid's alone --- */

/* Runs a routine of the original for C, from the registers and on the stack that are there. */
void call_original(uint32_t addr);
/* The same with a jump, until A7 is back at sp. */
void jump_original(uint32_t addr, uint32_t sp);
/* What C has in the registers is of no use to the original that goes on. */
void leave_garbage(void);

#endif
