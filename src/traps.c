/* Between the original on Musashi and the translated game: how each routine gets its parameters
   from the registers, and C's way to the routines that are still the original's. Never shipped. */
#include "traps.h"

#include <stddef.h>

#include "game.h"
#include "m68k.h"

enum { D0, D1, D2, D3, D4, D5, D6, D7, A0, A1, A2, A3, A4, A5, A6, SR };
#define Z 4 /* in SR */

static uint32_t get(int r) { return m68k_get_reg(NULL, (m68k_register_t)(M68K_REG_D0 + r)); }
static void set(int r, uint32_t v) { m68k_set_reg((m68k_register_t)(M68K_REG_D0 + r), v); }

/* --- C, for the original --- */

static void wait_ticks(uint32_t *r) { WaitTicks((int16_t)r[D0]); }
static void yield_n(uint32_t *r) { YieldN((uint16_t)r[D0]); }

static void spawned(uint32_t *r, uint32_t task)
{
    r[A0] = r[A1] = task;
    r[A2] = task + TASK_PRIO - 4;
    r[SR] &= ~(uint32_t)Z;
}
static void spawn_task_main(uint32_t *r)
{
    spawned(r, SpawnTaskMain((int16_t)r[D0], (uint16_t)r[D1], r[A0]));
}
static void spawn_task_vbl(uint32_t *r)
{
    spawned(r, SpawnTaskVbl((int16_t)r[D0], (uint16_t)r[D1], r[A0]));
}
static void spawn_task_frame(uint32_t *r)
{
    spawned(r, SpawnTaskFrame((int16_t)r[D0], (uint16_t)r[D1], r[A0]));
}
static void hud_draw_score(uint32_t *r) { HudDrawScore(r[A4]); }
static void sprite_draw_32(uint32_t *r)
{
    SpriteDraw32((int16_t)r[D0], (int16_t)r[D4], (uint16_t)r[D7], r[A1], r[A2], r[A3], r[A4]);
    r[A3] = LeftA3, r[A4] = LeftA4;
}

const trap Traps[] = {
    {0x5BAC, 0x5BB4, TRAP_EXACT, RunTaskListMain, NULL},
    {0x5BB4, 0x5BBC, TRAP_EXACT, RunTaskListVbl, NULL},
    {0x5BBC, 0x5BC4, TRAP_EXACT, RunTaskListFrame, NULL},
    {0x5BC4, 0x5BD0, TRAP_EXACT, Yield, NULL},
    {0x5BD0, 0x5BFA, TRAP_EXACT, TaskExit, NULL},
    {0x5BFA, 0x5BFC, TRAP_EXACT, WaitFrame, NULL},
    {0x5BFC, 0x5C12, TRAP_EXACT, NULL, wait_ticks},
    {0x5C12, 0x5C1E, TRAP_EXACT, NULL, yield_n},
    {0x5C1E, 0x5C42, TRAP_ROUTINE, TaskListsInit, NULL},
    {0x5C60, 0x5C66, TRAP_ROUTINE, NULL, spawn_task_main},
    {0x5C84, 0x5C8A, TRAP_ROUTINE, NULL, spawn_task_vbl},
    {0x5CA8, 0x5D18, TRAP_ROUTINE, NULL, spawn_task_frame},
    {0x5914, 0x598C, TRAP_TASK, TaskLoading, NULL},
    {0xA50C, 0xA552, TRAP_TASK, TaskHurry, NULL},
    {0xBA28, 0xBA8A, TRAP_ROUTINE, NULL, hud_draw_score},
    {0xD08C, 0xD4A6, TRAP_ROUTINE, NULL, sprite_draw_32},
};
const int TrapCount = sizeof Traps / sizeof *Traps;

/* --- The original, for C --- */

uint32_t AllocMemWait(uint32_t size)
{
    set(D0, size);
    call_original(0x5A74);
    return get(A0);
}

void FreeMemOnNext(uint32_t addr, uint32_t size)
{
    uint32_t sp = cpu_sp();
    set(A0, addr);
    set(D0, size);
    jump_original(0x5ACC, sp + 4);
    cpu_set_sp(sp);
}

void TextNumber(uint32_t value, uint16_t digits)
{
    set(D0, value);
    set(D1, digits);
    call_original(0xD7D6);
}

void TextPrint(uint32_t text)
{
    set(A0, text);
    call_original(0xD7F0);
}

void ObjectWatch(uint32_t word)
{
    set(A0, word);
    call_original(0x5BA2);
}

bool ObjectExpired(void)
{
    call_original(0x5B7C);
    return (uint16_t)get(D0) != 0;
}

void ObjectAnim(uint32_t anim, uint16_t ticks)
{
    set(A0, anim);
    set(D0, ticks);
    call_original(0x606A);
}

bool ObjectStep(void)
{
    call_original(0x5F10);
    return (uint16_t)get(D0) != 0;
}

void ObjectExit(void) { call_original(0x5ECA); }
