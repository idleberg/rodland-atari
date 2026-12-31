/* Between the original on Musashi and the translated game: how each routine gets its parameters
   from the registers, and C's way to the routines that are still the original's. Never shipped. */
#include "traps.h"

#include <stddef.h>

#include "game.h"
#include "hybrid.h"
#include "m68k.h"

#define Z 4 /* in SR */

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
static void alloc_mem_wait(uint32_t *r)
{
    r[A0] = r[D0] = AllocMemWait(r[D0]);
    r[SR] &= ~(uint32_t)Z;
}
static void free_mem(uint32_t *r) { FreeMem(r[A0], r[D0]); }
static void mem_add_region(uint32_t *r) { MemAddRegion(r[A0], r[D0]); }
static void keyboard_send(uint32_t *r) { KeyboardSend((uint8_t)r[D0]); }
static void spawn_task_vbl_retry(uint32_t *r)
{
    spawned(r, SpawnTaskVblRetry((int16_t)r[D0], (uint16_t)r[D1], r[A0]));
}
static void screen_init(uint32_t *r) { ScreenInit(r[A0], r[D0]); }
static void queue_init(uint32_t *r) { QueueInit(r[A0]); }
static void palette_set(uint32_t *r) { PaletteSet(r[A0]); }
static void color_tint(uint32_t *r) { r[D0] = ColorTint((uint16_t)r[D0]); }
static void color_scale(uint32_t *r) { r[D0] = ColorScale((uint16_t)r[D0]); }
/* After a wait, A3 and A4 have what the other tasks left in them (LeftA3). */
static void has_waited(uint32_t *r) { r[A3] = cpu_reg(A3), r[A4] = cpu_reg(A4); }
static void blit_queue_wait(uint32_t *r)
{
    BlitQueueWait();
    has_waited(r);
}
static void screen_clear(uint32_t *r)
{
    ScreenClear();
    has_waited(r);
}
static void title_screen(uint32_t *r)
{
    TitleScreen();
    has_waited(r);
}
static void channel_stop(uint32_t *r)
{
    ChannelStop(r[A1]);
    r[A4] = 0xFFFF8800; /* the sound chip, from $8800.w */
}
static void hud_draw_score(uint32_t *r) { HudDrawScore(r[A4]); }
static void sprite_draw_32(uint32_t *r)
{
    SpriteDraw32((int16_t)r[D0], (int16_t)r[D4], (uint16_t)r[D7], r[A1], r[A2], r[A3], r[A4]);
    r[A3] = LeftA3, r[A4] = LeftA4;
}

const trap Traps[] = {
    {0x4EB4, 0x4EFE, TRAP_TASK, MainInit, NULL},
    {0x4EFE, 0x4F04, TRAP_TASK, MainLoop, NULL},
    {0x4F04, 0x4FAE, TRAP_TASK, TaskGameFlow, NULL},
    {0x5718, 0x5746, TRAP_ROUTINE, NULL, title_screen},
    {0x59FA, 0x5A12, TRAP_ROUTINE, MemInit, NULL},
    {0x5A74, 0x5ACC, TRAP_ROUTINE, NULL, alloc_mem_wait},
    {0x5ACC, 0x5B24, TRAP_ROUTINE, NULL, free_mem},
    {0x5B5A, 0x5B70, TRAP_ROUTINE, NULL, mem_add_region},
    {0x5B70, 0x5B7C, TRAP_ROUTINE, FreeListsInit, NULL},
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
    {0x5C66, 0x5C84, TRAP_ROUTINE, NULL, spawn_task_vbl_retry},
    {0x5C84, 0x5C8A, TRAP_ROUTINE, NULL, spawn_task_vbl},
    {0x5CA8, 0x5D18, TRAP_ROUTINE, NULL, spawn_task_frame},
    {0x5914, 0x598C, TRAP_TASK, TaskLoading, NULL},
    {0x6906, 0x693E, TRAP_ROUTINE, TileMasksBuild, NULL},
    {0xA50C, 0xA552, TRAP_TASK, TaskHurry, NULL},
    {0xBA28, 0xBA8A, TRAP_ROUTINE, NULL, hud_draw_score},
    {0xBCAE, 0xBD4E, TRAP_ROUTINE, PlayersInit, NULL},
    {0xC45A, 0xC518, TRAP_INTERRUPT, KeyboardInt, NULL},
    {0xC528, 0xC55A, TRAP_ROUTINE, KeyboardInit, NULL},
    {0xC55A, 0xC56A, TRAP_ROUTINE, NULL, keyboard_send},
    {0xC56A, 0xC5B8, TRAP_ROUTINE, ReadJoysticks, NULL},
    {0xC648, 0xC676, TRAP_ROUTINE, CopperInit, NULL},
    {0xC676, 0xC6A2, TRAP_ROUTINE, NULL, screen_init},
    {0xC6CA, 0xC6FC, TRAP_ROUTINE, NULL, palette_set},
    {0xC704, 0xC736, TRAP_ROUTINE, NULL, screen_clear},
    {0xC796, 0xC7A2, TRAP_ROUTINE, NULL, color_tint},
    {0xC7A2, 0xC7CA, TRAP_ROUTINE, NULL, color_scale},
    {0xC7FC, 0xC818, TRAP_ROUTINE, NULL, blit_queue_wait},
    {0xC820, 0xC8C2, TRAP_INTERRUPT, VblHandler, NULL},
    {0xC8C2, 0xC8D4, TRAP_ROUTINE, InstallVblHandler, NULL},
    {0xC8D4, 0xC940, TRAP_ROUTINE, VblKeyCommands, NULL},
    {0xD08C, 0xD4A6, TRAP_ROUTINE, NULL, sprite_draw_32},
    {0xD7A8, 0xD7B4, TRAP_ROUTINE, NULL, queue_init},
    {0xD830, 0xD842, TRAP_ROUTINE, TextInit, NULL},
    {0xD972, 0xD986, TRAP_ROUTINE, TextToLists, NULL},
    {0xEDBC, 0xEDF6, TRAP_ROUTINE, VblPalette, NULL},
    {0xEF80, 0xEFDE, TRAP_ROUTINE, AudioInit, NULL},
    {0xEFDE, 0xEFF2, TRAP_ROUTINE, NULL, channel_stop},
    {0xF4DA, 0xF4EA, TRAP_ROUTINE, DiskInit, NULL},
};
const int TrapCount = sizeof Traps / sizeof *Traps;

/* --- The original, for C --- */

void FreeMemOnNext(uint32_t addr, uint32_t size)
{
    if (LeftOut != 0x5ACC) {
        leave_garbage();
        FreeMem(addr, size);
        return;
    }
    uint32_t sp = cpu_sp();
    set(A0, addr);
    set(D0, size);
    jump_original(0x5ACC, sp + 4);
    cpu_set_sp(sp);
}

void VblKeyEnd(uint32_t at, uint16_t key)
{
    set(D0, key);
    call_original(at);
}

void BlitQueueAdd(uint16_t size, uint16_t skip, uint16_t at)
{
    set(D7, size);
    set(D6, skip);
    set(D0, at);
    call_original(0xC7CA);
}

void FadeIn(void) { call_original(0xC782); }

void BankRef(uint16_t bank)
{
    set(D0, bank);
    call_original(0xBF38);
}

void BankFreeUnused(void) { call_original(0xBF76); }
void BankLoadPending(void) { call_original(0xBFBC); }
void HiScoreInit(void) { call_original(0xDA6C); }
void Attract(void) { call_original(0x4FAE); }
void PlayGame(void) { call_original(0x508A); }
void GameOver(void) { call_original(0xDBEE); }

void PrintString(uint32_t text)
{
    set(A0, text);
    call_original(0xD9FC);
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
    return (uint16_t)cpu_reg(D0) != 0;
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
    return (uint16_t)cpu_reg(D0) != 0;
}

void ObjectExit(void) { call_original(0x5ECA); }
