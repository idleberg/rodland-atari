/* The release build's host, all of it in C. It does what the hybrid does on the port's own clock,
   and tests/test_release.c holds it to that.

   It keeps what the original's CPU would leave in memory: a new object can have the block of a task
   that's over, and some start with what was on its stack (ADR 0006). So there are its registers, as
   far as C sets them, and an interrupt pushes what it does on the 68000. */
#include <string.h>

#include "game.h"
#include "machine.h"
#include "scheduler.h"
#include "traps.h"

static uint32_t Regs[16]; /* D0-D7, A0-A6 and SR */
static uint32_t Sp, Pc;   /* and the other two */

/* What's in C at an address that the game keeps: a task, or an interrupt's handler. */
static const trap *at_address(uint32_t a)
{
    for (const trap *t = Traps; t < Traps + TrapCount; t++)
        if (t->addr == a && (t->kind == TRAP_TASK || t->kind == TRAP_INTERRUPT))
            return t;
    stop("there's no task and no handler at $%06X", (unsigned)a);
    return NULL;
}

/* A higher interrupt than this one comes at the first charge of its handler, if not later. */
static void take(uint32_t vector)
{
    uint32_t regs[16], sp = Sp, pc = Pc;
    memcpy(regs, Regs, sizeof regs);
    Sp -= 6;
    wr16(Sp, (uint16_t)Regs[SR]);
    wr32(Sp + 2, Pc);
    Regs[SR] = interrupt_sr(vector, Regs[SR]);
    interrupt_taken(vector);
    at_address(rd32(vector))->fn();
    memcpy(Regs, regs, sizeof regs);
    Sp = sp, Pc = pc;
}

/* All that come before the instruction at Pc. */
static void interrupts(void)
{
    uint32_t vector;
    count_lines();
    schedule();
    while ((vector = interrupt_due(Regs[SR]))) {
        take(vector);
        count_lines();
        schedule();
    }
}

void charge(uint32_t block, int cycles)
{
    Pc = block;
    interrupts();
    Clock += cycles;
    Machine.charged = cycles;
}

void cpu_mask(unsigned level) { Regs[SR] = (Regs[SR] & 0xF8FF) | level << 8; }
uint32_t cpu_sp(void) { return Sp; }
void cpu_set_sp(uint32_t sp) { Sp = sp; }
uint32_t cpu_task(void) { return Regs[A5]; }
void cpu_set_task(uint32_t task) { Regs[A5] = task; }
void cpu_set_d0(uint32_t v) { Regs[D0] = v; }
void cpu_set_a0(uint32_t v) { Regs[A0] = v; }
void cpu_set_a3(uint32_t v) { Regs[A3] = v; }
void cpu_set_a4(uint32_t v) { Regs[A4] = v; }
uint32_t cpu_reg(int r) { return Regs[r]; }

void cpu_push_a0_a4(void)
{
    cpu_push(Regs[A4]);
    cpu_push(Regs[A0]);
}

void cpu_pull_a0_a4(void)
{
    Regs[A0] = rd32(cpu_sp());
    Regs[A4] = rd32(cpu_sp() + 4);
    cpu_drop(8);
}

/* Nothing is left to the original here. */
bool original(const uint32_t *call, size_t n)
{
    (void)call, (void)n;
    return false;
}

void go_on(uint32_t at) { at_address(at)->fn(); }
void task_ends(uint32_t task) { (void)task; }
void FreeMemOnNext(uint32_t addr, uint32_t size) { FreeMem(addr, size); }

bool DiskIo(uint16_t sector, uint16_t count, uint16_t flags, uint32_t at)
{
    Regs[D1] = sector, Regs[D2] = count, Regs[D3] = flags;
    Regs[A0] = at;
    cpu_push(0); /* where the hybrid's returns to */
    Pc = DISK_IO;
    interrupts();
    load_start(sector, count, flags, at);
    do {
        uint32_t vector;
        count_lines();
        schedule();
        if (Clock < Load.end)
            load_select_drive(false);
        else
            Pc = load_finish(Regs);
        if ((vector = interrupt_due(Regs[SR])))
            take(vector);
        else
            Clock += WAIT_STEP;
    } while (Load.on);
    return false; /* it always finds the disk */
}

void stop(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    stop_reason(format, args);
    va_end(args);
    for (;;)
        sched_outside(NULL);
}

static void start(void) { go_on(ENTRY_POINT); }

void host_init(void)
{
    machine_init();
    memset(Regs, 0, sizeof Regs);
    Regs[A6] = Vars;
    Sp = MainStack + 0x100;
    Pc = ENTRY_POINT;
    Regs[SR] = 0x2700;
    sched_init(start);
}
