#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>

/* The scheduler's coroutines (ADR 0006), for the host. Every task has one, in C or not, because the
   original's tasks call routines in C that wait. MainLoop has one too. They don't resume each
   other: whichever has to go on next is resumed from sched_run. */

#define MAX_COROUTINES 256 /* ponytail: a fixed table, grow it if a level runs out */
typedef struct {
    bool used;
    uint32_t block;   /* its task's. 0: MainLoop's */
    uint32_t entry;   /* where its task starts, in the original */
    uint32_t c_stack; /* C is at work in it, and took over with A7 here. Or 0 */
    uintptr_t low;    /* how far down its native stack goes, while it isn't running */
} coroutine;
extern coroutine Coroutines[MAX_COROUTINES];
extern int CoroutinesEnd; /* those in use are before this one */
extern int Current;       /* the one that's running */

/* Drops them all, and makes MainLoop's, which runs start. */
void sched_init(void (*start)(void));

/* Goes on with the current one, until one calls sched_outside(NULL). */
void sched_run(void);

/* From a coroutine: has sched_run call fn, on the program's own stack, and then goes on. With NULL,
   sched_run returns, and it goes on in the next one. */
void sched_outside(void (*fn)(void));

/* From sched_outside's fn: keeps all of the scheduler's native state, or goes back to it. Then the
   sched_outside that kept it returns once more. */
void sched_copy(bool back);

/* Where C took over, on the stack that a is on, if it's below that. Else 0. What's on that stack
   from there down differs from what the original has. */
uint32_t sched_c_stack(uint32_t a);

#endif
