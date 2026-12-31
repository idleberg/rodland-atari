/* The task scheduler, $5BAC-$5D16, from the Amiga port's src/sched.c, with each task as a native
   coroutine (ADR 0006). Blocks, links, priorities and sizes stay in ram.

   Most VBLs find the original in the routines up to YieldN, and parity compares memory there. So
   they keep its stack and registers, and charge each instruction by itself. */
#include "scheduler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"

#define MCO_NO_DEFAULT_ALLOCATORS
#define MINICORO_IMPL
#include "minicoro.h"

#define LIST_SIZE 0x116 /* from one list's head to the next one's */
#define LISTS 3

coroutine Coroutines[MAX_COROUTINES];
int CoroutinesEnd, Current;

/* --- Coroutines --- */

#define COROUTINE_SIZE 0xF000 /* minicoro's own part, and then the stack */
#define BELOW 4096            /* more than what's on a stack below sched_outside's frame */

static uint64_t Memory[MAX_COROUTINES][COROUTINE_SIZE / 8];
static void (*Start)(void), (*Outside)(void);
static bool Asked;         /* for Outside */
static int Callers[LISTS]; /* the coroutine that runs each list, which its head stands for */
static uint32_t Ended;     /* the block of a task that's over, until it's free */

/* A coroutine that fails is a bug in the port, and there is nothing left to go on with. */
static void check(mco_result result)
{
    if (result == MCO_SUCCESS)
        return;
    fprintf(stderr, "sched: task $%06X: %s\n", (unsigned)Coroutines[Current].block,
            mco_result_description(result));
    abort();
}

static mco_coro *native(int i) { return (mco_coro *)Memory[i]; }

static uintptr_t stack_end(int i)
{
    return (uintptr_t)native(i)->stack_base + native(i)->stack_size;
}

/* What the last task leaves to do on the stack of the one that goes on: the rts of Yield, or what
   comes after TaskExit. */
static void take_over(void)
{
    uint32_t ended = Ended;
    Ended = 0;
    if (ended)
        FreeMemOnNext(ended, rd16(ended + TASK_SIZE));
    else
        charge(0x5BCE, 16);
}

static void run_coroutine(mco_coro *co)
{
    (void)co;
    if (Coroutines[Current].block) {
        take_over();
        cpu_drop(4); /* its entry was on its stack */
        go_on(Coroutines[Current].entry);
    } else {
        Start();
    }
    stop("a task returned"); /* the original would go on at what's above its stack */
}

/* A task gets one when it has its first turn, because the original can have spawned it. */
static int new_coroutine(uint32_t block, uint32_t entry)
{
    int i = 0;
    while (i < MAX_COROUTINES && (Coroutines[i].used || i == Current)) /* it may be ending */
        i++;
    if (i == MAX_COROUTINES)
        stop("more than %d tasks", MAX_COROUTINES);
    mco_desc desc = mco_desc_init(run_coroutine, 0);
    check(desc.coro_size > COROUTINE_SIZE ? MCO_OUT_OF_MEMORY : mco_init(native(i), &desc));
    Coroutines[i] = (coroutine){true, block, entry, 0, stack_end(i) - BELOW};
    if (i >= CoroutinesEnd)
        CoroutinesEnd = i + 1;
    return i;
}

void sched_init(void (*start)(void))
{
    memset(Coroutines, 0, sizeof Coroutines);
    CoroutinesEnd = 0;
    Ended = 0;
    Asked = false;
    Start = start;
    Current = -1;
    Current = new_coroutine(0, 0);
}

void sched_run(void)
{
    for (;;) {
        check(mco_resume(native(Current)));
        if (!Asked)
            continue;
        Asked = false;
        if (!Outside)
            return;
        Outside();
    }
}

/* From a coroutine to sched_run. */
static void leave(int from)
{
    volatile char here;
    uintptr_t low = (uintptr_t)&here - BELOW, least = (uintptr_t)native(from)->stack_base;
    Coroutines[from].low = low > least ? low : least;
    check(mco_yield(native(from)));
}

void sched_outside(void (*fn)(void))
{
    Outside = fn;
    Asked = true;
    leave(Current);
}

void sched_copy(bool back)
{
    static uint64_t memory[MAX_COROUTINES][COROUTINE_SIZE / 8];
    static struct {
        coroutine coroutines[MAX_COROUTINES];
        int end, current, callers[LISTS];
        uint32_t ended;
    } saved;
    if (back) {
        memcpy(Coroutines, saved.coroutines, sizeof Coroutines);
        memcpy(Callers, saved.callers, sizeof Callers);
        CoroutinesEnd = saved.end, Current = saved.current, Ended = saved.ended;
    } else {
        memcpy(saved.coroutines, Coroutines, sizeof Coroutines);
        memcpy(saved.callers, Callers, sizeof Callers);
        saved.end = CoroutinesEnd, saved.current = Current, saved.ended = Ended;
    }
    for (int i = 0; i < CoroutinesEnd; i++) {
        if (!Coroutines[i].used)
            continue;
        uint8_t *at = (uint8_t *)Memory[i], *kept = (uint8_t *)memory[i];
        /* minicoro's part has the stack's place, which is the same for all of them */
        size_t own = (size_t)((uint8_t *)native(i)->stack_base - at),
               low = (size_t)(Coroutines[i].low - (uintptr_t)at),
               end = (size_t)(stack_end(i) - (uintptr_t)at);
        memcpy(back ? at : kept, back ? kept : at, own);
        memcpy((back ? at : kept) + low, (back ? kept : at) + low, end - low);
    }
}

uint32_t sched_c_stack(uint32_t a)
{
    for (int i = 0; i < CoroutinesEnd; i++) {
        const coroutine *c = &Coroutines[i];
        if (c->used && a <= c->c_stack && a >= (c->block ? c->block + TASK_STACK : MainStack))
            return c->c_stack;
    }
    return 0;
}

/* Goes on with CurrentTask, whose A7 it is now. */
static void switch_task(void)
{
    uint32_t list = CurrentTask - TaskListMain;
    int to = -1;
    if (list % LIST_SIZE == 0 && list / LIST_SIZE < LISTS)
        to = Callers[list / LIST_SIZE];
    for (int i = 0; to < 0 && i < CoroutinesEnd; i++)
        if (Coroutines[i].used && Coroutines[i].block == CurrentTask)
            to = i;
    if (to < 0) /* its first turn: where it starts is on its stack, as if it had been called */
        to = new_coroutine(CurrentTask, rd32(cpu_sp()));
    if (to == Current)
        return;
    int from = Current;
    Current = to;
    leave(from);
}

/* --- The routines --- */

/* $5BC4. Its caller has pushed where the task goes on. */
void Yield(void)
{
    charge(0x5BC4, 16);
    wr32(CurrentTask + TASK_SP, cpu_sp());
    charge(0x5BC8, 12);
    cpu_set_task(rd32(CurrentTask + TASK_NEXT));
    charge(0x5BCA, 16);
    cpu_set_sp(rd32(CurrentTask + TASK_SP));
    switch_task();
    take_over();
}

/* bsr Yield, from at. */
static void yield_from(uint32_t at)
{
    charge(at, 20);
    cpu_push(at + 2);
    Yield();
    cpu_drop(4);
}

/* $5BAC, $5BB4, $5BBC: the head stands for the caller, so one pass runs every task once, up to its
   next Yield. */
static void run_task_list(uint32_t at, uint32_t head)
{
    charge(at, 8);
    cpu_set_task(head);
    Callers[(head - TaskListMain) / LIST_SIZE] = Current;
    yield_from(at + 4);
    charge(at + 6, 16);
}
void RunTaskListMain(void) { run_task_list(0x5BAC, TaskListMain); }
void RunTaskListVbl(void) { run_task_list(0x5BB4, TaskListVbl); }
void RunTaskListFrame(void) { run_task_list(0x5BBC, TaskListFrame); }

/* $5BFC: at least one Yield. */
void WaitTicks(int16_t ticks)
{
    uint32_t d0 = (uint32_t)(int32_t)ticks;
    charge(0x5BFC, 4);
    cpu_set_d0(d0);
    charge(0x5BFE, 20);
    d0 += rd32(FrameCount);
    cpu_set_d0(d0);
    charge(0x5C02, 12);
    cpu_push(d0);
    do {
        yield_from(0x5C04);
        charge(0x5C06, 16);
        d0 = rd32(FrameCount);
        cpu_set_d0(d0);
        charge(0x5C0A, 16);
        d0 -= rd32(cpu_sp());
        cpu_set_d0(d0);
        charge(0x5C0C, 8);
    } while (d0 & 0x80000000u);
    charge(0x5C0E, 8);
    cpu_drop(4);
    charge(0x5C10, 16);
}

/* $5BFA */
void WaitFrame(void)
{
    charge(0x5BFA, 4);
    cpu_set_d0(1);
    WaitTicks(1);
}

/* $5C12: n Yields, and 65536 for 0. */
void YieldN(uint16_t n)
{
    charge(0x5C12, 8);
    cpu_set_sp(cpu_sp() - 2);
    wr16(cpu_sp(), n);
    do {
        yield_from(0x5C14);
        charge(0x5C16, 12);
        wr16(cpu_sp(), --n);
        charge(0x5C18, n ? 12 : 8);
    } while (n);
    charge(0x5C1A, 8);
    cpu_drop(2);
    charge(0x5C1C, 16);
}

/* $5BD0. The original frees the block on the next task's stack, and FreeMem's rts goes on with
   that one. */
void TaskExit(void)
{
    uint32_t task = CurrentTask, next, prev;
    charge(0x5BD0, 4);
    cpu_set_d0(0);
    charge(0x5BD2, 12);
    cpu_set_d0(rd16(task + TASK_SIZE));
    charge(0x5BD6, 4);
    cpu_set_a0(task);
    charge(0x5BD8, 12);
    cpu_set_task(rd32(task + TASK_NEXT));
    charge(0x5BDA, 16);
    cpu_set_sp(rd32(CurrentTask + TASK_SP));
    task_ends(task); /* not before: an interrupt can still have used its stack */
    charge(0x5BDE, 24);
    cpu_push_a0_a4();
    charge(0x5BE2, 12);
    next = rd32(task + TASK_NEXT);
    cpu_set_a4(next);
    charge(0x5BE4, 16);
    prev = rd32(task + TASK_PREV);
    cpu_set_a0(prev);
    charge(0x5BE8, 12);
    wr32(prev + TASK_NEXT, next);
    charge(0x5BEA, 16);
    wr32(next + TASK_PREV, prev);
    charge(0x5BEE, 28);
    cpu_pull_a0_a4();
    charge(0x5BF2, 16);
    wr16(TaskCount, (uint16_t)(rd16(TaskCount) - 1));
    charge(0x5BF6, 12);
    Ended = task;
    Coroutines[Current].used = false;
    switch_task();
}

/* $5C2E */
static void task_list_init(uint32_t head)
{
    charge(0x5C2E, 84);
    wr32(head + TASK_NEXT, head);
    wr32(head + TASK_PREV, head);
    wr16(head + TASK_PRIO, 0);
    wr32(head + TASK_SP, head + TASK_PRIO);
}

/* $5C1E */
void TaskListsInit(void)
{
    if (ORIGINAL(0x5C1E))
        return;
    charge(0x5C1E, 28);
    task_list_init(TaskListMain);
    charge(0x5C24, 28);
    task_list_init(TaskListVbl);
    charge(0x5C2A, 8);
    task_list_init(TaskListFrame);
}

/* $5CAC: a list is in ascending order of priority, and a new task goes after those of the same.
   AllocMemWait never fails, so the way out for that, at $5D10, isn't here. */
static uint32_t spawn_task(uint32_t head, int16_t prio, uint16_t size, uint32_t entry)
{
    charge(0x5CAC, 68);
    uint32_t task = AllocMemWait(size), at = head;
    charge(0x5CB8, 60);
    charge(0x5CC0, -4 + 48);
    IntsOff();
    wr16(head + TASK_PRIO, 0x8000); /* the search stops here */
    do {
        charge(0x5CCE, 40);
        at = rd32(at + TASK_PREV);
    } while (prio < (int16_t)rd16(at + TASK_PRIO));
    charge(0x5CD8, -4 + 176);
    wr32(task + TASK_NEXT, rd32(at + TASK_NEXT));
    wr32(at + TASK_NEXT, task);
    wr32(task + TASK_PREV, at);
    wr32(rd32(task + TASK_NEXT) + TASK_PREV, task);
    wr16(task + TASK_PRIO, (uint16_t)prio);
    wr16(task + TASK_SIZE, size);
    wr32(task + TASK_PRIO - 4, entry); /* as if it had been called from there */
    wr32(task + TASK_SP, task + TASK_PRIO - 4);
    wr16(TaskCount, (uint16_t)(rd16(TaskCount) + 1));
    IntsOn(0x5D00);
    charge(0x5D0A, 28);
    return task;
}

/* $5C60, $5C84, $5CA8 */
uint32_t SpawnTaskMain(int16_t prio, uint16_t size, uint32_t entry)
{
    if (ORIGINAL(0x5C60, D0, (uint16_t)prio, D1, size, A0, entry))
        return cpu_reg(A0);
    charge(0x5C60, 20);
    return spawn_task(TaskListMain, prio, size, entry);
}
uint32_t SpawnTaskVbl(int16_t prio, uint16_t size, uint32_t entry)
{
    if (ORIGINAL(0x5C84, D0, (uint16_t)prio, D1, size, A0, entry))
        return cpu_reg(A0);
    charge(0x5C84, 20);
    return spawn_task(TaskListVbl, prio, size, entry);
}
uint32_t SpawnTaskFrame(int16_t prio, uint16_t size, uint32_t entry)
{
    if (ORIGINAL(0x5CA8, D0, (uint16_t)prio, D1, size, A0, entry))
        return cpu_reg(A0);
    charge(0x5CA8, 8);
    return spawn_task(TaskListFrame, prio, size, entry);
}

/* $5C66. The original tries again after a Yield when there's no memory, and AllocMemWait has always
   waited for that already. */
uint32_t SpawnTaskVblRetry(int16_t prio, uint16_t size, uint32_t entry)
{
    if (ORIGINAL(0x5C66, D0, (uint16_t)prio, D1, size, A0, entry))
        return cpu_reg(A0);
    charge(0x5C66, 28);
    charge(0x5C6C, 20);
    uint32_t task = SpawnTaskVbl(prio, size, entry);
    charge(0x5C6E, 12);
    charge(0x5C80, 24);
    return task;
}
