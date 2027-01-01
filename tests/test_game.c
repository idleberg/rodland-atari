/* The translated game against the original, routine by routine (ADR 0005): the same small program
   calls each from the same memory, first with the C and then on Musashi. The two have to leave the
   same memory, but for the stacks, and take the same time.
   Exits with 77 without RODLAND_DISK. */
#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "disk.h"
#include "game.h"
#include "hybrid.h"
#include "m68k.h"
#include "machine.h"
#include "traps.h"

#define PROGRAM 0x60000
#define STACK 0x70000
#define HEAP 0x20000
#define HEAP_SIZE 0x10000
#define PICTURE 0x40000

static uint8_t Image[RAM_SIZE], Before[RAM_SIZE], C[RAM_SIZE];
static uint32_t Code; /* where the program goes on */

/* What the program was like each time that it wrote to the sound chip. */
typedef struct {
    int64_t clock;
    uint32_t sum; /* of what it wrote, the game's variables and the heap */
} checkpoint;
#define MAX_CHECKPOINTS 10000
static checkpoint Seen[2][MAX_CHECKPOINTS];
static int Run, Count;
static long LastFrame = 2; /* its VBL ends the program */
static uint32_t Entry = PROGRAM;
static uint8_t Bytes[64]; /* what the keyboard controller sends, one at each checkpoint */

/* A task's stack isn't compared, and neither is where it is on that. But with Exact, it's only the
   dead part that isn't, and free memory with what ended tasks left there. */
static bool Exact;
static void clear_stack(uint32_t task) { memset(ram + task + TASK_SP, 0, TASK_PRIO - TASK_SP); }
static void clear_stacks(uint8_t *memory)
{
    /* what TimerBInt, KeyboardInt and a VBL in a tick have interrupted, as in the parity mask */
    memset(memory + 0x13842, 0, 24);
    memset(memory + KeyboardRegSave, 0, 16);
    memset(memory + VblRegSaveNested, 0, 52);
    if (Entry != PROGRAM) {
        memset(memory + VblRegSave, 0, 52);
        memset(memory + MainStack, 0, 0x100);
    }
    if (!Exact) { /* and its A7, which is higher in C: the heads of the lists keep that */
        memset(memory + TaskListVbl + TASK_SP, 0, 4);
        memset(memory + TaskListFrame + TASK_SP, 0, 4);
    }
    for (uint32_t list = TaskListMain; list <= TaskListFrame; list += TaskListVbl - TaskListMain)
        for (uint32_t t = rd32(list); t && t != list; t = rd32(t)) {
            uint32_t from = Exact ? TASK_STACK : TASK_SP,
                     to = Exact ? rd32(t + TASK_SP) - t : TASK_PRIO;
            memset(memory + t + from, 0, to - from);
        }
    for (uint32_t f = rd32(FreeList); Exact && f; f = rd32(f))
        memset(memory + f + 8, 0, rd32(f + 4) - 8);
}

static void check(unsigned r, uint8_t v)
{
    static uint8_t copy[RAM_SIZE]; /* a task can be past HEAP, in BIG_HEAP */
    uint32_t sum = r << 8 | v;
    memcpy(copy, ram, sizeof copy);
    clear_stacks(copy);
    for (uint32_t a = Vars; a < HEAP + HEAP_SIZE; a++)
        sum = (sum << 1 | sum >> 31) ^ copy[a];
    assert(Count < MAX_CHECKPOINTS);
    if (Count < (int)sizeof Bytes)
        Key = Bytes[Count];
    Seen[Run][Count++] = (checkpoint){Clock, sum};
}

static uint32_t Seed;
static uint32_t rnd(uint32_t n)
{
    Seed = Seed * 1664525 + 1013904223;
    return (Seed >> 8) % n;
}

/* --- The program --- */

static void op(uint16_t w)
{
    wr16(Code, w);
    Code += 2;
}
static void op_long(uint16_t w, uint32_t v)
{
    op(w);
    op((uint16_t)(v >> 16));
    op((uint16_t)v);
}
static void set_d(int r, uint32_t v) { op_long((uint16_t)(0x203C | r << 9), v); } /* move.l #v,Dr */
static void set_a(int r, uint32_t v) { op_long((uint16_t)(0x207C | r << 9), v); }
static void call(uint32_t a) { op_long(0x4EB9, a); } /* jsr a */
static void store_d(uint32_t regs, uint32_t at)      /* movem.l regs,at: bit 0 is D0 */
{
    op_long(0x48F9, regs << 16 | at >> 16);
    op((uint16_t)at);
}
static void store_a(uint32_t regs, uint32_t at) { store_d(regs << 8, at); } /* and here A0 */
static void checkpoint_here(void) { op_long(0x4239, 0xFF8802); }            /* clr.b $FF8802 */
static void interrupts(uint16_t sr) { op(0x46FC), op(sr); }                 /* move #sr,SR */

/* Memory for the program, as MemInit has it for the game. */
static void add_heap(uint32_t start, uint32_t size)
{
    call(0x5B70); /* FreeListsInit */
    set_a(0, start);
    set_d(0, size);
    call(0x5B5A); /* MemAddRegion */
}

/* From the game's memory, with interrupts on. The first VBL comes at once, and the next one only
   after 121,000 cycles. */
static void begin(void)
{
    memcpy(ram, Image, sizeof ram);
    wr32(0x70, 0x1000);
    wr16(0x1000, 0x4E73); /* rte */
    Code = PROGRAM;
    set_a(7, STACK);
    interrupts(0x2300);
}

static void run(uint32_t left_out)
{
    char err[200];
    LeftOut = left_out;
    Count = 0;
    PsgHook = check;
    TaskExitHook = Exact ? NULL : clear_stack;
    host_init();
    m68k_set_reg(M68K_REG_PC, Entry);
    if (!host_run(LastFrame, err, sizeof err)) {
        puts(err);
        abort();
    }
}

static void end_program(void)
{
    checkpoint_here();
    interrupts(0x2300);
    op(0x60FE);                                                      /* bra to itself */
    assert(Code < PROGRAM || Code > STACK || Code <= STACK - 0x400); /* or it runs into its stack */
    memcpy(Before, ram, sizeof ram);
}

/* What C leaves: the state at its end is in C, CIo and CPsg, and its checkpoints are Seen[0]. */
static uint8_t CIo[IO_SIZE], CPsg[16];
static int CCount;

/* Runs the program that's in Before in C. */
static void run_in_c(void)
{
    memcpy(ram, Before, sizeof ram);
    Run = 0;
    run(0);
    CCount = Count;
    clear_stacks(ram);
    memcpy(C, ram, sizeof ram);
    memset(C + STACK - 0x400, 0, 0x400);
    memcpy(CIo, Io, sizeof CIo);
    memcpy(CPsg, Psg, sizeof CPsg);
}

/* Runs it again with the routine, which may be EVERYTHING, left to the original. */
static void compare_with_c(const char *name, uint32_t routine)
{
    bool translated = routine == EVERYTHING;
    for (int i = 0; i < TrapCount; i++)
        translated |= Traps[i].addr == routine;
    if (!translated) {
        printf("%s isn't in C\n", name);
        abort();
    }
    memcpy(ram, Before, sizeof ram);
    Run = 1;
    run(routine);
    clear_stacks(ram);
    for (int i = 0; i < CCount || i < Count; i++)
        if (CCount != Count || Seen[0][i].clock != Seen[1][i].clock ||
            Seen[0][i].sum != Seen[1][i].sum) {
            printf("%s: checkpoint %d of %d and %d: C %lld %08X, the original %lld %08X\n", name, i,
                   CCount, Count, (long long)Seen[0][i].clock, (unsigned)Seen[0][i].sum,
                   (long long)Seen[1][i].clock, (unsigned)Seen[1][i].sum);
            for (uint32_t a = 0; a < RAM_SIZE; a++)
                if (C[a] != ram[a] && (a < STACK - 0x400 || a >= STACK)) {
                    printf("$%06X: C $%02X, the original $%02X\n", (unsigned)a, C[a], ram[a]);
                    break;
                }
            abort();
        }
    memset(ram + STACK - 0x400, 0, 0x400);
    assert(memcmp(C, ram, sizeof ram) == 0);
    assert(memcmp(CIo, Io, sizeof CIo) == 0 && memcmp(CPsg, Psg, sizeof CPsg) == 0);
}

static void compare(const char *name, uint32_t routine)
{
    end_program();
    run_in_c();
    compare_with_c(name, routine);
}

/* With each routine left to the original, and then with everything. So C also calls each of them.
 */
static void compare_each(const char *names, const uint32_t *routines)
{
    end_program();
    run_in_c();
    for (; *routines; routines++)
        compare_with_c(names, *routines);
    compare_with_c(names, EVERYTHING);
}

/* --- The routines --- */

/* The picture is a random one, with room for what's drawn outside. least is how few rows the
   original can take: SpriteDraw16 would draw 65,535 for -1. */
static void compare_sprites(const char *name, uint32_t routine, uint32_t least)
{
    for (uint32_t a = PICTURE; a < PICTURE + 0x10000; a += 2)
        wr16(a, (uint16_t)rnd(0x10000));
    memcpy(Image + PICTURE, ram + PICTURE, 0x10000);
    for (int i = 0; i < 3000; i++) {
        uint32_t x = rnd(500) - 100;
        begin();
        wr8(HudOn, rnd(2) ? 0xFF : 0);
        wr16(SpriteLeft, (uint16_t)(rnd(3) * 0x10));
        wr16(SpriteMaskLast, rnd(2) ? 0xFFFF : 0); /* SpriteDrawWide doesn't always set it */
        wr32(HEAP, PICTURE + 0x2000);
        wr32(HEAP + 4, HEAP + 0x100);
        set_d(0, x);
        set_d(3, 3 + rnd(5));
        set_d(4, rnd(17));
        set_d(7, least + rnd(34)); /* what a frame has time for */
        set_a(1, HEAP);
        set_a(2, PICTURE + 0xE000 + 4 * rnd(100));
        set_a(3, PICTURE + 0xF000 + 4 * rnd(100));
        set_a(4, 160 * rnd(150) + 8 * rnd(20) - 160);
        call(routine);
        op_long(0x23CC, HEAP + 8); /* move.l A4,HEAP+8, and A3 */
        op_long(0x23CB, HEAP + 12);
        compare(name, routine);
        assert(Count == 1);
    }
}
static void test_SpriteDraw32(void) { compare_sprites("SpriteDraw32", 0xD08C, (uint32_t)-1); }
static void test_SpriteDraw16(void) { compare_sprites("SpriteDraw16", 0xD4A6, 0); }
static void test_SpriteDrawWide(void) { compare_sprites("SpriteDrawWide", 0xCE98, (uint32_t)-1); }

#define TASKS 0x1E000
#define RESULTS 0x1F000

/* Blocks of all sizes, in and out in any order, and some of them cleared. */
static void test_memory(void)
{
    static const uint32_t routines[] = {0x5A56, 0x5A74, 0x5ACC, 0x5B24, 0x5B5A, 0x5B70, 0};
    LastFrame = 8;
    for (int i = 0; i < 100; i++) {
        uint32_t sizes[16] = {0};
        begin();
        for (uint32_t a = HEAP; a < HEAP + HEAP_SIZE; a += 2)
            wr16(a, (uint16_t)rnd(0x10000));
        wr16(IntsOffNest, (uint16_t)rnd(2));
        uint32_t start = HEAP + rnd(16);
        add_heap(start, HEAP_SIZE - rnd(16));
        for (int turn = 0; turn < 60; turn++) {
            uint32_t n = rnd(16), at = RESULTS + 4 * n;
            if (sizes[n]) {
                op_long(0x2079, at); /* movea.l at,A0 */
                set_d(0, sizes[n]);
                call(0x5ACC); /* FreeMem */
                sizes[n] = 0;
            } else {
                sizes[n] = 1 + rnd(rnd(4) ? 200 : 3000);
                set_d(0, sizes[n]);
                call(rnd(2) ? 0x5A74 : 0x5A56); /* AllocMemWait, AllocMemClear */
                op(0x57C1);                     /* seq D1, for who looks at the flags */
                op_long(0x23C8, at);            /* move.l A0,at */
                op_long(0x13C1, RESULTS + 64 + n);
            }
            call(0x5B24);                    /* MemLargest */
            op_long(0x23C1, RESULTS + 0x80); /* move.l D1,RESULTS+$80 */
            if (turn % 10 == 9)
                checkpoint_here();
        }
        set_a(0, 0);
        set_d(0, 100);
        call(0x5ACC); /* these two do nothing */
        set_a(0, HEAP);
        set_d(0, 0);
        call(0x5ACC);
        compare_each("memory", routines);
        assert(Count == 7);
    }
    LastFrame = 2;
    begin();
    call(0x59FA);
    compare("MemInit", 0x59FA);
}

/* Without enough memory, AllocMemWait tries again until an interrupt has freed some. Meanwhile the
   border is red. */
static void test_memory_runs_out(void)
{
    static const uint32_t routines[] = {0x5A74, 0x5ACC, 0};
    begin();
    Code = 0x1000;          /* the VBL handler */
    op(0x48E7), op(0xFFFE); /* movem.l D0-A6,-(A7) */
    set_a(0, HEAP + 0x1000);
    set_d(0, 0x2000);
    call(0x5ACC);
    op(0x4CDF), op(0x7FFF); /* movem.l (A7)+,D0-A6 */
    op(0x4E73);
    Code = PROGRAM + 6;
    interrupts(0x2700); /* so it comes once AllocMem is through */
    call(0x5B70);
    set_a(0, HEAP);
    set_d(0, 0x1000);
    wr16(IntsOffNest, 1);
    call(0x5B5A);
    op_long(0x4279, IntsOffNest); /* clr.w IntsOffNest */
    set_d(0, 0x1800);
    call(0x5A74);
    op_long(0x23C8, RESULTS);
    compare_each("AllocMemWait without memory", routines);
    assert(rd32(RESULTS) == HEAP && Io[IO_PALETTE] == 0x0F);
}

static void spin(uint32_t turns) /* of 12 cycles */
{
    op_long(0x3E3C, turns << 16 | 0x51CF); /* move.w #turns,D7; dbra D7 to itself */
    op(0xFFFE);
}
static void set_byte(uint32_t a, uint32_t v) /* move.b #v,a, and .w, .l: */
{
    op(0x13FC);
    op_long((uint16_t)v, a);
}
static void set_word(uint32_t a, uint32_t v)
{
    op(0x33FC);
    op_long((uint16_t)v, a);
}
static void set_long(uint32_t a, uint32_t v)
{
    set_word(a, v >> 16);
    set_word(a + 2, v);
}
static uint32_t one_of(const uint32_t *values, size_t n) { return values[rnd((uint32_t)n)]; }
#define ONE_OF(...)                                                                                \
    one_of((const uint32_t[]){__VA_ARGS__}, sizeof (uint32_t[]){__VA_ARGS__} / sizeof(uint32_t))

/* A table for PaletteSplits: how many colours change after how many lines, twice, and then 0. */
#define SPLITS 0x34000
static void write_splits(void)
{
    uint32_t a = SPLITS;
    for (int i = 0; i < 2; i++) {
        uint32_t colours = 1 + rnd(4);
        wr16(a, (uint16_t)colours), wr16(a + 2, (uint16_t)(1 + rnd(60))), a += 4;
        for (; colours; colours--, a += 4)
            wr16(a, (uint16_t)(0x8240 + 2 * rnd(16))), wr16(a + 2, (uint16_t)rnd(0x1000));
    }
    wr16(a, 0);
}

/* The handlers, as InstallVblHandler sets them up. The keyboard controller sends keys, joysticks,
   and bytes that the game never gets from it. VBLs come while the last one's ticks still run. */
static void test_the_interrupts(void)
{
    static const uint32_t routines[] = {0xC45A, 0xC528, 0xC55A, 0xC56A, 0xC820, 0xC8C2,
                                        0xC8D4, 0xEDA8, 0xEDB6, 0xEDBC, 0xEDF6, 0};
    LastFrame = 20;
    for (int i = 0; i < 60; i++) {
        uint32_t tasks[2];
        begin();
        write_splits();
        for (size_t b = 0; b < sizeof Bytes; b++)
            Bytes[b] =
                (uint8_t)(rnd(3) ? rnd(256) : ONE_OF(1, 0x19, 0x32, 0x39, 0x53, 0x62, 0xF8, 0xFD));
        Joystick[0] = (uint8_t)rnd(256), Joystick[1] = (uint8_t)rnd(256);
        Code = TASKS;
        for (int t = 0; t < 2; t++) {
            tasks[t] = Code;
            op_long(0x52B9, RESULTS + 4 * (uint32_t)t);     /* addq.l #1,RESULTS */
            op_long(0x23CE, RESULTS + 8 + 4 * (uint32_t)t); /* move.l A6,RESULTS+8 */
            spin(t ? rnd(200) : rnd(3) ? rnd(3000) : rnd(20000));
            call(0x5BC4);
            op((uint16_t)(0x6000 | ((tasks[t] - Code - 2) & 0xFF))); /* bra */
        }
        Code = PROGRAM + 10; /* after begin's */
        wr16(IntsOffNest, 1);
        interrupts(0x2700);
        add_heap(HEAP, HEAP_SIZE);
        call(0x5C1E); /* TaskListsInit */
        for (int t = 0; t < 2; t++) {
            set_a(0, tasks[t]);
            set_d(0, 0);
            set_d(1, 0x116);
            call(t ? 0x5CA8 : 0x5C84); /* SpawnTaskFrame, SpawnTaskVbl */
        }
        set_word(IntsOffNest, 0);
        set_word(FramesPerPicture, rnd(3));
        set_d(0, 0);
        call(0xC8C2);
        for (int b = 0; b < 3; b++) /* the third one has to wait */
            call(0xC55A);           /* KeyboardSend */
        for (int turn = 0; turn < 30; turn++) {
            for (uint32_t a = KeyMatrix; a < KeyMatrix + 16; a += 2)
                set_word(a, rnd(0x10000));
            set_word(LastKeyCode,
                     rnd(3) ? ONE_OF(0, 1, 0x19, 0x19, 0x32, 0x39, 0x53, 0x62) : rnd(256));
            set_byte(Paused, rnd(2) ? 0 : 0xFF);
            set_byte(HudOn, rnd(3) ? 0xFF : 0);
            set_byte(DemoMode, rnd(2) ? 0xFF : 0);
            set_byte(CheatOn, rnd(2) ? 0xFF : 0);
            set_byte(CheatHelps, rnd(2) ? 5 : rnd(7));
            set_byte(Player1 + P_RECORDING, rnd(3) ? 0 : 0xFF);
            set_byte(Player2 + P_RECORDING, rnd(3) ? 0 : 0xFF);
            set_a(6, Vars), set_a(0, SPLITS);
            call(rnd(2) ? 0xEDA8 : 0xEDB6); /* PaletteSplitsSet, PaletteSplitsClear */
            set_long(PaletteNext + 4 * rnd(8), rnd(0x1000000));
            /* the MIDI port has a byte, or something that KeyboardInt takes for one more */
            set_byte(IO_START + ACIA_MIDI_CTRL, rnd(3) ? 0 : ONE_OF(0x80, 0x20, 0xA0));
            op_long(0x4CF9, 0x5FFF0000 | RESULTS >> 16); /* movem.l RESULTS+$100,D0-A4/A6 */
            op((uint16_t)(RESULTS + 0x100));
            spin(rnd(6000));
            op_long(0x48F9, 0x5FFF0000 | RESULTS >> 16); /* and into RESULTS+$200 */
            op((uint16_t)(RESULTS + 0x200));
            checkpoint_here();
        }
        for (uint32_t r = 0; r < 14; r++)
            wr32(RESULTS + 0x100 + 4 * r, 0x11111111 * r); /* A6 isn't Vars in Unpack either */
        if (i < 20)
            compare_each("the interrupts", routines);
        else
            compare("the interrupts", EVERYTHING);
    }
    LastFrame = 2;
    memset(Bytes, 0, sizeof Bytes);
}

/* The colours of a palette, for any fade. */
static void test_PaletteSet(void)
{
    static const uint32_t routines[] = {0xC6CA, 0xC796, 0xC7A2, 0};
    begin();
    for (int i = 0; i < 100; i++) {
        uint32_t palette = HEAP + 32 * (uint32_t)i;
        for (uint32_t c = 0; c < 32; c += 2)
            wr16(palette + c, (uint16_t)rnd(0x1000));
        set_word(FadeTint, rnd(3) ? rnd(0x101) : 0);
        set_word(FadeDark, rnd(3) ? rnd(0x101) : 0);
        set_a(0, palette);
        call(0xC6CA);
        checkpoint_here();
    }
    compare_each("PaletteSet", routines);
}

/* The three screens, and what waits until all of the blits in their queues are done: a task here
   empties them after a while. */
static void test_the_screens(void)
{
    static const uint32_t routines[] = {0x5A74, 0xC676, 0xC6FC, 0xC704, 0xC7FC, 0xD7A8, 0xF4DA, 0};
    for (int i = 0; i < 10; i++) {
        begin();
        Code = TASKS;
        for (uint32_t n = rnd(3); n; n--) {
            set_d(7, 0x3214), set_d(6, 0), set_d(0, rnd(0x7D00));
            call(0xC7CA); /* BlitQueueAdd */
        }
        call(ONE_OF(0xC6FC, 0xC704, 0xC7FC)); /* ScreenFill, ScreenClear, BlitQueueWait */
        op_long(0x52B9, RESULTS);             /* addq.l #1,RESULTS */
        op_long(0x23CB, RESULTS + 4);         /* move.l A3,RESULTS+4, and A4: from the other task */
        op_long(0x23CC, RESULTS + 8);
        call(0xC704);
        op_long(0x4EF9, 0x5BD0); /* jmp TaskExit */
        uint32_t other = Code;
        for (int n = 0; n < 6; n++) {
            set_d(0, 1 + rnd(3));
            call(0x5C12); /* YieldN */
            set_a(0, n & 1 ? CopperListA : CopperListB);
            call(0xD7A8); /* QueueInit */
            set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
        }
        op_long(0x4EF9, 0x5BD0);
        Code = PROGRAM + 10; /* after begin's */
        wr16(IntsOffNest, 1);
        interrupts(0x2700);
        add_heap(0x30000, 0x2C000);
        call(0x5C1E); /* TaskListsInit */
        call(0xF4DA); /* DiskInit */
        call(0xC648); /* CopperInit */
        for (int t = 0; t < 2; t++) {
            set_a(0, t ? other : TASKS);
            set_d(0, 0);
            set_d(1, 0x116);
            call(0x5C60); /* SpawnTaskMain */
        }
        for (int turn = 0; turn < 30; turn++) {
            call(0x5BAC); /* RunTaskListMain */
            checkpoint_here();
        }
        LastFrame = 20;
        compare_each("the screens", routines);
        compare_with_c("CopperInit", 0xC648);
        LastFrame = 2;
        assert(rd32(RESULTS) == 1 && rd16(TaskCount) == 0);
    }
}

/* The three screens, and one more to copy from, with random pictures. */
static void set_screens(void)
{
    for (uint32_t a = PICTURE; a < PROGRAM; a += 2)
        wr16(a, (uint16_t)rnd(0x10000));
    wr32(CopperListA, PICTURE);
    wr32(CopperListB, PICTURE + 0x8000);
    wr32(Screen, PICTURE + 0x10000);
    for (uint32_t list = CopperListA; list <= Screen; list += CopperListB - CopperListA) {
        wr32(list + 4, list + 0x10); /* where its queue ends */
        wr16(list + 0x10, 0);
    }
    wr32(CopperListOther, CopperListA);
    wr32(CopperList, CopperListB);
    wr32(BlitSource, Screen);
    wr32(BlitSource2, PICTURE + 0x18000); /* what the queue of Screen itself is copied from */
    wr32(PICTURE + 0x18000, PICTURE + 0x1000);
}

/* Goes on after begin with memory and the lists of tasks, and spawns those that are given. */
static void begin_tasks(void)
{
    Code = PROGRAM + 10;
    wr16(IntsOffNest, 1);
    interrupts(0x2700);
    add_heap(HEAP, HEAP_SIZE);
    call(0x5C1E); /* TaskListsInit */
}
static void spawn(uint32_t in, int prio, uint32_t entry)
{
    set_a(0, entry);
    set_d(0, (uint32_t)prio);
    set_d(1, 0x11A);
    call(in);
}

/* Blits of all sizes, and after TaskRender some tasks that keep what it leaves in A3 and A4, and
   have a new priority each time, for TaskListSort. In check's sum, 4 of them would cancel out. */
static void test_the_render_tasks(void)
{
    static const uint32_t routines[] = {0x551E, 0x5556, 0x5D18, 0xC7CA, 0xD752, 0xD780, 0xE652, 0};
    for (int i = 0; i < 10; i++) {
        uint32_t tasks[3];
        begin();
        set_screens();
        Code = TASKS;
        for (uint32_t t = 0; t < 3; t++) {
            uint32_t kept = RESULTS + 16 * t;
            tasks[t] = Code;
            op_long(0x23CB, kept); /* move.l A3,kept, and A4 */
            op_long(0x23CC, kept + 4);
            op_long(0x3B79, kept + 8); /* move.w kept+8,TASK_PRIO(A5) */
            op(TASK_PRIO);
            call(0x5BFA);                                            /* WaitFrame */
            op((uint16_t)(0x6000 | ((tasks[t] - Code - 2) & 0xFF))); /* bra */
        }
        begin_tasks();
        spawn(0x5C84, -0x7FFF, 0x551E); /* SpawnTaskVbl: TaskRender, TaskCopperSwap */
        spawn(0x5C84, 0x7FFF, 0x5556);
        for (int t = 0; t < 3; t++)
            spawn(0x5C84, t, tasks[t]);
        set_word(ColorCycleCount, i % 3 ? rnd(8) : 0xFFFF);
        for (int turn = 0; turn < 30; turn++) {
            for (uint32_t n = rnd(4); n; n--) {
                uint32_t words = rnd(3) ? rnd(6) : rnd(32), rows = rnd(3) ? rnd(12) : 0;
                set_d(7, rows << 6 | words);
                set_d(6, rnd(3) ? 160 - 8 * words : rnd(401) - 200);
                set_d(0, 0x1800 + 2 * rnd(0x2000));
                set_a(0, Screen);
                call(rnd(3) ? 0xC7CA : 0xC7EA); /* BlitQueueAdd, or into the queue of Screen */
            }
            for (uint32_t t = 0; t < 3; t++)
                set_word(RESULTS + 16 * t + 8, rnd(4) ? rnd(6) - 3 : rnd(0x10000));
            set_byte(FrameSkip, rnd(3) ? 0 : 0xFF);
            set_byte(RenderInGame, rnd(2) ? 0xFF : 0);
            op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
            set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
            call(0x5BB4); /* RunTaskListVbl */
            checkpoint_here();
        }
        compare_each("the render tasks", routines);
    }
}

/* A VBL that empties the queues, at each instruction of a turn of BlitQueueWait. Between the
   compare and its branch, the task still waits for one more turn. */
static void test_a_VBL_in_BlitQueueWait(void)
{
    LastFrame = 3;
    for (uint32_t i = 0; i < 160; i++) {
        begin();
        Code = 0x1000; /* the handler */
        set_long(CopperListA + 4, CopperListA + 0x10);
        set_long(CopperListB + 4, CopperListB + 0x10);
        op(0x4E73); /* rte */
        Code = TASKS;
        call(0xC7FC);
        op_long(0x2039, RESULTS); /* move.l RESULTS,D0: the turn */
        op_long(0x23C0, RESULTS + 4);
        uint32_t loop = Code;
        call(0x5BC4);
        op((uint16_t)(0x6000 | ((loop - Code - 2) & 0xFF))); /* bra */
        Code = PROGRAM + 10;                                 /* after begin's */
        add_heap(HEAP, HEAP_SIZE);
        call(0x5C1E); /* TaskListsInit */
        set_word(RESULTS + 8, 800);
        uint32_t list = i & 1 ? CopperListA : CopperListB;
        set_long(list + 4, list + 0x16); /* where its queue ends: one blit */
        set_a(0, TASKS);
        set_d(0, 0);
        set_d(1, 0x116);
        call(0x5C60); /* SpawnTaskMain */
        for (uint32_t n = 0; n < i / 2; n++)
            op(0x4E71); /* nop */
        loop = Code;
        call(0x5BAC);                                        /* RunTaskListMain */
        op_long(0x52B9, RESULTS);                            /* addq.l #1,RESULTS */
        op_long(0x5379, RESULTS + 8);                        /* subq.w #1,RESULTS+8 */
        op((uint16_t)(0x6600 | ((loop - Code - 2) & 0xFF))); /* bne */
        op(0x60FE); /* the clock isn't compared: the VBL can come between two instructions that
                       share a cycle */
        memcpy(Before, ram, sizeof ram);
        run_in_c();
        compare_with_c("a VBL in BlitQueueWait", 0xC7FC);
        compare_with_c("a VBL in BlitQueueWait", EVERYTHING);
        assert(rd32(RESULTS + 4) > 100 && rd32(RESULTS) == 800);
    }
    LastFrame = 2;
}

/* A main task prints at random places and at all speeds, with the letters that set the place in its
   texts. Fire or AttractAbort cuts some of them short. TextPrint has the HUD's letters. */
#define TEXTS 0x36000
static void test_the_text(void)
{
    static const uint32_t routines[] = {0xC760, 0xC77A, 0xC782, 0xD7D6, 0xD7F0, 0xD8DC, 0xD8EC,
                                        0xD986, 0xD998, 0xD9F0, 0xD9FC, 0xDA1E, 0xDA20, 0};
    for (int i = 0; i < 10; i++) {
        begin();
        set_screens();
        Code = TASKS;
        for (uint32_t n = 0; n < 8; n++) {
            call(rnd(2) ? 0xD972 : 0xD986); /* TextToLists, TextToScreen */
            uint32_t text = TEXTS + 0x40 * n, length = rnd(24);
            for (uint32_t c = 0; c < length; c++)
                wr8(text + c, (uint8_t)(rnd(4) ? 0x20 + rnd(0x60) : 0x80 + rnd(0x80)));
            wr8(text + length, 0);
            set_byte(FontAlt, rnd(2) ? 0xFF : 0);
            set_word(PrintDelay, rnd(3));
            set_long(PrintColours, PICTURE + 2 * rnd(0x1000));
            set_byte(PrintFireCuts, rnd(2) ? 0xFF : 0);
            set_byte(AttractAbort, rnd(6) ? 0 : 0xFF);
            set_a(0, text);
            call(0xD9FC);             /* PrintString */
            op_long(0x23CB, RESULTS); /* move.l A3,RESULTS, and A4 */
            op_long(0x23CC, RESULTS + 4);
            set_d(0, 0x20 + rnd(0x60));
            call(rnd(2) ? 0xDA20 : 0xDA1E); /* PrintChar, PrintSpace */
            set_d(0, rnd(rnd(3) ? 10000000 : 1000)), set_d(1, rnd(9));
            call(0xD9F0); /* PrintNumber */
            set_d(0, rnd(0x1000000) * rnd(256)), set_d(1, rnd(9)), set_a(0, RESULTS + 0x20);
            call(0xD998);                  /* NumberFormat, also of what's too long for it */
            op_long(0x23C8, RESULTS + 16); /* move.l A0,RESULTS+16 */
            set_word(TextCol, rnd(8));
            set_word(TextRow, rnd(28));
            set_long(TextColours, PICTURE + 2 * rnd(0x1000));
            set_a(0, TEXTS + 0x40 * rnd(n + 1));
            call(0xD7F0); /* TextPrint */
            set_d(0, rnd(1000000)), set_d(1, rnd(8));
            call(0xD7D6); /* TextNumber */
            op_long(0x23CB, RESULTS + 8);
            op_long(0x23CC, RESULTS + 12);
            set_long(PaletteCurrent, PICTURE + 2 * rnd(0x1000));
            if (rnd(2)) {
                set_word(FadeDark, rnd(3) ? rnd(0x60) : 0x18);
                call(rnd(2) ? 0xC782 : 0xC77A); /* FadeIn, PaletteRefresh */
            } else {
                set_word(FadeDark, rnd(3) ? 0xA0 + rnd(0x60) : 0xE8);
                call(0xC760); /* FadeOut */
            }
        }
        op_long(0x4EF9, 0x5BD0); /* jmp TaskExit */
        begin_tasks();
        spawn(0x5C60, 0, TASKS); /* SpawnTaskMain */
        for (int turn = 0; turn < 200; turn++) {
            set_byte(JoyPort1 + 1, rnd(8) ? 0 : 0x80);
            op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
            call(0x5BAC);                /* RunTaskListMain */
            checkpoint_here();
        }
        compare_each("the text", routines);
    }
}

/* Pictures of all sizes and places, also those that start above the screen, and then the HUD's and
   a flash. Another task empties the queues, which the next picture waits for. */
static void test_PictureBlit(void)
{
    static const uint32_t routines[] = {0xC5BA, 0xC5E8, 0xC63A, 0xC736, 0xCBEC, 0xD842, 0};
    for (int i = 0; i < 20; i++) {
        begin();
        set_screens();
        Code = TASKS;
        for (int n = 0; n < 4; n++) {
            uint32_t words = 1 + rnd(20), rows = rnd(rnd(4) ? 40 : 201);
            set_d(0, 160 * rnd(217 - rows) + 8 * rnd(21 - words));
            set_d(1, 16 * words + rnd(16));
            set_d(2, rows);
            set_a(2, rnd(4) ? 2 * words * rows : rnd(0x4000));
            set_a(3, PICTURE + 2 * rnd(0x8000));
            set_a(0, 0);
            call(0xC5E8);             /* PictureBlit */
            op_long(0x23CB, RESULTS); /* move.l A3,RESULTS, and A4 */
            op_long(0x23CC, RESULTS + 4);
            if (rnd(2))
                call(0xC63A);
            set_d(1, rnd(6)), set_d(2, rnd(30)), set_d(3, rnd(0x4000)), set_d(6, rnd(200));
            set_a(0, PICTURE + 2 * rnd(0x8000)), set_a(4, PICTURE + 2 * rnd(0x8000));
            call(0xC5BA);
            op_long(0x23CB, RESULTS + 8);
            op_long(0x23CC, RESULTS + 12);
        }
        set_long(TextScreen, PICTURE + 2 * rnd(0x4000));
        call(0xD842); /* HudPanelDraw */
        store_a(0x18, RESULTS + 24);
        call(0xCBEC); /* QueueClearBoth */
        call(0xC736);
        op_long(0x23CB, RESULTS + 16);
        op_long(0x23CC, RESULTS + 20);
        op_long(0x4EF9, 0x5BD0); /* jmp TaskExit */
        uint32_t other = Code;
        for (int n = 0; n < 12; n++) {
            set_d(0, 1 + rnd(3));
            call(0x5C12); /* YieldN */
            set_a(0, n & 1 ? CopperListA : CopperListB);
            call(0xD7A8); /* QueueInit */
        }
        op_long(0x4EF9, 0x5BD0);
        begin_tasks();
        spawn(0x5C60, 0, TASKS); /* SpawnTaskMain */
        spawn(0x5C60, 1, other);
        for (int turn = 0; turn < 40; turn++) {
            call(0x5BAC); /* RunTaskListMain */
            checkpoint_here();
        }
        compare_each("PictureBlit", routines);
        assert(rd16(TaskCount) == 1); /* TaskFlash */
    }
}

/* Any number of lines, and then the shown picture moves down to let some in at the top. After that,
   the picture that's drawn gets all of them back. */
static void test_LinesCopy(void)
{
    static const uint32_t routines[] = {0xCBA2, 0xCBD4, 0xD6D6, 0};
    for (int i = 0; i < 30; i++) {
        begin();
        interrupts(0x2700);
        set_screens();
        set_d(7, rnd(4) ? rnd(201) : 0);
        set_a(3, PICTURE + 2 * rnd(0x4000));
        set_a(4, PICTURE + 0x8000 + 2 * rnd(0x4000));
        call(0xD6D6);
        checkpoint_here();
        store_a(0x38, RESULTS); /* A3 to A5 */
        set_d(0, rnd(4) ? 1 + rnd(4) : rnd(201));
        set_a(0, PICTURE + 0x10000 + 160 * rnd(200));
        call(0xCBA2); /* ScrollDownFrom */
        store_a(0x38, RESULTS + 12);
        checkpoint_here();
        call(0xCBD4); /* PlayAreaRestore */
        store_a(0x38, RESULTS + 24);
        compare_each("LinesCopy", routines);
    }
}

/* Banks with frames of one to four words in a row, some of them with nothing in it. The pictures
   are what set_screens has there. */
#define BANKS 4
#define FRAMES 6
static void write_frames(void)
{
    uint32_t first = PICTURE + 0x18400;
    for (uint32_t n = 0; n < FRAMES; n++) {
        uint32_t frame = first + 0x800 * n;
        wr16(frame + F_HEIGHT, (uint16_t)(1 + rnd(40)));
        wr16(frame + F_X, (uint16_t)(rnd(20) - 4)), wr16(frame + F_Y, (uint16_t)(rnd(20) - 4));
        wr32(frame + F_MASK, PICTURE + 0x1C000 + 2 * rnd(0x1000));
        wr32(frame + F_MIRROR, first + 0x800 * ((n + 1) % FRAMES));
        wr16(frame + F_WORDS, (uint16_t)(n < 4 ? n + 1 : 2));
        wr16(frame + F_SPARE, (uint16_t)rnd(16));
    }
    for (uint32_t bank = 0; bank < BANKS; bank++) {
        uint32_t at = PICTURE + 0x18100 + 0x80 * bank;
        wr32(BankPtrs + 4 * bank, bank < 3 ? at : 0);
        for (uint32_t n = 0; n < 32; n++)
            wr32(at + 4 * n, rnd(8) ? first + 0x800 * rnd(FRAMES) : 0);
    }
}

/* Objects come in every way that there is, move, animate, stay in the background or are taken out
   of it, and end. What they do is in a record for each of the first four programs, which changes
   all the time: its X, Y, flags, a new animation (or 0), its ticks, the word to watch, and the
   frame. The fifth one only goes into the background and comes back, where the first one is. */
#define RECORDS (RESULTS + 0x100)
#define ANIMATIONS 0x36000
#define PARENT 0x38000
static void test_the_objects(void)
{
    static const uint32_t routines[] = {0x5B7C, 0x5B88, 0x5BA2, 0x5DD2, 0x5DE2, 0x5E34, 0x5E4C,
                                        0x5ECA, 0x5EF2, 0x5F04, 0x5F10, 0x606A, 0x670A, 0x672A,
                                        0xCC90, 0xCE98, 0xD08C, 0xD4A6, 0};
    static const uint32_t spawns[] = {0x5DD2, 0x5DE2, 0x5E32, 0x5E34, 0x5E4A, 0x5E4C};
    for (int i = 0; i < 20; i++) {
        uint32_t entries[5];
        begin();
        set_screens();
        write_frames();
        for (uint32_t a = 0; a < 0x100; a++)
            wr8(ANIMATIONS + a, (uint8_t)(rnd(5) ? rnd(32) : 0xFC + rnd(4)));
        for (uint32_t a = 0; a < 0x200; a++)
            wr8(PARENT + a, (uint8_t)rnd(256));
        wr32(PARENT + OBJ_WATCH, EnemyEpoch);
        Code = TASKS;
        for (uint32_t t = 0; t < 4; t++) {
            uint32_t record = RECORDS + 0x20 * t;
            entries[t] = Code;
            if (t & 1) {
                op_long(0x2079, record + 0x10); /* movea.l record+$10,A0 */
                call(0x5BA2);                   /* ObjectWatch */
            }
            uint32_t loop = Code;
            op_long(0x2B79, record), op(OBJ_X); /* move.l record,OBJ_X(A5) and so on */
            op_long(0x2B79, record + 4), op(OBJ_Y);
            op_long(0x1B79, record + 8), op(OBJ_FLAGS);
            op_long(0x3B79, record + 0x14), op(OBJ_FRAME);
            op_long(0x2039, record + 0xC); /* move.l record+$C,D0 */
            op(0x6712);                    /* beq over the next four */
            op(0x2040);                    /* movea.l D0,A0 */
            op_long(0x3039, record + 0xA); /* move.w record+$A,D0 */
            call(0x606A);                  /* ObjectAnim */
            op(0x4E71), op(0x4E71);
            if (t == 2)
                set_d(0, 3);
            /* ObjectSteps, ObjectStepUntil, ObjectStep */
            call(t == 2 ? 0x5EF2 : t == 3 ? 0x5F04 : 0x5F10);
            op_long(0x56F9, RESULTS + t);
            op((uint16_t)(0x6700 | ((loop - Code - 2) & 0xFF))); /* beq */
            call(0x5B7C);                                        /* ObjectExpired */
            op_long(0x56F9, RESULTS + 4 + t);
            op_long(0x4EF9, 0x5ECA); /* jmp ObjectExit */
        }
        entries[4] = Code;
        set_a(0,
              ANIMATIONS); /* what never changes: past its end it waits for FrameSkip, for ever */
        call(0x5BA2);      /* ObjectWatch */
        op_long(0x2B79, RECORDS), op(OBJ_X); /* move.l RECORDS,OBJ_X(A5) and so on */
        op_long(0x2B79, RECORDS + 4), op(OBJ_Y);
        op_long(0x3B79, RECORDS + 0x14), op(OBJ_FRAME);
        for (int n = 0; n < 6; n++)
            call(rnd(2) ? 0x670A : 0x672A); /* ObjectVanish, ObjectReappear */
        op_long(0x4EF9, 0x5ECA);            /* jmp ObjectExit */
        begin_tasks();
        spawn(0x5C84, -0x7FFF, 0x551E); /* SpawnTaskVbl: TaskRender, TaskCopperSwap */
        spawn(0x5C84, 0x7FFF, 0x5556);
        for (int turn = 0; turn < 80; turn++) {
            for (uint32_t t = 0; t < 4; t++) {
                uint32_t record = RECORDS + 0x20 * t;
                set_long(record, rnd(420) << 16 | rnd(0x10000));
                if (!rnd(4))
                    set_long(record, (0x10000 - rnd(80)) << 16);
                set_long(record + 4, (rnd(280) - 30) << 16);
                set_byte(record + 8, rnd(3) ? rnd(4) : ONE_OF(4, 0x20, 0x40, 0x60, 0x43, 0x21));
                set_word(record + 0xA, rnd(4));
                set_long(record + 0xC, rnd(5) ? 0 : ANIMATIONS + rnd(0x80));
                set_long(record + 0x10, ONE_OF(ObjectEpoch, EnemyEpoch, LevelCount));
                set_word(record + 0x14, rnd(BANKS) << 8 | rnd(32));
            }
            if (!rnd(12))
                set_word(ONE_OF(ObjectEpoch, EnemyEpoch, LevelCount), rnd(0x10000));
            set_byte(ObjectsFrozen, rnd(6) ? 0 : 0xFF);
            set_byte(FrameSkip, rnd(5) ? 0 : 0xFF);
            set_byte(BossStageOn, rnd(2) ? 0 : 0xFF);
            set_byte(HudOn, rnd(2) ? 0 : 0xFF);
            if (turn % 3 == 0) {
                set_a(5, PARENT);
                set_a(0, entries[rnd(5)]);
                set_d(0, rnd(400) - 100);
                call(spawns[rnd(6)]);
                op_long(0x56F9, RESULTS + 8); /* sne RESULTS+8 */
                store_a(1, RESULTS + 12);
            }
            op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount: or the queues get too long */
            set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
            call(0x5BB4);                /* RunTaskListVbl */
            store_a(0x18, RESULTS + 16); /* A3 and A4 */
            checkpoint_here();
        }
        compare_each("the objects", routines);
    }
}

/* From any seed, and from those that are 0 once their top bit is out. */
static void test_RandomNext(void)
{
    begin();
    for (uint32_t i = 0; i < 100; i++) {
        if (i % 4 == 0)
            set_long(RandomSeed, i < 8 ? i << 29 : rnd(0x10000) << 16 | rnd(0x10000));
        call(0x5508);
        store_d(1, RESULTS + 4 * i);
    }
    compare("RandomNext", 0x5508);
}

/* Any angle and radius, and those of the letters of EXTRA and of the last boss. */
static void test_CirclePoint(void)
{
    begin();
    for (uint32_t i = 0; i < 200; i++) {
        set_d(0, rnd(0x10000));
        set_d(1, rnd(2) ? rnd(0x10000) : rnd(0x65) << 8);
        call(0x64EE);
        store_d(3, RESULTS + 8 * i);
    }
    compare("CirclePoint", 0x64EE);
}

/* Objects with children, which have some too. Each ends after a few frames, before its parent or
   after it. No run has any of these. */
#define CHILDREN_LEFT (RESULTS + 0x100)
static void test_ObjectExit(void)
{
    static const uint32_t routines[] = {0x5508, 0x5ECA, 0};
    for (int i = 0; i < 20; i++) {
        begin();
        wr32(RandomSeed, rnd(0x1000000));
        wr16(CHILDREN_LEFT, (uint16_t)rnd(40));
        Code = TASKS;
        for (int n = 0; n < 3; n++) {
            op_long(0x5379, CHILDREN_LEFT); /* subq.w #1,CHILDREN_LEFT */
            op(0x6B0C);                     /* bmi over the next two */
            set_a(0, TASKS);
            call(0x5E1E); /* ObjectSpawnLinked */
        }
        call(0x5508);            /* RandomNext */
        op(0x0240), op(7);       /* andi.w #7,D0 */
        call(0x5BFC);            /* WaitTicks */
        op_long(0x4EF9, 0x5ECA); /* jmp ObjectExit */
        begin_tasks();
        set_a(5, PARENT);
        set_a(0, TASKS);
        call(0x5DD2); /* ObjectSpawn */
        for (int turn = 0; turn < 60; turn++) {
            op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
            call(0x5BB4);                /* RunTaskListVbl */
            checkpoint_here();
        }
        compare_each("ObjectExit", routines);
        assert(rd16(TaskCount) == 0);
    }
}

/* A task that keeps what the one before it leaves in A3 and A4. */
static void spawn_recorder(uint32_t in, uint32_t at, uint32_t kept)
{
    uint32_t program = Code;
    Code = at;
    op_long(0x23CB, kept);
    op_long(0x23CC, kept + 4);
    op(0x7E00);   /* moveq #0,D7: PlayerRod looks at what's left there */
    op(0x7600);   /* moveq #0,D3: PlayerTerrain does, after PlayerDie */
    call(0x5BC4); /* Yield */
    op_long(0x4EF9, at);
    Code = program;
    spawn(in, -0x7FFE, at); /* before a player above the level, too */
}

/* Waits that fire, a player or AttractAbort cuts short, and what they look at. */
static void test_the_waits(void)
{
    static const uint32_t routines[] = {0x511A, 0x54D8, 0x5586, 0x5592, 0};
    for (int i = 0; i < 10; i++) {
        begin();
        Code = TASKS;
        for (uint32_t n = 0; n < 16; n++) {
            call(0x5592);                 /* FireEdge */
            op_long(0x56F9, RESULTS + n); /* sne RESULTS+n */
            call(0x511A);                 /* AttractAbortCheck */
            op_long(0x56F9, RESULTS + 0x10 + n);
            set_byte(AbortOnFire, rnd(2) ? 0xFF : 0);
            set_d(0, rnd(16) - 1);
            call(rnd(6) ? 0x54D8 : 0x54D6); /* WaitTicksAbortable, and 50 frames */
            call(0x5586);
        }
        op_long(0x4EF9, 0x5BD0); /* jmp TaskExit */
        begin_tasks();
        spawn(0x5C60, 0, TASKS); /* SpawnTaskMain */
        for (int turn = 0; turn < 250; turn++) {
            set_word(JoyPort0, rnd(4) ? rnd(16) : 0x80);
            set_word(JoyPort1, rnd(4) ? rnd(16) : 0x80);
            if (!rnd(4))
                set_byte(FireReleased, rnd(256));
            set_byte(AttractAbort, rnd(16) ? 0 : 0xFF);
            set_byte(rnd(2) ? Player1 : Player2, rnd(16) ? 0 : 0xFF);
            op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
            call(0x5BAC);                /* RunTaskListMain */
            checkpoint_here();
        }
        compare_each("the waits", routines);
        assert(rd16(TaskCount) == 0);
    }
}

/* All that the HUD can show. Sometimes its last step before a Yield lets a VBL in. */
static void test_the_HUD(void)
{
    static const uint32_t routines[] = {0xB978, 0};
    LastFrame = 100;
    for (int i = 0; i < 12; i++) {
        begin();
        set_screens();
        begin_tasks();
        spawn(0x5C60, 0, 0xB978); /* SpawnTaskMain */
        spawn_recorder(0x5C60, TASKS, RESULTS);
        for (int turn = 0; turn < 90; turn++) {
            uint32_t player = rnd(2) ? Player1 : Player2;
            set_byte(HudOn, rnd(8) ? 0xFF : 0);
            set_byte(DemoMode, rnd(5) ? 0 : 0xFF);
            set_byte(FontAlt, rnd(2) ? 0xFF : 0);
            set_byte(Paused, rnd(2) ? 0xFF : 0);
            set_byte(CheatOn, rnd(2) ? 0xFF : 0);
            set_word(VblCount, rnd(0x10000));
            set_word(LevelIndex, rnd(4) ? 0x24 + rnd(6) : rnd(0x10000));
            set_byte(player + P_OUT, rnd(4) ? 0 : 0xFF);
            set_byte(player + P_EXTRA, rnd(3) ? rnd(256) : 0x1F);
            set_byte(player + P_RECORDING, rnd(3) ? 0 : 1);
            set_long(player + P_SCORE, rnd(1000000));
            set_word(player + P_HUD_ROW, rnd(20));
            set_long(player + P_LIFE_COLOURS, PICTURE + 2 * rnd(0x1000));
            set_word(player + P_LIFE_CHAR, 0x20 + rnd(0x60));
            set_word(player + P_LIVES, rnd(6) ? rnd(9) : rnd(0x10000));
            set_word(IntsOffNest, rnd(2));
            call(0x5BAC); /* RunTaskListMain */
            interrupts(0x2700);
            checkpoint_here();
        }
        compare_each("the HUD", routines);
    }
    LastFrame = 2;
}

/* One player comes and goes, with fire and the demos, and lives until a game is over. In between,
   it reads its input in all three ways. */
static void test_the_player(void)
{
    static const uint32_t routines[] = {0xBD4E, 0xBD76, 0xBE9E, 0};
    for (int i = 0; i < 10; i++) {
        uint32_t player = i & 1 ? Player2 : Player1, joystick = i & 1 ? JoyPort0 : JoyPort1;
        begin();
        for (uint32_t a = PICTURE; a < PICTURE + 0x1000; a++)
            wr8(a, (uint8_t)rnd(rnd(2) ? 4 : 256));
        wr32(player + P_STREAMS, PICTURE + 0x100);
        wr32(player + P_JOY, joystick);
        begin_tasks();
        set_byte(InGame, 0);
        spawn(0x5C84, -1, 0xBD4E); /* SpawnTaskVbl */
        op_long(0x217C, player);   /* move.l #player,$116(A0) */
        op(0x116);
        spawn_recorder(0x5C84, TASKS, RESULTS);
        for (int turn = 0; turn < 200; turn++) {
            if (turn % 8 == 0) {
                set_long(player + P_STREAM_AT, PICTURE + 2 * rnd(0x700));
                set_byte(player + P_STREAM_LEFT, 1 + rnd(3));
            }
            set_byte(JoinBlocked, rnd(4) ? 0 : 0xFF);
            set_byte(DemoMode, rnd(8) ? 0 : 0xFF);
            set_byte(AbortOnFire, rnd(12) ? 0xFF : 0); /* a game starts, and ends */
            set_byte(InGame, rnd(4) ? 0xFF : 0);
            set_byte(LevelOver, rnd(4) ? 0 : 0xFF);
            set_byte(AttractAbort, rnd(12) ? 0 : 0xFF);
            set_byte(GameWon, rnd(12) ? 0 : 0xFF);
            set_byte(CheatOn, rnd(3) ? 0 : 0xFF);
            if (!rnd(6)) { /* the end of a life */
                set_word(PlayerEpoch, (uint32_t)turn);
                set_long(player + P_SCORE, rnd(100000));
            }
            if (!rnd(12))
                set_word(player + P_LIVES, 0); /* Esc */
            set_word(joystick, (rnd(3) ? 0 : 0x80) | rnd(5) | rnd(256) << 8);
            set_word(DemoIndex, rnd(8));
            set_byte(player + P_INPUT_PREV, rnd(4));
            set_byte(player + P_PLAYBACK, rnd(3) ? 0 : 0xFF);
            set_byte(player + P_RECORDING, rnd(2) ? 0 : 0xFF);
            set_a(4, player);
            call(0xBE9E);
            op_long(0x33C0, RESULTS + 8); /* move.w D0,RESULTS+8 */
            set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
            op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
            call(0x5BB4);                /* RunTaskListVbl */
            checkpoint_here();
        }
        compare_each("the player", routines);
    }
}

/* A player's object with any input, in a level that changes all the time: its floors, ladders and
   flowers are random, a lift or an end of a pair is often near, and now and then the object is
   somewhere else. In some lives it stands on floors that seldom change, and there's either only
   fire, and something gets on the rod and off it, or it builds ladders. It has all of its lives'
   ends, and what's the original's goes on in between. */
static void test_the_player_object(void)
{
    static const uint32_t routines[] = {0x5B8E, 0xA594, 0xA59E, 0xA60C, 0xB0E0, 0xB10E, 0xB180,
                                        0xB186, 0xB27A, 0xB30A, 0xB748, 0xCA3E, 0};
    for (uint32_t i = 0; i < 24; i++) {
        uint32_t player = i & 1 ? Player2 : Player1, input = 0;
        enum { ANY, ROD, LADDERS } life = ANY;
        begin();
        set_screens();
        write_frames();
        wr32(LevelMap, PICTURE + rnd(0x1000));
        wr32(MapTiles, PICTURE + 0x18000);
        wr32(TileMasks, PICTURE + 2 * rnd(0x1000));
        /* or TaskFlowersAll spawns objects, and they copy what's behind it: a stack, maybe */
        wr16(EnemiesLeft, 0);
        begin_tasks();
        call(0xEF80);                   /* AudioInit */
        spawn(0x5C84, -0x7FFF, 0x551E); /* SpawnTaskVbl: TaskRender, TaskCopperSwap */
        spawn(0x5C84, 0x7FFF, 0x5556);
        set_long(PARENT + OBJ_RECORD, player);
        spawn_recorder(0x5C84, TASKS, RESULTS);
        for (uint32_t turn = 0; turn < 400; turn++) {
            /* PlayerTerrain keeps it there, and a player who dies has room for a step */
            uint32_t x = 2 + rnd(252), y = life == ANY ? 16 + rnd(177) : 32 * (1 + rnd(6)), skip;
            if (turn % 100 == 0) {
                life = (i + turn / 100) % 3;
                for (uint32_t row = 0; life != ANY && row < 14; row++) {
                    set_word(FloorMap + 2 * row, row & 1 ? 0xFFFF : 0);
                    set_word(LadderMap + 2 * row, 0);
                }
                set_word(player + P_COMBO, rnd(5));
                set_word(PARENT + OBJ_FRAME, rnd(BANKS) << 8);
                set_a(5, PARENT);
                set_a(0, 0xB27A);
                call(0x5DD2);                /* ObjectSpawn */
                op(0x317C), op((uint16_t)x); /* move.w #x,OBJ_X(A0) */
                op(OBJ_X);
                op_long(0x23C8, RESULTS + 8); /* move.l A0,RESULTS+8 */
            }
            if (turn % 100 == 98) /* the end of a life, if it isn't over yet */
                set_word(PlayerEpoch, turn);
            if (turn % 100 >= 85 && life == ROD) { /* or while something is on the rod */
                op_long(0x4AB9, player + P_CARRY); /* tst.l P_CARRY */
                op(0x6700), skip = Code, op(0);
                set_word(PlayerEpoch, turn);
                wr16(skip, (uint16_t)(Code - skip));
            }
            /* some die early enough to get out of the level, and some with an enemy on the rod */
            if ((turn % 100 == 70 && rnd(2)) || (turn % 100 == 3 && !rnd(4)))
                set_byte(turn % 100 == 3 || life == ROD || rnd(2) ? player + P_DYING : LevelOver,
                         0xFF);
            if (turn % 100 == 0)
                set_byte(LevelOver, 0);
            /* nothing below row 12: a flower's tile would be too low */
            for (int n = life == ANY || !rnd(16) ? 0 : 2; n < 2; n++) {
                set_word(ONE_OF(FloorMap, LadderMap, FlowerMap) + 2 * rnd(13), rnd(0x10000));
                set_word(ONE_OF(FloorMap, LadderMap) + 2 * rnd(13), rnd(2) ? 0 : 0xFFFF);
            }
            if (!rnd(6)) {                     /* to there, if it's alive */
                op_long(0x4A79, PlayersAlive); /* tst.w PlayersAlive */
                op(0x6700), skip = Code, op(0);
                op_long(0x2079, RESULTS + 8); /* movea.l RESULTS+8,A0 */
                op_long(0x217C, x << 16 | rnd(0x10000)), op(OBJ_X);
                /* a lift can take it above the level */
                op_long(0x217C, (rnd(20) ? y : 0xFFF0) << 16 | rnd(0x10000)), op(OBJ_Y);
                op_long(0x217C, rnd(3) ? 0x10000 : rnd(0x20000)), op(OBJ_DX);
                wr16(skip, (uint16_t)(Code - skip));
                uint32_t lift = Lifts + 6 * rnd(2), end = rnd(4);
                set_byte(lift, (life == ANY) == (rnd(4) != 0) ? 0xFF : 0);
                /* none is near the edges, as in the game */
                x = x < 40 || x > 215 ? 128 : x + rnd(24) - 12;
                set_word(lift + 2, x);
                set_word(lift + 4, rnd(8) ? y + 0x18 + rnd(13) - 6 : rnd(0x20));
                set_long(CellPairs + 4 * end, x << 16 | (y - rnd(2)));
                if (rnd(2)) /* the other end is at the same height */
                    set_word(CellPairs + 4 * (end ^ 1) + 2, y);
            }
            if (!rnd(6)) /* a direction or none, any two, or fire with them */
                input = rnd(3) ? (1 << rnd(5)) & 15 : rnd(16) | (rnd(4) ? 0 : 0x80);
            if (life == ROD && !rnd(3))
                input = rnd(20) ? (input ^ 0x80) & 0x80 : rnd(16);
            if (life == LADDERS && !rnd(3))
                input = ONE_OF(0, 0, 0x81, 0x84, rnd(16));
            if (input & 0x80) /* with 0xB27A left out, this is in D7 when PlayerRod looks at it */
                input &= 0x85;
            op_long(0x4AB9, player + P_HOLD); /* tst.l P_HOLD: is the rod out? */
            op(0x6700), skip = Code, op(0);
            if (!rnd(3)) {
                set_long(player + P_HOLD, 0);
                set_long(player + P_CARRY, x << 16 | y);
            }
            wr16(skip, (uint16_t)(Code - skip));
            if (!rnd(40))
                set_long(player + P_CARRY, 0);
            set_byte(InGame, rnd(4) ? 0xFF : 0);
            set_byte(player + P_INPUT, input);
            if (!rnd(12))
                set_word(player + P_FLASH, rnd(0x90));
            if (!rnd(16))
                set_word(FlowerCount, 1 + rnd(3));
            if (!rnd(8))
                set_byte(ONE_OF(DemoMode, HurryOn), rnd(3) ? 0 : 0xFF);
            set_byte(FrameSkip, rnd(5) ? 0 : 0xFF);
            if (rnd(4))
                op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
            set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
            call(0x5BB4); /* RunTaskListVbl, RunTaskListFrame */
            call(0x5BBC);
            store_a(0x18, RESULTS + 16); /* A3 and A4 */
            checkpoint_here();
        }
        if (i < 8)
            compare_each("the player's object", routines);
        else
            compare("the player's object", EVERYTHING);
    }
}

/* An enemy of any kind in any state, in a level that changes all the time, with two players who
   come and go. Some are let out by another one, so they're there at once. */
static void test_an_enemy(void)
{
    static const uint32_t routines[] = {0x5508, 0x6058, 0x8D2A, 0x8E04, 0x9608, 0x9620,
                                        0x963E, 0x9692, 0x969A, 0x96A2, 0x97FC, 0x995C,
                                        0x99D6, 0xA154, 0xB22A, 0xBEEA, 0xBF00, 0};
    for (int i = 0; i < 8; i++) {
        begin();
        set_screens();
        write_frames();
        wr32(RandomSeed, rnd(0x1000000));
        wr16(LevelIndex, (uint16_t)rnd(40));
        wr32(LevelMap, PICTURE + rnd(0x1000));
        begin_tasks();
        call(0xEF80);                   /* AudioInit */
        spawn(0x5C84, -0x7FFF, 0x551E); /* SpawnTaskVbl: TaskRender, TaskCopperSwap */
        spawn(0x5C84, 0x7FFF, 0x5556);
        set_long(PARENT + OBJ_RECORD, rnd(2) ? Player1 : Player2);
        spawn_recorder(0x5C84, TASKS, RESULTS);
        for (uint32_t turn = 0; turn < 400; turn++) {
            uint32_t player = rnd(2) ? Player1 : Player2, skip;
            if (turn % 100 == 0) {
                set_word(EnemiesLeft, 1);
                set_word(PARENT + OBJ_FRAME, (1 + rnd(14)) << 8);
                set_a(5, PARENT);
                set_a(0, turn % 200 ? 0xA154 : 0x8D2A);
                call(0x5DD2); /* ObjectSpawn */
                op_long(0x217C, EnemyEpoch), op(OBJ_WATCH);
                op_long(0x3179, EnemyEpoch), op(OBJ_WATCHED); /* move.w EnemyEpoch,... */
                op_long(0x217C, rnd(256) << 16), op(OBJ_X);
                op_long(0x217C, rnd(0xC8) << 16), op(OBJ_Y);
                op_long(0x217C, BonusPaths + rd16(BonusPaths + 2 * rnd(4))), op(OBJ_PATH);
                op(0x117C), op((uint16_t)rnd(2)), op(OBJ_FLAGS); /* move.b #n,OBJ_FLAGS(A0) */
                op_long(0x23C8, RESULTS + 8);                    /* move.l A0,RESULTS+8 */
            }
            if (turn % 100 == 98)
                set_word(EnemyEpoch, turn);
            set_byte(InGame, turn % 100 < 4 ? 0 : 0xFF);
            for (int n = 0; n < 2; n++)
                set_word(ONE_OF(FloorMap, LadderMap) + 2 * rnd(14),
                         rnd(3) ? rnd(0x10000) : ONE_OF(0, 0xFFFF));
            if (!rnd(6)) {                    /* to another place, or state, if it's alive */
                op_long(0x4A79, EnemiesLeft); /* tst.w EnemiesLeft */
                op(0x6700), skip = Code, op(0);
                op_long(0x2079, RESULTS + 8); /* movea.l RESULTS+8,A0 */
                op_long(0x217C, rnd(256) << 16 | rnd(0x10000)), op(OBJ_X);
                op_long(0x217C, rnd(0xD0) << 16 | rnd(0x10000)), op(OBJ_Y);
                op(0x317C), op((uint16_t)(rnd(3) ? 0 : ONE_OF(1, 2, 3, 4, 4, 6, 7))), op(0x134);
                wr16(skip, (uint16_t)(Code - skip));
            }
            if (!rnd(8))
                set_byte(player, rnd(2) ? 0 : 0xFF);
            if (!rnd(8))
                set_long(player + P_X, rnd(256) << 16 | rnd(0xC0));
            if (!rnd(8))
                set_long(player + P_CARRY, rnd(3) ? rnd(256) << 16 | rnd(0xC0) : 0);
            set_byte(player + P_HIT, rnd(3) ? 0 : 0xFF);
            if (!rnd(8))
                set_byte(ONE_OF(DemoMode, HurryOn, FrameSkip), rnd(3) ? 0 : 0xFF);
            op_long(0x06B9, rnd(3) ? 1 : 0x100 - turn % 100); /* addi.l #n,FrameCount */
            op(FrameCount >> 16), op((uint16_t)FrameCount);
            if (!rnd(4))
                set_byte(FrameCount + 3, 0);
            set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
            call(0x5BB4); /* RunTaskListVbl, RunTaskListFrame */
            call(0x5BBC);
            store_a(0x18, RESULTS + 16); /* A3 and A4 */
            checkpoint_here();
        }
        compare_each("an enemy", routines);
    }
}

/* move.w and move.l #v,at(A0) */
static void set_a0_word(uint32_t at, uint32_t v) { op(0x317C), op((uint16_t)v), op((uint16_t)at); }
static void set_a0_long(uint32_t at, uint32_t v) { op_long(0x217C, v), op((uint16_t)at); }

/* An X and Y not far from there, and often at the same height */
static uint32_t near(uint32_t x, uint32_t y)
{
    uint32_t far = ONE_OF(4, 12, 40, 100, 200);
    return (x + rnd(2 * far) - far) << 16 | ((y + (rnd(2) ? 0 : rnd(far) - far / 2)) & 0xFFFF);
}

/* A new enemy in each tick, in any state and at any place, with all that it asks for close to it:
   the ends of rods, enemies on them, players, lifts, beams and a shot. In state 4 a rod often has
   it, and in 7 and 8 its bank mostly has something to do, in a tick in which that changes. */
static void test_EnemyThink(void)
{
    static const uint32_t routines[] = {0x6058, 0x8E04, 0x963E, 0x9692, 0x969A, 0x96A2,
                                        0x97FC, 0x995C, 0xA630, 0xA636, 0xB0E0, 0};
    /* in state 7, one tick before the bank lets something out */
    static const uint8_t changes[16] = {
        [2] = 0x21, [3] = 0xB, [7] = 0x35, [13] = 0x67, [14] = 0x55};
    for (int i = 0; i < 160; i++) {
        begin();
        set_screens();
        write_frames();
        wr32(RandomSeed, rnd(0x1000000));
        begin_tasks();
        call(0xEF80); /* AudioInit */
        spawn_recorder(0x5C84, TASKS, RESULTS);
        uint32_t program = Code, enemy = TASKS + 0x40;
        Code = enemy;
        op(0x7400); /* moveq #0,D2, for cells_near */
        call(0x8E04);
        call(0x5F10); /* ObjectStep, until the next tick's EnemyEpoch */
        call(0x5ECA); /* ObjectExit */
        Code = program;
        for (uint32_t turn = 1; turn < 90; turn++) {
            /* mostly in the middle of a cell */
            uint32_t x = rnd(4) ? 16 * rnd(16) + 8 + rnd(2) : ONE_OF(8, 0xF8, 8 + rnd(0xF1)),
                     y = rnd(4) ? 16 * rnd(13) : rnd(0xC1), row = y >> 4,
                     state = rnd(2)   ? 0
                             : rnd(4) ? ONE_OF(4, 4, 5, 6, 7, 7, 7, 8, 8, 8)
                                      : rnd(12),
                     bank = state == 7   ? ONE_OF(2, 3, 7, 8, 8, 8, 10, 13, 14, 1 + rnd(15))
                            : state == 8 ? ONE_OF(3, 4, 6, 9, 10, 11, 11, 12, 13, 14, 1 + rnd(15))
                            : rnd(2)     ? 1 + rnd(15)
                                         : ONE_OF(2, 3, 9, 11, 12, 13),
                     ticks = state == 5                 ? 1 + rnd(2)
                             : state == 8 && bank == 13 ? 0x50 + rnd(0x20)
                             : state == 8 ? ONE_OF(0x11, 0x12, 1 + rnd(16), 1 + rnd(50), 0x53)
                             : state != 7 ? 0
                             : bank == 8  ? ONE_OF(0x11, 0x53, 1 + rnd(0x60))
                             : bank == 10 ? ONE_OF(1, 9, 0x11)
                                          : changes[bank],
                     hurry = rnd(6) ? 0 : ONE_OF(0xFF00, 0xFF, 0xFFFF), /* and HurryPaused */
                looks = !hurry         ? bank
                        : hurry & 0xFF ? 20
                                       : 15;
            bool quiet = rnd(2); /* no rod and no beam, so it gets to go somewhere */
            if (!rnd(3))
                ticks = rnd(100);
            else if (!rnd(4))
                ticks = 0;
            set_word(EnemyEpoch, turn);
            set_a(5, PARENT);
            set_a(0, enemy);
            call(0x5DD2); /* ObjectSpawn */
            set_a0_long(OBJ_WATCH, EnemyEpoch);
            set_a0_word(OBJ_WATCHED, turn);
            set_a0_long(OBJ_PATH, BonusPaths + rd16(BonusPaths + 2 * rnd(4)));
            set_a0_long(OBJ_X, x << 16 | rnd(0x10000));
            set_a0_long(OBJ_Y, y << 16 | rnd(0x10000));
            set_a0_word(OBJ_DX, rnd(2) ? 1 : 0xFFFF);
            /* its speed and state, its timers, and which way it goes, with none that's blocked */
            set_a0_long(0x132, ONE_OF(10, 18, 24) << 16 | state);
            set_a0_long(0x136, ticks << 16 | (1 + rnd(2)));
            set_a0_long(0x13A, (rnd(4) ? 0 : 1) << 16 | rnd(4) << 8 | 0xFF);
            set_a0_word(0x140, 1 + rnd(3));
            set_a0_word(0x144, rnd(2)); /* OBJ_FLAGS */
            set_a0_long(OBJ_RECORD, rnd(2) ? Player1 : Player2);
            set_a0_long(0x160, rnd(2) ? Player1 : Player2);
            set_a0_word(OBJ_FRAME, (rnd(4) ? looks : ONE_OF(bank, 15, 20)) << 8);
            set_a0_word(0x16A, bank << 8);
            set_a0_long(0x16C, ONE_OF(0x4000, 0xFFFFC000)); /* how it dives, and how fast */
            set_a0_long(OBJ_DY, rnd(0x20001) - 0x10000);
            if (!rnd(4)) { /* it goes on with an animation that it has already */
                set_a0_long(OBJ_ANIM_START, ONE_OF(0x8F2C, 0x8F2F, 0x920A, 0x93FE, 0x95E2));
                set_a0_long(OBJ_ANIM, 0x8F2F);
                set_a0_word(OBJ_ANIM_LEFT, 2);
            }
            set_word(LevelIndex, rnd(8) ? 2 + rnd(38) : rnd(2));
            set_long(EnemiesLeft, (1 + rnd(4)) << 16 | rnd(4)); /* and BonusesOut */
            set_word(HurryOn, hurry);
            if (!rnd(4)) /* the next number has a 0 in its lower half */
                set_long(RandomSeed, 1 + rnd(0x7FFF));
            /* where it is, and what it stands on */
            set_word(FloorMap + 2 * row, rnd(4) ? 0 : rnd(0x10000));
            set_word(FloorMap + 2 * row + 2, ONE_OF(0xFFFF, 1u << (x >> 4), rnd(0x10000)));
            set_long(LadderMap + 2 * row, rnd(3) ? 0 : rnd(0x10000) << 16 | rnd(0x10000));
            for (uint32_t p = Player1; p <= Player2; p += Player2 - Player1) {
                set_byte(p, rnd(6) ? 0xFF : 0);
                set_word(p + P_SMASH, rnd(2) << 8 | (rnd(3) ? 0 : 0xFF)); /* and P_SWING */
                set_byte(p + P_HIT, rnd(2) ? 0xFF : 0);
                set_long(p + P_X, near(x, y));
                set_long(p + P_HOLD, quiet || rnd(5) ? 0 : near(x, y));
                set_long(p + P_CARRY, (state == 4 ? !rnd(6) : quiet || rnd(3)) ? 0 : near(x, y));
            }
            uint32_t lift = Lifts + 6 * rnd(2), beam = Beams + 0x1A * rnd(2);
            set_byte(lift, rnd(4) ? 0xFF : 0);
            set_long(lift + 2, rnd(8) ? near(x, y + ONE_OF(24, 48, 48)) : x << 16 | rnd(20));
            set_byte(beam, quiet || rnd(3) ? 0 : 0xFF);
            set_long(beam + 6, (4 + rnd(12)) << 16 | (4 + rnd(12)));
            set_long(beam + 10 + 4 * rnd(4), near(x, y));
            set_long(Shot, rnd(2) ? 0 : near(x, y));
            set_word(Shot + 4, rnd(2) ? 4 : 0xFFFC);
            set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
            call(0x5BB4); /* RunTaskListVbl */
            checkpoint_here();
        }
        if (i < 80)
            compare_each("EnemyThink", routines);
        else
            compare("EnemyThink", EVERYTHING);
    }
}

/* What the enemies throw, and what they reach out with, for one that moves and gets into another
   state. There are players close to them. */
static void test_the_throws(void)
{
    static const uint32_t routines[] = {0x995C, 0x9FB4, 0xA046, 0xA09C, 0xA1A0, 0xA204, 0xA27C, 0};
    for (int i = 0; i < 8; i++) {
        uint32_t state = 7, x = 0, y = 0;
        begin();
        set_screens();
        write_frames();
        begin_tasks();
        call(0xEF80); /* AudioInit */
        spawn_recorder(0x5C84, TASKS, RESULTS);
        set_word(PARENT + OBJ_FRAME, 7 << 8); /* not loaded: nobody empties the queues here */
        set_word(PARENT + 0x134, state);
        for (uint32_t turn = 0; turn < 400; turn++) {
            uint32_t player = rnd(2) ? Player1 : Player2;
            if (!rnd(3)) {
                x = turn % 60 ? x + rnd(9) - 4 : rnd(256);
                set_word(PARENT + OBJ_X, x);
            }
            if (turn % 10 == 0) {
                uint32_t what = ONE_OF(0x9FB4, 0xA046, 0xA09C, 0xA1A0, 0xA204);
                y = rnd(0xD0);
                set_a(5, PARENT);
                set_a(0, what);
                call(0x5DD2); /* ObjectSpawn */
                set_a0_long(OBJ_X, x << 16);
                set_a0_long(OBJ_Y, y << 16);
                set_a0_word(0x144, rnd(2)); /* OBJ_FLAGS */
                if (what >= 0xA1A0) {
                    set_a0_long(0x16C, PARENT);
                    set_a0_long(OBJ_WATCH, PARENT + 0x134);
                    set_a0_word(OBJ_WATCHED, state);
                }
            }
            if (!rnd(80))
                set_word(PARENT + 0x134, ++state);
            if (!rnd(80))
                set_word(ShotEpoch, turn);
            set_byte(player, rnd(6) ? 0xFF : 0);
            set_byte(player + P_HIT, rnd(3) ? 0xFF : 0);
            set_byte(player + P_DYING, 0);
            set_long(player + P_X, near(x, y));
            op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
            set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
            call(0x5BB4); /* RunTaskListVbl, RunTaskListFrame */
            call(0x5BBC);
            store_a(0x18, RESULTS + 16); /* A3 and A4 */
            checkpoint_here();
        }
        compare_each("the throws", routines);
    }
}

/* Bonuses fall to a floor, and players take them there or don't, with room in Beams or without.
   What they shoot hits something now and then. And any points, also those that have no frame. */
static void test_a_bonus(void)
{
    static const uint32_t routines[] = {0x999A, 0xA800, 0xA87E, 0xA92A, 0xAA22, 0xAAE6,
                                        0xAB48, 0xABB4, 0xACA0, 0xAD4C, 0xADB0, 0xAE28,
                                        0xAE72, 0xB0E0, 0xB10E, 0};
    for (int i = 0; i < 8; i++) {
        uint32_t x[2] = {60, 180}, floor = 0;
        begin();
        set_screens();
        write_frames();
        begin_tasks();
        call(0xEF80); /* AudioInit */
        spawn_recorder(0x5C84, TASKS, RESULTS);
        for (uint32_t turn = 0; turn < 400; turn++) {
            uint32_t p = rnd(2);
            if (turn % 100 == 0) {
                floor = 4 + rnd(9);
                for (uint32_t row = 0; row < 14; row++)
                    set_word(FloorMap + 2 * row, row == floor      ? 0xFFFF
                                                 : i < 4 || rnd(3) ? 0
                                                                   : rnd(0x10000));
            }
            if (!rnd(6)) {
                x[p] = 20 + rnd(0xD8);
                set_long((p ? Player2 : Player1) + P_X, x[p] << 16 | (16 * floor - 20 + rnd(9)));
                set_byte(p ? Player2 : Player1, rnd(4) ? 0xFF : 0);
            }
            set_a(5, PARENT);
            if (turn % 10 == 0) {
                set_a(0, ONE_OF(0xA800, 0xA87E, 0xA92A, 0xAA22, 0xAB48, 0xACA0, 0xADB0));
                call(0x5DD2); /* ObjectSpawn */
                set_a0_long(OBJ_X, (x[p] + rnd(24) - 12) << 16);
                set_a0_long(OBJ_Y, (16 * floor + 10 - rnd(50)) << 16);
            }
            if (!rnd(4)) {
                set_long(PARENT + OBJ_X, rnd(256) << 16);
                set_long(PARENT + OBJ_Y, rnd(200) << 16);
                set_long(PARENT + OBJ_RECORD, rnd(2) ? Player1 : Player2);
                set_d(0, rnd(3) ? ONE_OF(50, 100, 200, 400, 800, 500, 1000) : rnd(0x10000));
                call(0xB0E0); /* ScorePopup */
            }
            if (!rnd(5))
                set_byte(Beams + 0x1A * rnd(2), rnd(8) ? 0 : 0xFF);
            if (!rnd(30))
                set_long(Beams + 0x1A * rnd(2) + 10, 0);
            if (!rnd(i & 1 ? 20 : 200)) /* over early, or it gets to fall */
                set_word(ONE_OF(ShotEpoch, ObjectEpoch), turn);
            op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
            /* TaskBonusBeam writes through A3 */
            set_a(3, PICTURE + rnd(0x10000)), set_a(4, rnd(0x80000));
            call(0x5BB4); /* RunTaskListVbl, RunTaskListFrame */
            call(0x5BBC);
            store_a(0x18, RESULTS + 16); /* A3 and A4 */
            checkpoint_here();
        }
        compare_each("a bonus", routines);
    }
}

static void run_tick(void)
{
    op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
    set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
    call(0x5BB4); /* RunTaskListVbl, RunTaskListFrame */
    call(0x5BBC);
    store_a(0x18, RESULTS + 16); /* A3 and A4 */
    checkpoint_here();
}

/* A bonus that shoots bolts, until it has none left, the level is over or the bonus is. */
static void test_the_bolts(void)
{
    static const uint32_t routines[] = {0x5B7C, 0xAA22, 0xAAE6, 0xAE72, 0};
    for (uint32_t i = 0; i < 3; i++) {
        uint32_t end = 80 + rnd(300);
        begin();
        begin_tasks();
        call(0xEF80); /* AudioInit */
        spawn_recorder(0x5C84, TASKS, RESULTS);
        set_byte(Player1, 0xFF);
        set_a(0, 0xAA22);
        call(0x5DD2); /* ObjectSpawn */
        set_a0_long(OBJ_X, 100 << 16);
        set_a0_long(OBJ_Y, 100 << 16);
        set_word(FloorMap + 2 * 7, 0xFFFF);
        set_long(Player1 + P_X, 100 << 16 | 96);
        for (uint32_t turn = 0; turn < 640; turn++) {
            if (turn > 60 && !rnd(4))
                set_long(Player1 + P_X, rnd(256) << 16 | rnd(0xF0)); /* or below the level */
            if (turn == end && i)
                set_word(i == 1 ? LevelOver : ShotEpoch, 0xFFFF);
            run_tick();
        }
        compare_each("the bolts", routines);
        assert(rd16(TaskCount) == 1 && !rd8(Beams));
    }
}

/* Lifts go up, and start again once they're out at the top. The ends of the rods are often where
   one of them is, and shoot it. */
static void test_a_lift(void)
{
    static const uint32_t routines[] = {0x5508, 0x97FC, 0xA636, 0xA6AE, 0xB0E0, 0};
    for (int i = 0; i < 4; i++) {
        begin();
        set_screens();
        write_frames();
        wr32(RandomSeed, rnd(0x1000000));
        begin_tasks();
        call(0xEF80); /* AudioInit */
        spawn_recorder(0x5C84, TASKS, RESULTS);
        for (uint32_t turn = 0; turn < 400; turn++) {
            uint32_t n = rnd(2), hold = (rnd(2) ? Player1 : Player2) + P_HOLD;
            set_byte(InGame, turn % 100 < 4 ? 0 : 0xFF);
            for (uint32_t t = 0; turn % 100 == 0 && t < 2; t++) {
                set_byte(t ? Player2 : Player1, 0xFF);
                set_a(0, 0xA6AE);
                call(0x5DD2); /* ObjectSpawn */
                set_a0_word(OBJ_X, 16 * rnd(16));
                op_long(0x23C8, RESULTS + 8 + 4 * t); /* move.l A0,RESULTS+8 */
            }
            /* a VBL can come before LiftSpawn has set its record */
            for (uint32_t t = 0; turn % 100 == 1 && t < 2; t++) {
                op_long(0x2079, RESULTS + 8 + 4 * t); /* movea.l RESULTS+8,A0 */
                set_a0_long(0x16C, Lifts + 6 * t);
            }
            if (turn % 100 == 98)
                set_word(ObjectEpoch, turn);
            if (!rnd(12) && turn % 100 < 98) {
                op_long(0x2079, RESULTS + 8 + 4 * n); /* movea.l RESULTS+8,A0 */
                set_a0_word(OBJ_Y, rnd(2) ? rnd(0xF0) : rnd(8) - 16);
            }
            set_long(hold, 0);
            if (!rnd(12)) {                         /* near a lift, or not so near */
                op_long(0x23F9, Lifts + 6 * n + 2); /* move.l Lifts+2,hold */
                op((uint16_t)(hold >> 16)), op((uint16_t)hold);
                op_long(0x0679, rnd(50) - 25), op((uint16_t)hold); /* addi.w #n,hold, and Y */
                op_long(0x0679, rnd(40) - 20), op((uint16_t)(hold + 2));
            }
            op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
            set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
            call(0x5BB4); /* RunTaskListVbl, RunTaskListFrame */
            call(0x5BBC);
            store_a(0x18, RESULTS + 16); /* A3 and A4 */
            checkpoint_here();
        }
        compare_each("a lift", routines);
    }
}

/* Looks for the first object with that value at a field, and leaves it in A0. cmpi is $0C28 for a
   byte, and $0C68 for a word. If there's none, the program goes on where the caller has it, with
   wr16(skip, Code - skip) for what this returns. */
static uint32_t find_object(uint16_t cmpi, uint32_t value, uint32_t at)
{
    op_long(0x2079, TaskListVbl); /* movea.l TaskListVbl,A0 */
    op_long(0xB1FC, TaskListVbl); /* cmpa.l #TaskListVbl,A0 */
    op(0x6700), op(0);            /* beq skip */
    uint32_t skip = Code - 2;
    op(0x0C68), op(OBJ_SIZE), op(TASK_SIZE);              /* cmpi.w #OBJ_SIZE,TASK_SIZE(A0) */
    op(0x6608);                                           /* bne over the next two */
    op(cmpi), op((uint16_t)value), op((uint16_t)at);      /* cmpi #value,at(A0) */
    op(0x6704);                                           /* beq over the next two */
    op(0x2050);                                           /* movea.l (A0),A0 */
    op((uint16_t)(0x6000 | ((skip - 10 - Code) & 0xFF))); /* bra to the cmpa.l */
    return skip;
}

/* An object that has left the level is put 5 pixels to the right of it. Farther out, how long
   FloorNear takes depends on what's left in D2 (ADR 0005). */
static void keep_in_reach(void)
{
    op_long(0x2079, TaskListVbl); /* movea.l TaskListVbl,A0 */
    uint32_t loop = Code;
    op_long(0xB1FC, TaskListVbl);            /* cmpa.l #TaskListVbl,A0 */
    op(0x671A);                              /* beq to the end */
    op(0x0C68), op(OBJ_SIZE), op(TASK_SIZE); /* cmpi.w #OBJ_SIZE,TASK_SIZE(A0) */
    op(0x660E);                              /* bne over the next three */
    op(0x0C68), op(0x105), op(OBJ_X);        /* cmpi.w #$105,OBJ_X(A0) */
    op(0x6306);                              /* bls over the next one */
    set_a0_word(OBJ_X, 0x105);
    op(0x2050);                                          /* movea.l (A0),A0 */
    op((uint16_t)(0x6000 | ((loop - 2 - Code) & 0xFF))); /* bra loop */
}

/* A player at that X and Y, or at least its record. rod is where the end of its rod is, or 0. */
static void set_player(uint32_t player, uint32_t at, uint32_t rod)
{
    set_byte(player, rnd(6) ? 0xFF : 0);
    set_byte(player + P_HIT, rnd(3) ? 0xFF : 0);
    set_byte(player + P_DYING, 0);
    set_long(player + P_X, at);
    set_long(player + P_HOLD, rod);
}

/* Two bobbers go up and down until the level's end, with players close to one of them. */
static void test_a_bobber(void)
{
    static const uint32_t routines[] = {0x995C, 0xA75C, 0xA7E0, 0};
    for (int i = 0; i < 4; i++) {
        uint32_t x[2], y[2];
        begin();
        set_screens();
        write_frames();
        begin_tasks();
        spawn_recorder(0x5C84, TASKS, RESULTS);
        for (uint32_t n = 0; n < 2; n++) {
            x[n] = 16 * rnd(16), y[n] = 16 * rnd(13) + 8;
            set_a(0, 0xA75C);
            call(0x5DD2); /* ObjectSpawn */
            set_a0_long(OBJ_X, x[n] << 16);
            set_a0_long(OBJ_Y, y[n] << 16);
        }
        for (uint32_t turn = 0; turn < 300; turn++) { /* each turns around twice in that */
            uint32_t n = rnd(2);
            set_byte(InGame, turn < 4 ? 0 : 0xFF);
            if (turn == 298)
                set_word(ObjectEpoch, turn);
            set_player(rnd(2) ? Player1 : Player2, near(x[n], y[n]), 0);
            run_tick();
        }
        compare_each("a bobber", routines);
    }
}

/* The start of a round with a boss, whose bank has the frames of the first one. */
static void begin_a_boss(uint32_t bank)
{
    begin();
    set_screens();
    write_frames();
    wr32(BankPtrs + 4 * bank, rd32(BankPtrs));
    wr32(PaletteCurrent, 0x56D6);
    wr32(RandomSeed, rnd(0x1000000));
    begin_tasks();
    call(0xEF80);                   /* AudioInit */
    spawn(0x5C84, -0x7FFF, 0x551E); /* SpawnTaskVbl: TaskRender, TaskCopperSwap */
    spawn(0x5C84, 0x7FFF, 0x5556);
    spawn_recorder(0x5C84, TASKS, RESULTS);
}

/* A boss of the first stage, and minions of all banks, with players close to one of them. They're
   put into any state all the time, a boss into some of a minion's, too, and the other way around.
 */
static void test_the_first_boss(void)
{
    static const uint32_t routines[] = {0x5508, 0x6058, 0x606A, 0x670A, 0x672A,
                                        0x8104, 0x859A, 0x8926, 0x963E, 0x97FC,
                                        0x995C, 0xB0E0, 0xC736, 0xC744, 0};
    for (int i = 0; i < 40; i++) {
        uint32_t x = 128, y = 100;
        bool quiet = false; /* no rod, so a boss gets to do something */
        begin_a_boss(22);
        for (uint32_t turn = 0; turn < 240; turn++) {
            uint32_t player = rnd(2) ? Player1 : Player2, at;
            set_byte(InGame, turn % 80 < 4 ? 0 : 0xFF);
            set_a(5, PARENT);
            if (turn % 80 == 0) {
                quiet = rnd(2);
                set_byte(BossBusy, 0);
                set_byte(BossSlots, 0x77);
                set_word(EnemiesLeft, 1 + rnd(4));
                set_word(PARENT + OBJ_FRAME, 22 << 8);
                set_a(0, 0x859A);
                call(0x5DD2); /* ObjectSpawn */
                set_a0_long(OBJ_X, rnd(256) << 16);
                set_a0_long(OBJ_Y, rnd(32) << 16); /* it waits for half of that */
                set_a0_word(0x144, rnd(2));        /* OBJ_FLAGS */
            }
            if (turn % 10 == 5) {
                set_word(PARENT + OBJ_FRAME, ONE_OF(22, 23, 24, 27) << 8);
                set_a(0, 0x8926);
                call(0x5DD2); /* ObjectSpawn */
                set_a0_long(OBJ_X, (40 + rnd(176)) << 16);
                set_a0_long(OBJ_Y, (30 + rnd(176)) << 16);
                set_a0_word(0x144, rnd(2));
                set_a0_long(OBJ_DX, rnd(0x20001) - 0x10000); /* the last boss's have these */
                set_a0_long(OBJ_DY, rnd(0x20001));
            }
            if (!rnd(4)) {
                uint32_t bank = rnd(2) ? 22 : ONE_OF(23, 24, 27),
                         state = bank != 22 ? ONE_OF(0, 0, 0, 1, 9, 14, 11)
                                 : rnd(3)   ? ONE_OF(11, 11, 13, 13, 9)
                                            : ONE_OF(0, 0, 1, 2, 3, 14);
                uint32_t skip = find_object(0x0C28, bank, OBJ_FRAME);
                x = 40 + rnd(176);
                y = rnd(3) ? 16 * (1 + rnd(12)) : 20 + rnd(190);
                set_a0_long(OBJ_X, x << 16 | rnd(0x10000));
                set_a0_long(OBJ_Y, y << 16 | rnd(0x10000));
                set_a0_word(0x134, state);
                set_a0_word(0x136, rnd(3) ? ONE_OF(0x1F, 0xD, 0x11, 0x19, 1, 0) : rnd(0x30));
                set_a0_word(0x140, 1 + rnd(3)); /* hits */
                /* a minion's speed down, and in the lower half when a rod can hit a boss */
                set_a0_long(0x16C, (rnd(8) - 4) << 16 | ONE_OF(0, 0, rnd(4), rnd(0x10000)));
                wr16(skip, (uint16_t)(Code - skip));
            }
            if (!rnd(4)) /* the next number has a 0 in its lower half */
                set_long(RandomSeed, 1 + rnd(0x7FFF));
            if (!rnd(6))
                set_word(FloorMap + 2 * rnd(14), ONE_OF(0, 0xFFFF, 0xFFFF, rnd(0x10000)));
            if (!rnd(8))
                set_byte(BossBusy, rnd(3) ? 0 : 0xFF);
            if (!rnd(8))
                set_byte(BossSlots, rnd(2) ? 0 : rnd(0x100));
            if (!rnd(12))
                set_word(EnemiesLeft, 1 + rnd(12));
            at = near(x, y);
            set_player(player, at, quiet || rnd(3) ? 0 : near(x, y));
            keep_in_reach();
            set_byte(FrameSkip, rnd(5) ? 0 : 0xFF);
            if (turn % 80 == 78) { /* a boss that vanishes would wait for FrameSkip for ever */
                set_word(rnd(2) ? EnemyEpoch : ShotEpoch, turn);
                set_byte(FrameSkip, 0);
            }
            run_tick();
        }
        if (i < 6)
            compare_each("the first boss", routines);
        else
            compare("the first boss", EVERYTHING);
    }
}

/* The second stage's boss with its parts, its spout and the minions that come out of that, and
   players with a rod where it can be hit. In every second round it does all of that by itself. In
   the others, it's put into any state all the time. */
static void test_the_second_boss(void)
{
    static const uint32_t routines[] = {0x5508, 0x6058, 0x606A, 0x670A, 0x672A, 0x8104,
                                        0x8122, 0x8380, 0x847E, 0x8926, 0x97FC, 0};
    for (int i = 0; i < 40; i++) {
        bool alone = i % 2;
        uint32_t x = 0xE0, y = 200, turns = alone ? 240 : 80; /* for each boss */
        begin_a_boss(23);
        for (uint32_t turn = 0; turn < 240; turn++) {
            uint32_t tick = turn % turns;
            set_byte(InGame, tick < 4 ? 0 : 0xFF);
            if (tick == 0) {
                set_word(EnemiesLeft, 1 + rnd(4));
                set_word(PARENT + OBJ_FRAME, 23 << 8);
                set_a(5, PARENT);
                set_a(0, 0x8122);
                call(0x5DD2); /* ObjectSpawn */
            }
            if (tick == 6) {                         /* it waits for 150 */
                op_long(0x06B9, rnd(2) ? 150 : 140); /* addi.l #n,FrameCount */
                op(FrameCount >> 16), op((uint16_t)FrameCount);
            }
            if (!rnd(alone ? 40 : 4)) {
                uint32_t skip = find_object(0x0C68, 0xFFFE, TASK_PRIO); /* only the boss has that */
                if (!alone) {
                    x = 0x20 + 0x40 * rnd(4);
                    y = rnd(4) ? 0x70 + rnd(0x70) : 0xD8 + rnd(0x40);
                    set_a0_long(OBJ_X, x << 16 | rnd(0x10000));
                    set_a0_long(OBJ_Y, y << 16 | rnd(0x10000));
                    set_a0_word(0x134, ONE_OF(11, 11, 11, 1, 2, 9, 0));
                    set_byte(BossMiddle, rnd(2) ? 0xFF : 0);
                    set_word(BossRise, rnd(5));
                }
                set_a0_word(0x136, rnd(2) ? rnd(3) : rnd(0x30));
                set_a0_word(0x140, 1 + rnd(3)); /* hits */
                set_a0_word(0x16E, rnd(3) ? 0 : rnd(10));
                wr16(skip, (uint16_t)(Code - skip));
            }
            if (!rnd(4)) /* the next number has a 0 in its lower half */
                set_long(RandomSeed, 1 + rnd(0x7FFF));
            if (!rnd(6))
                set_word(FloorMap + 2 * rnd(14), ONE_OF(0, 0xFFFF, 0xFFFF, rnd(0x10000)));
            if (!rnd(20))
                set_word(BossMinions, rnd(10));
            uint32_t player = rnd(2) ? Player1 : Player2, at = near(x, y),
                     side = x + ONE_OF(0x30, 0x29, (uint32_t)-0x30, (uint32_t)-0x29);
            set_player(player, at, rnd(3) ? 0 : near(side, y));
            keep_in_reach();
            set_byte(FrameSkip, rnd(5) ? 0 : 0xFF);
            if (tick == turns - 2) { /* as with the first one */
                set_word(EnemyEpoch, turn);
                set_byte(FrameSkip, 0);
            }
            run_tick();
        }
        if (i < 4)
            compare_each("the second boss", routines);
        else
            compare("the second boss", EVERYTHING);
    }
}

/* The third stage's boss with its arms, eyes and mouth, the minions that come out of that, and
   players who touch it or have a rod there. In every second round, it comes in from not far above
   its place, and only gets a push now and then. In the others, it's put into any state at any
   height all the time. Its task writes its Y back after each wait, so only a DY gets it there, and
   all else is for the tick after that. */
static void test_the_third_boss(void)
{
    static const uint32_t routines[] = {0x5508, 0x5B7C, 0x5B88, 0x6058, 0x606A, 0x7B02, 0x7EB4,
                                        0x7EFC, 0x7FA0, 0x8026, 0x8104, 0x97FC, 0x995C, 0};
    for (int i = 0; i < 20; i++) {
        bool alone = i % 2, there = false;
        uint32_t x = 0x80, y = 100, turns = alone ? 240 : 80; /* for each boss */
        begin_a_boss(24);
        for (uint32_t turn = 0; turn < 240; turn++) {
            uint32_t tick = turn % turns, skip;
            set_byte(InGame, tick < 4 ? 0 : 0xFF);
            if (tick == 0) { /* the last one may still wait, to see whether it was the last enemy */
                set_word(EnemiesLeft, rnd(2) ? 0 : 1 + rnd(4));
                set_word(PARENT + OBJ_FRAME, 24 << 8);
                set_a(5, PARENT);
                set_a(0, 0x7B02);
                call(0x5DD2); /* ObjectSpawn */
            }
            if (tick == 6) {                         /* it waits for 150 */
                op_long(0x06B9, rnd(2) ? 150 : 140); /* addi.l #n,FrameCount */
                op(FrameCount >> 16), op((uint16_t)FrameCount);
            }
            if (there || (tick > 6 && alone && !rnd(40))) {
                skip = find_object(0x0C68, 0xFF, TASK_PRIO); /* only the boss has that */
                if (!alone) {
                    x = 0x20 + rnd(0xC0);
                    set_a0_long(OBJ_X, x << 16 | rnd(0x10000));
                    set_a0_long(OBJ_DX, rnd(4) ? rnd(0x30000) - 0x18000 : 0);
                    set_a0_long(OBJ_DY, rnd(2) ? 0xFFFF0000 + rnd(0x10000) : rnd(0x20000));
                    set_a0_word(0x134, ONE_OF(1, 1, 1, 2, 2, 7, 7, 9, 9, 11, 11, 14, 0));
                    set_a0_long(0x170, ONE_OF(0, 0x800, (uint32_t)-0x800)); /* its pull */
                } else if (there) {
                    set_a0_long(OBJ_DY, 0);
                    set_a0_word(0x134, 14);
                }
                there = false;
                set_a0_word(0x136, ONE_OF(0, 1, 2, rnd(0x30)));
                set_a0_word(0x140, 1 + rnd(3)); /* hits */
                set_a0_word(0x16E, rnd(3) ? 0 : rnd(10));
                wr16(skip, (uint16_t)(Code - skip));
            } else if (alone ? tick == 20 : tick > 6 && !rnd(3)) {
                if (!alone)
                    y = ONE_OF(rnd(0x20), 0x20 + rnd(0x50), 0x6E, 0x90 + rnd(16), 0x1F0, 0xFFFF);
                there = true;
                skip = find_object(0x0C68, 0xFF, TASK_PRIO);
                op_long(0x203C, y << 16 | rnd(0x10000)); /* move.l #y,D0 */
                op(0x90A8), op(OBJ_Y);                   /* sub.l OBJ_Y(A0),D0 */
                op(0x2140), op(OBJ_DY);                  /* move.l D0,OBJ_DY(A0) */
                set_a0_word(0x134, 2);
                wr16(skip, (uint16_t)(Code - skip));
            }
            if (tick > 8 && !rnd(8)) { /* the mouth, which is before the minions in the list */
                skip = find_object(0x0C68, 24 << 8 | 2, OBJ_FRAME);
                set_a0_word(0x136, ONE_OF(1, 2, 6, 0x10, 0x15));
                wr16(skip, (uint16_t)(Code - skip));
            }
            if (!rnd(4)) /* with the first one, the next number has a 0 in its lower half */
                set_long(RandomSeed, ONE_OF(1 + rnd(0x7FFF), rnd(0x10000) << 16 | rnd(0x10000)));
            if (!rnd(10))
                set_word(QuakeY, rnd(9) - 4); /* always 0 in the game */
            if (!rnd(10))
                set_word(EnemiesLeft, rnd(2));
            if (!rnd(6))
                set_word(FloorMap + 2 * rnd(14), ONE_OF(0, 0xFFFF, 0xFFFF, rnd(0x10000)));
            set_player(rnd(2) ? Player1 : Player2, near(x, y), rnd(3) ? 0 : near(x, y));
            keep_in_reach();
            set_byte(FrameSkip, rnd(5) ? 0 : 0xFF);
            if (tick == turns - 2) {
                set_word(EnemiesLeft, 1 + rnd(2));
                set_word(EnemyEpoch, turn);
            }
            run_tick();
        }
        if (i < 4)
            compare_each("the third boss", routines);
        else
            compare("the third boss", EVERYTHING);
    }
}

/* The last stage's boss until it's beaten for the first time, when it lets out its next form, and
   players who touch it or have a rod there. In every second round it jumps by itself, and only gets
   a push now and then. In the others, it's put into any state at any place all the time. */
static void test_the_last_boss(void)
{
    static const uint32_t routines[] = {0x5508, 0x5B88, 0x6058, 0x6B5C, 0x8104,
                                        0x97FC, 0x995C, 0xBEEA, 0};
    for (int i = 0; i < 20; i++) {
        bool alone = i % 2;
        uint32_t x = 0x88, y = 0x60, turns = alone ? 240 : 80; /* for each boss */
        begin_a_boss(25);
        for (uint32_t turn = 0; turn < 240; turn++) {
            uint32_t tick = turn % turns;
            set_byte(InGame, tick < 4 ? 0 : 0xFF);
            if (tick == 0) {
                set_word(EnemiesLeft, 1 + rnd(4));
                set_word(PARENT + OBJ_FRAME, 25 << 8);
                set_a(5, PARENT);
                set_a(0, 0x6B5C);
                call(0x5DD2); /* ObjectSpawn */
            }
            if (tick == 6) {                         /* it waits for 150 */
                op_long(0x06B9, rnd(2) ? 150 : 140); /* addi.l #n,FrameCount */
                op(FrameCount >> 16), op((uint16_t)FrameCount);
            }
            if (tick > 6 && !rnd(alone ? 40 : 4)) {
                uint32_t skip = find_object(0x0C68, 0x80, 0x16C); /* only the boss has that */
                if (!alone) {
                    x = rnd(0x100);
                    y = ONE_OF(0x20 + rnd(0xA0), 0xB8 + rnd(16));
                    set_a0_long(OBJ_X, x << 16 | rnd(0x10000));
                    set_a0_long(OBJ_Y, y << 16 | rnd(0x10000));
                    set_a0_long(OBJ_DX, rnd(0x20001) - 0x10000);
                    set_a0_long(OBJ_DY, rnd(0xC0000) - 0x80000);
                    set_a0_word(0x134, ONE_OF(1, 1, 1, 2, 2, 2, 9, 14, 0));
                }
                set_a0_word(0x136, rnd(2) ? rnd(3) : rnd(0x30));
                set_a0_word(0x140, 1 + rnd(3)); /* hits */
                set_a0_word(0x16E, rnd(3) ? 0 : rnd(10));
                wr16(skip, (uint16_t)(Code - skip));
            }
            set_player(rnd(2) ? Player1 : Player2, near(x, y), rnd(3) ? 0 : near(x, y));
            set_byte(FrameSkip, rnd(5) ? 0 : 0xFF);
            if (tick == turns - 2)
                set_word(EnemyEpoch, turn);
            run_tick();
        }
        if (i < 4)
            compare_each("the last boss", routines);
        else
            compare("the last boss", EVERYTHING);
    }
}

/* The four that have a program of their own go on there, and wait for the level to start. */
static void test_a_boss(void)
{
    for (uint32_t boss = 0x16; boss <= 0x19; boss++) {
        begin();
        begin_tasks();
        set_word(PARENT + OBJ_FRAME, boss << 8);
        set_a(5, PARENT);
        set_a(0, 0x8D2A);
        call(0x5DD2); /* ObjectSpawn */
        for (int turn = 0; turn < 3; turn++) {
            call(0x5BB4); /* RunTaskListVbl */
            checkpoint_here();
        }
        compare("a boss", 0x8D2A);
        assert(rd16(TaskCount) == 1);
    }
}

/* A track with any commands in any order, but for the end. A loop has a note, or it would take too
   long. */
static uint32_t write_track(uint32_t at)
{
    uint32_t start = at;
    for (uint32_t n = rnd(6) ? 0 : 24; n; n--, at += 2)
        wr16(at, 0x8001); /* more loops than there is room for: that ends it, too */
    for (uint32_t n = 10 + rnd(40); n; n--) {
        uint32_t what = rnd(rnd(4) ? 0x27 : 0x80);
        if (what < 0x13) {
            wr8(at++, (uint8_t)(rnd(4) ? 0x18 + rnd(0x40) : 0)); /* a note, or a rest */
            wr8(at++, (uint8_t)(1 + rnd(4)));
        } else if (what == 0x13 || what == 0x14) {
            wr32(at, 0x80012001 + (rnd(3) << 16)); /* a loop, with a note */
            wr16(at += 4, rnd(8) ? 0x8100 : 0x8001);
            at += 2;
        } else {
            wr8(at++, (uint8_t)(0x80 + what - 0x12)); /* $83 on */
            wr8(at++, (uint8_t)(rnd(3) ? rnd(rnd(2) ? 16 : 256) : 0));
        }
    }
    if (!rnd(3)) {
        wr16(at, 0x8100); /* a loop's end without a loop: that ends it, too */
        at += 2;
    }
    wr16(at, 0x8200);
    return start;
}

/* Songs start, fade out and are off, and other sounds take their channels. Each byte for the sound
   chip is a checkpoint. */
static void test_the_music(void)
{
    static const uint32_t routines[] = {0xEFF2, 0xF078, 0xF210, 0xFD0A, 0xFF6A, 0xFFCC, 0x101A6, 0};
    for (int i = 0; i < 24; i++) {
        begin();
        for (uint32_t t = 0; i % 2 && t < 40; t++)
            wr32(SongTable + 4 * t, write_track(PICTURE + 0x200 * t));
        begin_tasks();
        call(0xEF80); /* AudioInit */
        set_word(SongRequest, rnd(10));
        spawn(0x5C84, 0, 0xFD0A); /* SpawnTaskVbl */
        spawn_recorder(0x5C84, TASKS, RESULTS);
        for (int turn = 0; turn < 90; turn++) {
            if (!rnd(8))
                set_word(SongRequest, rnd(10));
            if (!rnd(8))
                set_word(MusicVolume, rnd(201));
            if (!rnd(8))
                set_byte(MusicOff, rnd(2) ? 0xFF : 0);
            if (!rnd(8))
                set_word(AudioChannels + 14 * rnd(3), 0x8001);
            if (!rnd(12)) { /* a voice that is over, when its track would go on */
                uint32_t voice = MusicVoices + 0xC2 * rnd(4);
                set_byte(voice, 0);
                set_word(voice + 8, 1);
            }
            set_word(VblCount, (uint32_t)turn);
            set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
            call(0x5BB4); /* RunTaskListVbl */
            checkpoint_here();
        }
        if (i < 8)
            compare_each("the music", routines);
        else
            compare("the music", EVERYTHING);
    }
}

/* What no song has, too. */
static void test_a_voice(void)
{
    static const uint32_t routines[] = {0xFF6A, 0xFFCC, 0x101A6, 0};
    for (int i = 0; i < 300; i++) {
        uint32_t voice = MusicVoices + 0xC2 * rnd(4), channel = AudioChannels + 14 * rnd(3);
        begin();
        call(0xEF80);
        set_word(channel, 5);
        wr8(voice, rnd(8) ? 0xFF : 0);
        wr8(voice + 1, rnd(3) ? 0xFF : 0); /* vibrato */
        wr8(voice + 5, rnd(2) ? 0xFF : 0); /* an octave up, every other frame */
        wr16(voice + 8, (uint16_t)rnd(8));
        wr16(voice + 0x94, (uint16_t)(rnd(8) ? (0x18 + rnd(0x40)) << 8 : 0));
        wr16(voice + 0x96, (uint16_t)(rnd(4) << 8));
        wr16(voice + 0x98, (uint16_t)rnd(rnd(4) ? 0x41 : 0x100));
        wr16(voice + 0x9A, (uint16_t)rnd(4));
        wr16(voice + 0x9C, rnd(8) ? 5 : 4);
        wr16(voice + 0xA0, (uint16_t)rnd(8));
        wr16(voice + 0xA2, (uint16_t)(rnd(0x200) - 0x100));
        wr16(voice + 0xA4, (uint16_t)rnd(8));
        wr16(voice + 0xA6, (uint16_t)(rnd(2) * rnd(4)));
        wr16(voice + 0xA8, (uint16_t)(rnd(0x200) - 0x100));
        wr16(voice + 0xAA, (uint16_t)(1 + rnd(2)));
        wr16(voice + 0xAC, (uint16_t)(rnd(0x400) - 0x200));
        wr16(voice + 0xAE, (uint16_t)rnd(rnd(4) ? 4 : 256)); /* a shift */
        wr16(voice + 0xB0, (uint16_t)rnd(16));
        wr16(voice + 0xB2, (uint16_t)rnd(8));
        wr16(voice + 0xB4, (uint16_t)rnd(0x50));
        wr32(voice + 0xB6, rnd(8) ? channel : 0);
        wr16(MusicVolume, (uint16_t)rnd(rnd(4) ? 201 : 0x10000));
        wr16(VblCount, (uint16_t)rnd(2));
        set_a(0, voice), set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
        call(ONE_OF(0xFF6A, 0xFFCC, 0xFFCC, 0x101A6));
        op_long(0x23CB, RESULTS); /* move.l A3,RESULTS, and A4 */
        op_long(0x23CC, RESULTS + 4);
        compare_each("a voice", routines);
    }
}

/* A channel for a sound of any priority, and then a note and a volume. */
static void test_a_channel(void)
{
    static const uint32_t routines[] = {0xEFF2, 0xF078, 0xF210, 0};
    for (int i = 0; i < 300; i++) {
        begin();
        call(0xEF80);
        for (uint32_t c = 0; c < 3; c++) {
            set_word(AudioChannels + 14 * c, rnd(3));
            set_word(AudioChannels + 14 * c + 2, rnd(rnd(4) ? 4 : 0x10000));
        }
        set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
        set_d(0, rnd(rnd(4) ? 4 : 0x10000)), set_d(1, rnd(0x10000));
        call(0xEFF2);             /* ChannelAlloc */
        op_long(0x56F9, RESULTS); /* sne RESULTS */
        op_long(0x23C9, RESULTS + 4);
        op_long(0x23CB, RESULTS + 8); /* move.l A3,RESULTS+8, and A4 */
        op_long(0x23CC, RESULTS + 12);
        set_a(4, rnd(0x80000));
        set_a(1, AudioChannels + 14 * rnd(3));
        set_d(0, rnd(rnd(4) ? 0x800 : 0x10000));
        call(0xF078); /* ChannelNoteSet */
        op_long(0x23CC, RESULTS + 16);
        set_a(4, rnd(0x80000));
        set_d(0, rnd(16));
        call(0xF210); /* ChannelVolumeSet */
        op_long(0x23CC, RESULTS + 20);
        compare_each("a channel", routines);
        assert(rd8(RESULTS) == (rd32(RESULTS + 4) ? 0xFF : 0));
    }
}

/* Any sound at any time, and now and then one that there isn't. Each goes on until it's over, or
   its channel is somebody else's. A sound also lets a VBL in, if nothing else keeps it out. */
static void test_the_sounds(void)
{
    static const uint32_t routines[] = {0x5CA8, 0xEEF4, 0xEF64, 0xEF68, 0xEF78, 0xEFDE,
                                        0xEFF2, 0xF078, 0xF210, 0xF236, 0xF24C, 0xF278,
                                        0xF2A4, 0xF2CC, 0xF306, 0xF346, 0xF380, 0xF3BC,
                                        0xF3E8, 0xF41E, 0xF44C, 0xF478, 0xF4A8, 0};
    LastFrame = 20;
    for (int i = 0; i < 4; i++) {
        begin();
        begin_tasks();
        call(0xEF80); /* AudioInit */
        for (int turn = 0; turn < 200; turn++) {
            set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
            if (!rnd(5)) {
                set_word(IntsOffNest, rnd(2));
                set_d(1, rnd(4) ? rnd(13) : rnd(15));
                call(0xEEF4);             /* PlaySfx */
                store_d(1, RESULTS + 24); /* D0, which BossHitFlash's caller uses */
                interrupts(0x2700);
                store_a(0x18, RESULTS); /* A3 and A4 */
                set_word(IntsOffNest, 1);
            }
            if (!rnd(12)) /* another owner, and another priority */
                set_word(AudioChannels + 14 * rnd(3), rnd(0x10000));
            if (!rnd(12)) /* often too high for a sound */
                set_word(AudioChannels + 14 * rnd(3) + 2, rnd(400));
            call(0x5BBC); /* RunTaskListFrame */
            store_a(0x18, RESULTS + 8);
            checkpoint_here();
        }
        set_byte(RESULTS + 16, 1);
        compare_each("the sounds", routines);
        assert(rd8(RESULTS + 16)); /* it got through in time */
    }
    LastFrame = 2;
}

/* What else the start of the game sets up. */
static void test_the_start(void)
{
    static const uint32_t routines[] = {0x5A74, 0x5C66, 0x5C84, 0x6906, 0xBCAE,
                                        0xD830, 0xD972, 0xEF80, 0xEFDE, 0};
    begin();
    for (uint32_t a = AudioChannels; a < PsgMixer + 2; a++)
        wr8(a, (uint8_t)rnd(256));
    for (uint32_t a = Player1; a < Player2 + 0x50; a++)
        wr8(a, (uint8_t)rnd(256));
    for (uint32_t a = CopperListA; a < BlitSource; a += 0x26A)
        wr32(a, rnd(0x80000));
    wr16(IntsOffNest, 1);
    interrupts(0x2700);
    add_heap(HEAP, HEAP_SIZE);
    call(0x5C1E); /* TaskListsInit */
    call(0x6906); /* TileMasksBuild */
    set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
    call(0xBCAE);                  /* PlayersInit */
    op_long(0x23CB, RESULTS + 12); /* move.l A3,RESULTS+12, and A4 */
    op_long(0x23CC, RESULTS + 16);
    set_a(0, 0x1234);
    set_d(0, 5);
    set_d(1, 0x120);
    call(0x5C66);                 /* SpawnTaskVblRetry */
    op_long(0x56F9, RESULTS);     /* sne RESULTS */
    op_long(0x23C8, RESULTS + 4); /* move.l A0,RESULTS+4 */
    call(0xD830);                 /* TextInit */
    call(0xD972);                 /* TextToLists */
    call(0xEF80);                 /* AudioInit */
    for (uint32_t i = 0; i < 3; i++) {
        set_word(AudioChannels + 14 * i, rnd(0x10000));
        set_word(AudioChannels + 14 * i + 2, rnd(0x10000));
        set_a(1, AudioChannels + 14 * i);
        call(0xEFDE);                 /* ChannelStop */
        op_long(0x23CC, RESULTS + 8); /* move.l A4,RESULTS+8 */
    }
    compare_each("the start", routines);
}

/* A load that's over at once. */
static int64_t no_wait(void) { return Clock; }

/* Every pack on the disk but the main program, from there to memory, and then what isn't one. */
#define PACK_COUNT 45
static void test_the_packs(void)
{
    static const uint32_t routines[] = {0xF4EA, 0xF4FE, 0xFA22, 0xFB8E, 0};
    LoadEndHook = no_wait;
    for (uint32_t pack = 0; pack < PACK_COUNT; pack++) {
        begin();
        for (uint32_t a = HEAP; a < HEAP + HEAP_SIZE; a += 2)
            wr16(a, (uint16_t)rnd(0x10000));
        interrupts(
            0x2700); /* a VBL between two instructions that share a cycle would take one more */
        set_d(1, 0), set_d(2, 0), set_d(0, pack);
        call(0xFB8E); /* PackLookup */
        store_d(7, RESULTS);
        set_a(0, HEAP), set_d(3, 0);
        call(0xF4EA); /* DiskReadRetry */
        store_d(1, RESULTS + 12);
        checkpoint_here();
        for (uint32_t i = 0; i < 2; i++) {
            set_a(0, HEAP + 0x100 * i); /* at $100 there's none any more */
            call(0xFA22);               /* Unpack */
            store_d(1, RESULTS + 16 + 4 * i);
            call(0xF4FE); /* DiskMotorOff, which only does it once */
            checkpoint_here();
        }
        if (pack % 16 == 1)
            compare_each("the packs", routines);
        else
            compare("the packs", EVERYTHING);
        uint32_t more = rd32(RESULTS + 16) - rd32(RESULTS); /* the table leaves out up to 2 bytes */
        assert(Count == 4 && (more == 0 || more == 2) && !rd32(RESULTS + 20));
    }
    LoadEndHook = NULL;
}

/* These two need most of the memory, and what they find goes after it. */
#define BIG_HEAP 0x18000
#define FOUND 0x5F000

/* A frame of more than two words in a row, in a bank that's loaded. */
static bool has_a_wide_mirror(void)
{
    for (uint32_t bank = 0; bank < 32; bank++)
        for (uint32_t n = 0, at = rd32(BankPtrs + 4 * bank); at && n < 32; n++) {
            uint32_t frame = rd32(at + 4 * n);
            if (frame && rd16(frame + F_WORDS) > 2 && rd32(frame + F_MIRROR) != frame)
                return true;
        }
    return false;
}

/* Banks come and go, and their frames are looked up and mirrored, as they are and as BankMirror
   does it. Bank $17 is always the first one: it has wide frames, and BankLoadPending mirrors them.
   With those, the small heap has less than 64 KB left, so all banks go in the next turn. It has
   room for all of the others together. */
static void test_the_banks(void)
{
    static const uint32_t routines[] = {0x5B24, 0xBF16, 0xBF38, 0xBF44, 0xBF50,
                                        0xBF76, 0xBFBC, 0xC12C, 0xC148, 0xC3E4,
                                        0xCBFC, 0xF4EA, 0xFA22, 0xFB8E, 0};
    LoadEndHook = no_wait;
    for (int i = 0; i < 4; i++) {
        begin();
        wr16(IntsOffNest, 1); /* no VBL gets in */
        interrupts(0x2700);
        add_heap(BIG_HEAP, i % 2 ? 0x20000 : 0x40000);
        for (int turn = 0; turn < 4; turn++) {
            uint32_t found = FOUND + 0x40 * (uint32_t)turn;
            if (i % 2 && turn == 1)
                set_word(BankRefs + 2 * 0x17, 0);
            for (uint32_t n = 0; n < 2; n++) {
                uint32_t bank = turn || n ? ONE_OF(0, 1, 4, 0xF, 0x11, 0x14, 0x1A) : 0x17;
                set_d(0, bank);
                call(0xBF38); /* BankRef */
                if (turn && rnd(2)) {
                    set_word(BankRefs + 2 * bank, 1);
                    set_d(0, bank);
                    call(0xBF44); /* BankUnref */
                }
            }
            if (i < 3)        /* at last, BankLoadPending has to see to the room by itself */
                call(0xBF76); /* BankFreeUnused */
            checkpoint_here();
            call(0xBFBC);           /* BankLoadPending */
            op_long(0x23CB, found); /* move.l A3,found, and A4 */
            op_long(0x23CC, found + 4);
            checkpoint_here();
            for (uint32_t n = 0; n < 6; n++) {
                set_d(0, rnd(0x10000));
                call(0xBF16); /* BankFrame */
                op(0x57F9);   /* seq found+8+n */
                op((found + 8 + n) >> 16), op((uint16_t)(found + 8 + n));
                op(0x670C);                          /* beq over the next two */
                call(0xC148);                        /* FrameMirrorGet */
                op_long(0x23C8, found + 16 + 4 * n); /* move.l A0,found+16+4n */
            }
            store_a(0x18, found + 0x28); /* A3 and A4 */
            set_d(0, rnd(32));
            call(0xC12C); /* BankMirror */
            checkpoint_here();
        }
        compare_each("the banks", routines);
        assert(Count == 13);
        if (i % 2) /* the border shows it */
            assert(Io[IO_PALETTE] == 0x0F && Io[IO_PALETTE + 1] == 0x0F);
        else
            assert(has_a_wide_mirror());
    }
    LoadEndHook = NULL;
}

#define FIRST_MAPS 0x1C /* the packs with maps are this one and the next eight */

/* Maps are freed when others are wanted, and those are loaded. */
static void test_the_maps(void)
{
    static const uint32_t routines[] = {0x6A14, 0x6A24, 0};
    LoadEndHook = no_wait;
    for (int i = 0; i < 20; i++) {
        uint32_t pack = FIRST_MAPS + rnd(9);
        begin();
        wr16(IntsOffNest, 1); /* no VBL gets in */
        interrupts(0x2700);
        add_heap(BIG_HEAP, 0x40000);
        set_d(0, rd32(PackTable + 8 * pack + 4) + 0x110);
        call(0x5A74);                /* AllocMemWait */
        op_long(0x23C8, MapPackPtr); /* move.l A0,MapPackPtr */
        set_word(MapPackLoaded, rnd(4) ? pack : 0);
        set_word(MapPackWanted, rnd(3) ? rnd(4) ? FIRST_MAPS + rnd(9) : 0 : pack);
        call(0x6A14); /* MapPackFreeStale */
        checkpoint_here();
        call(0x6A24); /* MapPackLoadPending */
        compare_each("the maps", routines);
    }
    LoadEndHook = NULL;
}

/* The screens and a big heap for what shows pictures, and then the tasks that draw and the one at
   TASK, which is the program's own. */
#define TASK 0x70000
#define PICTURES_HEAP 0x28000
#define RESULTS_OF_STEPS (TASK + 0x2000)
static void begin_pictures(void)
{
    Code = PROGRAM + 10;
    wr16(IntsOffNest, 1); /* no VBL gets in */
    interrupts(0x2700);
    add_heap(BIG_HEAP, PICTURES_HEAP);
    call(0x5C1E);                   /* TaskListsInit */
    spawn(0x5C84, -0x7FFF, 0x551E); /* SpawnTaskVbl: TaskRender, TaskCopperSwap */
    spawn(0x5C84, 0x7FFF, 0x5556);
    spawn(0x5C60, 0, TASK); /* SpawnTaskMain */
    spawn_recorder(0x5C60, TASK + 0x1000, TASK + 0x2000);
}

/* Some frames go by, and then it's every task's turn. */
static void some_frames(void)
{
    op_long(0x06B9, 1 + rnd(9)); /* addi.l #n,FrameCount */
    op(FrameCount >> 16), op((uint16_t)FrameCount);
    set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
    call(0x5BB4); /* RunTaskListVbl, RunTaskListMain */
    call(0x5BAC);
    checkpoint_here();
}

/* Tiles over any map, with and without a place in the queues. The one below 0 is the map alone. */
static void test_TileDraw(void)
{
    for (int i = 0; i < 100; i++) {
        begin();
        set_screens();
        wr32(LevelMap, PICTURE + rnd(0x1000));
        wr32(MapTiles, PICTURE + 0x18000);
        wr32(TileMasks, PICTURE + 2 * rnd(0x1000));
        wr16(IntsOffNest, (uint16_t)rnd(2));
        for (uint32_t n = 0; n < 8; n++) {
            set_d(0, rnd(16));
            set_d(1, 1 + rnd(12));
            set_d(2, rnd(5) ? rnd(25) : 0xFFFF);
            set_d(7, rnd(2) ? 0xFF : 0);
            call(0xCA3E);
            store_a(0x18, RESULTS + 8 * n); /* A3 and A4 */
        }
        compare("TileDraw", 0xCA3E);
    }
}

/* Each level as LevelPlay sets it up, one step at a time, with its own map and any random seed.
   Then some flowers move, and some of them have been picked. */
static void test_the_levels(void)
{
    static const uint32_t routines[] = {0x5508, 0x6786, 0x67BE, 0x6832, 0x686C, 0x6A24, 0x6A58,
                                        0x6A74, 0x6AE6, 0xC996, 0xCA04, 0xCA3E, 0};
    static const uint32_t steps[] = {0xC996, 0x6A58, 0x6A74, 0x6AE6,
                                     0x67BE, 0x6786, 0x6832, 0x686C};
    static const uint16_t firsts[] = {0, 2, 10, 20, 30, 40}; /* the first level of each pack */
    LoadEndHook = no_wait;
    for (uint32_t level = 0, pack = 0; level < 40; level++) {
        begin();
        set_screens();
        if (level % 2) /* all of the map's drawing is done twice, or once */
            wr32(BlitSource2, Screen);
        pack += level == firsts[pack + 1];
        wr16(LevelIndex, (uint16_t)level);
        wr32(LevelRecord, 0x31D2 + 0x74 * level);
        wr16(MapPackWanted, (uint16_t)(FIRST_MAPS + pack));
        wr32(RandomSeed, rnd(0x1000000));
        memset(ram + TASK, 0, 0x200);
        Code = PROGRAM + 10;
        wr16(IntsOffNest, 1); /* no VBL gets in */
        interrupts(0x2700);
        add_heap(BIG_HEAP, PICTURES_HEAP);
        call(0x5C1E); /* TaskListsInit */
        call(0x6906); /* TileMasksBuild */
        set_a(5, TASK);
        call(0x6A24);             /* MapPackLoadPending */
        op_long(0x2079, MapMaps); /* movea.l MapMaps,A0 */
        op(0x41E8);               /* lea map(A0),A0 */
        op((uint16_t)(0xE0 * (level - firsts[pack])));
        op_long(0x23C8, LevelMap); /* move.l A0,LevelMap */
        for (uint32_t n = 0; n < sizeof steps / sizeof *steps; n++) {
            checkpoint_here();
            call(steps[n]);
            store_a(0x18, RESULTS_OF_STEPS + 8 * n); /* A3 and A4 */
        }
        for (uint32_t n = 0; n < 32; n++) {
            if (n == 24)
                set_word(FlowerMap + 2 * rnd(13), 0);
            set_word(PictureCount + 2, rnd(0x10000));
            call(0xCA04); /* FlowersAnimate */
            store_a(0x18, RESULTS_OF_STEPS + 0x80 + 8 * n);
        }
        compare_each("the levels", routines);
        assert(rd16(EnemiesLeft) > 0 && rd16(FlowerCount) == 16);
    }
    LoadEndHook = NULL;
}

/* The title, and all pictures of the story. Fire, a player or AttractAbort cuts them short, but not
   in every fourth round. A few frames pass at a time. */
static void test_the_title_and_the_story(void)
{
    static const uint32_t routines[] = {0x5166, 0xE554, 0xE560, 0xE5BC, 0xE6BE, 0xE72A, 0xE73A, 0};
    LoadEndHook = no_wait;
    for (uint32_t i = 0; i < 6; i++) {
        begin();
        set_screens();
        Code = TASK;
        call(0xE522); /* TitlePictureLoad, AttractTitle, TitlePictureFree */
        call(0xE560);
        call(0xE554);
        set_byte(Player1, i % 4 == 1 ? 0xFF : 0); /* then there is no picture */
        set_d(0, i % 6);
        call(0xE6BE); /* PictureLoad, PictureShow, PictureFree */
        call(0xE73A);
        call(0xE72A);
        set_byte(AbortOnFire, 0xFF);
        set_d(0, (i + 1) % 6);
        call(0x5166);            /* PictureScreen */
        op_long(0x4EF9, 0x5BD0); /* jmp TaskExit */
        begin_pictures();
        for (int turn = 0; turn < (i % 4 ? 500 : 1500); turn++) {
            if (i % 4) {
                set_byte(JoyPort1 + 1, rnd(20) ? 0 : 0x80);
                set_byte(AttractAbort, rnd(40) ? 0 : 0xFF);
                set_byte(Player2, rnd(20) ? 0 : 0xFF);
            }
            some_frames();
        }
        compare_each("the title and the story", routines);
        assert(rd16(TaskCount) == 3); /* it got to its end */
    }
    LoadEndHook = NULL;
}

/* The table of high scores and its three walkers, a frame at a time: with Space, without it, and
   then cut short by a key or a player, or with the table that's there while a name is typed. */
#define SCORES (TASK + 0x3000)
#define FRAMES_LEFT (TASK + 0x3200)
static void test_the_high_scores(void)
{
    static const uint32_t routines[] = {0xDAD8, 0xDD1C, 0xDFEC, 0xE032, 0xE060, 0xE08A, 0};
    for (uint32_t i = 0; i < 5; i++) {
        begin();
        set_screens();
        write_frames();
        for (uint32_t n = 0; n < 11; n++) { /* the list itself, and ten entries */
            uint32_t entry = n ? SCORES + 0x18 * n : HiScoreList;
            wr32(entry, n < 10 ? SCORES + 0x18 * (n + 1) : HiScoreList);
            if (!n)
                continue;
            for (uint32_t c = 0; c < 10; c++)
                wr8(entry + 8 + c, (uint8_t)(c < 8 ? 'A' + rnd(26) : 0));
            wr32(entry + 0x12, rnd(1000000)), wr16(entry + 0x16, (uint16_t)rnd(40));
        }
        Code = TASK;
        set_byte(Player1, 0xFF);
        call(0xDAD8); /* HiScoreShow, but not with a player */
        set_byte(Player1, 0);
        call(0xDAD8);
        if (i > 1)
            call(ONE_OF(0xDAD8, 0xDD1C)); /* HiScoreShow, HiScoreTable */
        op_long(0x4EF9, 0x5BD0);          /* jmp TaskExit */
        begin_pictures();
        set_word(LastKeyCode, i % 2 ? 0 : 0x39);
        for (int turn = 0; turn < (i < 2 ? 1 : 80); turn++) {
            if (i > 1) {
                set_byte(AttractAbort, rnd(25) ? 0 : 0xFF);
                set_byte(Player2, rnd(25) ? 0 : 0xFF);
                set_byte(EntryRunning, rnd(2) ? 0 : 0xFF);
                if (!rnd(30))
                    set_word(ObjectEpoch, rnd(0x10000));
            }
            set_word(FRAMES_LEFT, i < 2 ? 900 : 1 + rnd(rnd(4) ? 12 : 200));
            uint32_t loop = Code;
            op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
            set_a(3, rnd(0x80000)), set_a(4, rnd(0x80000));
            call(0x5BB4); /* RunTaskListVbl, RunTaskListMain */
            call(0x5BAC);
            checkpoint_here();
            op_long(0x5379, FRAMES_LEFT);                        /* subq.w #1,FRAMES_LEFT */
            op((uint16_t)(0x6600 | ((loop - Code - 2) & 0xFF))); /* bne */
        }
        compare_each("the high scores", routines);
        assert(i > 1 || rd16(TaskCount) == 3); /* it got to its end */
    }
}

/* The end of a game: who gets into the table types a name, both at once if it's two, and then the
   disk has it, where it's loaded from again. They go around the end of the letters once, and
   sometimes player 1 takes the one that ends the name. Then they fire or hold a direction for a
   while, and in the end AttractAbort is set until they're through. */
static void test_the_names(void)
{
    static const uint32_t routines[] = {0xDB2A, 0xDBEE, 0xDE64, 0xDE6A, 0};
    /* down, down, up, and then down and fire */
    static const uint8_t first[] = {4, 0, 4, 0, 1, 0, 4, 0, 0x80, 0};
    LoadEndHook = no_wait;
    for (uint32_t i = 0; i < 8; i++) {
        uint32_t left[2] = {0};
        begin();
        set_screens();
        wr16(LevelIndex, (uint16_t)rnd(40));
        wr32(Player1 + P_JOY, JoyPort1), wr32(Player2 + P_JOY, JoyPort0);
        for (uint32_t p = 0; p < 2; p++) { /* first neither gets in, and then only one of them */
            uint32_t score = ONE_OF(10000 * (1 + rnd(11)), 10000 + rnd(120000), 10000 + rnd(10000));
            wr32((p ? Player2 : Player1) + P_HISCORE, i == 0 || i == p + 1 ? rnd(10000) : score);
        }
        wr8(HiScoreReset, 0xFF);
        Code = TASK;
        call(0xDA6C); /* HiScoreInit: ten entries, from 100,000 to 10,000, also on the disk */
        call(0xDBEE); /* GameOver */
        set_byte(HiScoreReset, 0);
        call(0xDA6C);            /* and what the disk has now */
        op_long(0x4EF9, 0x5BD0); /* jmp TaskExit */
        begin_pictures();
        for (uint32_t turn = 0; turn < 700; turn++) {
            for (uint32_t p = 0; p < 2; p++) {
                uint32_t joy = (p ? JoyPort0 : JoyPort1) + 1,
                         from = 230 + 5 * (i % 2 && !p ? 10 : 6);
                if (turn >= 230 && turn < from) { /* the table is there */
                    if (turn % 5 == 0)
                        set_byte(joy, first[(turn - 230) / 5]);
                } else if (turn == 640) {
                    set_byte(joy, 0);
                } else if (turn >= from && turn < 640 && !left[p]--) {
                    left[p] = rnd(rnd(5) ? 9 : 60);
                    set_byte(joy, ONE_OF(0, 1, 4, 1, 4, 0x80, 0x80, 0x82));
                }
            }
            if (turn > 640 || !rnd(300))
                set_byte(AttractAbort, 0xFF);
            some_frames();
        }
        compare_each("the names", routines);
        assert(rd16(TaskCount) == 3); /* it got to its end */
    }
    LoadEndHook = NULL;
}

/* Demos and games, with two players. After some levels there's a picture of the story, or a boss.
   The enemies are there, but they don't count, so TaskLevelEnd ends each level by itself. And
   sometimes somebody has all of EXTRA. */
static void test_the_games(void)
{
    static const uint32_t routines[] = {0x501A, 0x508A, 0x5132, 0x5166, 0x518A, 0x52CA,
                                        0x52E2, 0x52FE, 0x54A2, 0x55EE, 0x57C2, 0x58A8,
                                        0x686C, 0x6A08, 0x6A0E, 0x6A24, 0xA2B2, 0xA2EC,
                                        0xA310, 0xBD76, 0xCA3E, 0xCB56, 0xE1E8, 0};
    LoadEndHook = no_wait;
    for (uint32_t i = 0; i < 8; i++) {
        begin();
        set_screens();
        Code = TASK;
        set_byte(Player1, 0xFF);
        call(0x501A); /* RunDemo, but not with a player */
        set_byte(Player1, 0);
        for (int n = 0; n < 3; n++)
            call(rnd(2) ? 0x501A : 0x508A); /* RunDemo, PlayGame */
        op_long(0x4EF9, 0x5BD0);            /* jmp TaskExit */
        wr16(DemoIndex, (uint16_t)rnd(4));
        begin_pictures();
        call(0xBCAE); /* PlayersInit */
        call(0x6906); /* TileMasksBuild */
        set_byte(HudOn, 0xFF);
        for (int turn = 0; turn < 500; turn++) {
            set_word(EnemiesLeft, 0);
            set_byte(JoyPort1 + 1, rnd(12) ? rnd(16) : 0x80);
            set_byte(JoyPort0 + 1, rnd(12) ? rnd(16) : 0x80);
            set_byte(GameWon, rnd(4) ? 0 : 0xFF);
            if (!rnd(12)) { /* the end of a life */
                set_word(PlayerEpoch, (uint32_t)turn);
                set_long((rnd(2) ? Player1 : Player2) + P_SCORE, rnd(100000));
            }
            if (!rnd(20)) /* the level is over, or the boss is beaten */
                set_byte(LevelOver, 0xFF);
            if (!rnd(40)) /* often one with something after it */
                set_word(LevelIndex, rnd(4) ? ONE_OF(1, 9, 13, 19, 29, 39) : rnd(39));
            if (!rnd(40)) /* only one is left */
                set_byte(rnd(2) ? Player1 : Player2, 0);
            if (!rnd(12)) /* the last letter of EXTRA */
                set_byte((rnd(2) ? Player1 : Player2) + P_EXTRA, rnd(2) ? 0x1F : 0xF);
            some_frames();
        }
        if (i < 3)
            compare_each("the games", routines);
        else
            compare("the games", EVERYTHING);
    }
    LoadEndHook = NULL;
}

/* A player who joins in the load of that number. */
#define LOADS (FOUND + 4)
static uint32_t JoinsIn, Joins;
static int64_t someone_joins(void)
{
    wr32(LOADS, rd32(LOADS) + 1);
    if (rd32(LOADS) == JoinsIn)
        wr8(Joins, 0xFF);
    return Clock;
}

/* The high scores, from the disk or after Del, and then Attract with somebody who is there already,
   or who joins in the load of bank 2 or in the title picture's. */
static void test_the_first_loads(void)
{
    static const uint32_t routines[] = {0x4FAE, 0x5122, 0xDA6C, 0xE522, 0};
    LoadEndHook = someone_joins;
    for (int i = 0; i < 6; i++) {
        begin();
        wr16(IntsOffNest, 1); /* no VBL gets in */
        interrupts(0x2700);
        add_heap(BIG_HEAP, 0x40000);
        for (uint32_t a = 0; a < SECTOR_SIZE; a++)
            disk[HISCORE_SECTOR * SECTOR_SIZE + a] = (uint8_t)rnd(256);
        set_byte(HiScoreReset, i % 2 ? 0xFF : 0);
        call(0xDA6C); /* HiScoreInit, with one load or save */
        checkpoint_here();
        JoinsIn = 1 + (uint32_t)i / 2;
        Joins = rnd(2) ? Player1 : Player2;
        call(0x5122);           /* AnyPlayerActive */
        op_long(0x56F9, FOUND); /* sne FOUND */
        call(0x4FAE);           /* Attract */
        checkpoint_here();
        compare_each("the first loads", routines);
        assert(Count == 3 && rd32(LOADS) == (i < 2 ? 1 : 4));
    }
    LoadEndHook = NULL;
}

/* The first load is a checkpoint, and doesn't end. */
static int64_t at_a_load(void)
{
    check(0, 0);
    return INT64_MAX;
}

/* What never returns: the game from its entry point to the first load, in which every task waits.
 */
static void test_from_the_entry_point(void)
{
    static const uint32_t routines[] = {0x4EB4, 0x4EFE, 0x4F04, 0x5718, 0};
    Entry = 0x4EB4;
    LastFrame = 10;
    LoadEndHook = at_a_load;
    memcpy(Before, Image, sizeof Before);
    run_in_c();
    for (const uint32_t *r = routines; *r; r++)
        compare_with_c("from the entry point", *r);
    compare_with_c("from the entry point", EVERYTHING);
    assert(Load.on && Count == 4); /* the three channels are off, too */
    LoadEndHook = NULL;
    Entry = PROGRAM;
    LastFrame = 2;
}

/* The stacks count here, and so does what the scheduler leaves in registers. Tasks of each kind of
   wait are in each list. */
static void test_the_scheduler(void)
{
    static const uint32_t spawns[] = {0x5C60, 0x5C84, 0x5CA8};
    for (int i = 0; i < 50; i++) {
        uint32_t entries[5];
        begin();
        Code = TASKS;
        for (int kind = 0; kind < 5; kind++) {
            entries[kind] = Code;
            if (kind == 4) { /* it ends */
                call(0x5BFA);
                call(0x5BFA);
                op_long(0x4EF9, 0x5BD0); /* jmp TaskExit */
                continue;
            }
            if (kind == 3) { /* and this one spawns some of those */
                set_a(0, entries[2] + 0x100);
                set_d(0, rnd(5));
                set_d(1, 0x116);
                call(spawns[rnd(3)]);
                op_long(0x56F9, RESULTS + 16); /* sne RESULTS+16 */
                op_long(0x23C8, RESULTS + 20); /* move.l A0,RESULTS+20 */
                op_long(0x23C9, RESULTS + 24); /* and A1 */
                op_long(0x23CA, RESULTS + 28); /* and A2 */
            }
            set_d(0, 1 + rnd(4));
            call(kind == 0   ? 0x5BFA
                 : kind == 2 ? 0x5C12
                             : 0x5BFC); /* WaitFrame, YieldN, WaitTicks */
            /* move.l D0,RESULTS, or A5: YieldN has D0 from the last task */
            op_long(kind == 2 ? 0x23CD : 0x23C0, RESULTS + 4 * (uint32_t)kind);
            op((uint16_t)(0x6000 | ((entries[kind] - Code - 2) & 0xFF)));
        }
        Code = entries[2] + 0x100;
        call(0x5BFA);
        call(0x5BFA);
        op_long(0x4EF9, 0x5BD0);

        Code = PROGRAM + 10; /* after begin's */
        wr32(FrameCount, 0xFFFE);
        wr16(IntsOffNest, 1);
        interrupts(0x2700);
        add_heap(HEAP, HEAP_SIZE);
        call(0x5C1E); /* TaskListsInit */
        for (int t = 0; t < 12; t++) {
            set_a(0, entries[rnd(5)]);
            set_d(0, rnd(8) - 4);
            set_d(1, 0x116); /* one size, so that ended tasks' stacks are where new ones are */
            call(spawns[rnd(3)]);
        }
        for (int turn = 0; turn < 30; turn++) {
            if (rnd(3))
                op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
            call(0x5BAC);
            call(0x5BB4);
            call(0x5BBC);
            checkpoint_here();
        }
        Exact = true;
        compare("the scheduler", EVERYTHING);
        Exact = false;
    }
}

/* A task gets what it needs from the scheduler in C, also if the original has spawned it. */
static void test_a_spawn_can_be_left_to_the_original(void)
{
    static const struct {
        const char *name;
        uint32_t spawn, run;
    } lists[] = {{"SpawnTaskMain", 0x5C60, 0x5BAC},
                 {"SpawnTaskVbl", 0x5C84, 0x5BB4},
                 {"SpawnTaskFrame", 0x5CA8, 0x5BBC}};
    for (int i = 0; i < 3; i++) {
        begin();
        Code = TASKS;
        wr32(RESULTS, 0);
        op_long(0x52B9, RESULTS); /* addq.l #1,RESULTS */
        call(0x5BC4);
        op_long(0x52B9, RESULTS);
        op_long(0x4EF9, 0x5BD0); /* jmp TaskExit */
        Code = PROGRAM + 10;     /* after begin's */
        wr16(IntsOffNest, 1);
        interrupts(0x2700);
        add_heap(HEAP, HEAP_SIZE);
        call(0x5C1E); /* TaskListsInit */
        set_a(0, TASKS);
        set_d(0, 0);
        set_d(1, 0x116);
        call(lists[i].spawn);
        call(lists[i].run);
        checkpoint_here();
        call(lists[i].run);
        compare(lists[i].name, lists[i].spawn);
        assert(rd32(RESULTS) == 2 && rd16(TaskCount) == 0);
    }
}

/* Something that changes while a task runs: the byte at addr, once it's that frame. */
typedef struct {
    uint16_t frame;
    uint32_t addr;
    uint8_t v;
} change;

/* An object's task from its start to its end, with a step in each frame from the given one on. */
static void compare_task(const char *name, uint32_t entry, uint16_t frame, bool mirrored, change a,
                         change b)
{
    memset(ram + PARENT, 0, 0x200);
    wr32(FrameCount, frame);
    wr16(IntsOffNest, 1); /* no VBL gets in */
    interrupts(0x2700);
    add_heap(HEAP, HEAP_SIZE);
    call(0x5C1E); /* TaskListsInit */
    set_a(5, PARENT);
    set_a(0, entry);
    call(0x5DD2);                 /* ObjectSpawn */
    op_long(0x2079, TaskListVbl); /* movea.l TaskListVbl,A0 */
    op(0x117C);                   /* move.b #mirrored,OBJ_FLAGS(A0) */
    op(mirrored);
    op(OBJ_FLAGS);
    uint32_t loop = Code;
    op_long(0x52B9, FrameCount); /* addq.l #1,FrameCount */
    for (const change *c = &a; c; c = c == &a ? &b : NULL) {
        op(0x0C79); /* cmpi.w #frame,FrameCount+2 */
        op_long(c->frame, FrameCount + 2);
        op(0x6608); /* bne over the next one */
        op(0x13FC); /* move.b #v,addr */
        op_long(c->v, c->addr);
    }
    call(0x5BB4); /* RunTaskListVbl */
    checkpoint_here();
    op_long(0x4A79, TaskCount); /* tst.w TaskCount */
    op(0x6600);                 /* bne loop */
    op((uint16_t)(loop - Code));
    compare(name, entry);
}

/* It ends in its 4,500th frame, or before, when all objects have to. */
static void test_TaskHurry(void)
{
    for (int i = 0; i < 6; i++) {
        uint16_t from = (uint16_t)(2 + rnd(98));
        begin();
        wr8(HurryPaused, 1);
        compare_task("TaskHurry", 0xA50C, 0, false, (change){from, HurryPaused, 0},
                     (change){(uint16_t)(i ? 100 + rnd(4600) : 0xFFFF), ObjectEpoch + 1, 0x55});
        assert(rd16(TaskCount) == 0 && rd8(HurryOn) == (Count > 3000 + from ? 0xFF : 0));
    }
}

/* It ends 50 frames after the last enemy, or 200 with a bonus out, or at once. */
static void test_TaskLevelEnd(void)
{
    for (int i = 0; i < 100; i++) {
        uint16_t from = (uint16_t)(2 + rnd(20));
        uint32_t what = ONE_OF(ObjectEpoch + 1, BonusesOut + 1, DemoMode, GameQuit, LevelOver);
        begin();
        wr16(EnemiesLeft, 1);
        wr16(BonusesOut, (uint16_t)rnd(2));
        compare_task("TaskLevelEnd", 0xA552, 0, false, (change){from, EnemiesLeft + 1, 0},
                     (change){(uint16_t)(2 + rnd(rnd(2) ? 60 : 250)), what, (uint8_t)rnd(3)});
        assert(rd16(TaskCount) == 0 && (rd8(LevelOver) || what == ObjectEpoch + 1));
    }
}

/* It turns to the other side in the frames that $2000 divides. */
static void test_TaskLoading(void)
{
    for (int i = 0; i < 100; i++) {
        uint16_t from = (uint16_t)(0x1FF0 + rnd(12));
        begin();
        wr8(FrameSkip, 1);
        wr8(Player1, (uint8_t)rnd(2));
        wr8(Player1 + P_BANK, 1);
        wr8(Player2, (uint8_t)rnd(2));
        wr8(Player2 + P_BANK, 2);
        compare_task("TaskLoading", 0x5914, from, rnd(2), (change){0, 0, 0},
                     (change){(uint16_t)(from + 2 + rnd(60)), LevelCount + 1, 0x55});
        assert(rd16(TaskCount) == 0);
    }
}

/* It ends while it still falls, which takes 40 frames from the top, or after that. */
static void test_TaskWalkDrop(void)
{
    for (int i = 0; i < 40; i++) {
        begin();
        compare_task("TaskWalkDrop", 0xDFEC, 0, false, (change){0, 0, 0},
                     (change){(uint16_t)(2 + rnd(80)), ObjectEpoch + 1, 0x55});
        assert(rd16(TaskCount) == 0);
    }
}

/* A letter of EXTRA falls to a floor and changes, until a player takes it or it's over. Now and
   then it's the last one that the player needs. A player comes to each once it has landed, with one
   missing: at random places, most seeds never get to the last one. */
static void test_a_letter(void)
{
    static const uint32_t routines[] = {0x5508, 0x999A, 0xAF3E, 0xB0E0, 0};
    uint32_t last = 0;
    for (uint32_t i = 0; i < 6; i++) {
        uint32_t floor = 0, x[3] = {0};
        begin();
        wr32(RandomSeed, rnd(0x1000000));
        set_screens();
        write_frames();
        begin_tasks();
        call(0xEF80); /* AudioInit */
        spawn_recorder(0x5C84, TASKS, RESULTS);
        for (uint32_t turn = 0; turn < 600; turn++) {
            uint32_t player = rnd(2) ? Player1 : Player2, phase = turn % 150;
            if (phase == 0) {
                floor = 4 + rnd(9);
                for (uint32_t row = 0; row < 14; row++)
                    set_word(FloorMap + 2 * row, row == floor ? 0xFFFF : 0);
                set_a(5, PARENT);
                for (int n = 0; n < 3; n++) {
                    set_a(0, 0xAF3E);
                    call(0x5DD2); /* ObjectSpawn */
                    x[n] = rnd(256);
                    set_a0_long(OBJ_X, x[n] << 16);
                    set_a0_long(OBJ_Y, (16 * floor + 10 - rnd(50)) << 16);
                }
            }
            if (!rnd(4)) {
                set_byte(player, rnd(4) ? 0xFF : 0);
                set_long(player + P_X, rnd(256) << 16 | rnd(0xC0));
            }
            if (!rnd(8))
                set_byte(player + P_EXTRA, rnd(2) ? 0 : 0x1F & ~(1 << rnd(5)));
            if (phase >= 70 && phase % 30 == 10) {
                set_byte(player, 0xFF);
                set_byte(player + P_EXTRA, 0x1F & ~(1 << rnd(5)));
                set_long(player + P_X, x[(phase - 70) / 30] << 16 | (16 * floor - 16));
            }
            if (!rnd(i & 1 ? 50 : 500)) /* over early, or it gets to change */
                set_word(ShotEpoch, turn);
            run_tick();
        }
        compare_each("a letter", routines);
        last += rd8(GameQuit) == 0xFF && rd16(EnemyEpoch);
    }
    assert(last);
}

/* The scene for all five letters, from its start to its end. Fire cuts it short, but not in the
   first round, and in some of them its objects end early. */
static void test_the_extra_bonus(void)
{
    static const uint32_t routines[] = {0x64EE, 0xE1B6, 0xE1E8, 0xE370, 0xE37A,
                                        0xE384, 0xE38E, 0xE398, 0xE452, 0};
    LoadEndHook = no_wait;
    for (uint32_t i = 0; i < 4; i++) {
        uint32_t player = i % 2 ? Player2 : Player1;
        begin();
        set_screens();
        wr32(Player1 + P_JOY, JoyPort1), wr32(Player2 + P_JOY, JoyPort0);
        wr32(player + P_NAME, i % 2 ? 0xED7C : 0xED66);
        wr16(player + P_LIVES, 2);
        wr32(player + P_SCORE, 12340);
        wr8(AbortOnFire, 0xFF);
        Code = TASK;
        set_a(4, player);
        call(0xE1E8);
        op_long(0x4EF9, 0x5BD0); /* jmp TaskExit */
        begin_pictures();
        for (uint32_t turn = 0; turn < 1100; turn++) {
            if (i)
                set_byte(JoyPort1 + 1, rnd(30) ? 0 : 0x80);
            if (i > 1 && !rnd(300))
                set_word(ObjectEpoch, 0x100 + turn);
            run_tick();
            call(0x5BAC); /* RunTaskListMain */
        }
        compare_each("the EXTRA bonus", routines);
        /* it got to its end, and all the letters are used up */
        assert(rd16(TaskCount) == 3 && !rd16(BankRefs + 2 * 0x10) && !rd8(player + P_EXTRA));
        assert(rd16(player + P_LIVES) == 3 && rd32(player + P_SCORE) == 22340);
    }
    LoadEndHook = NULL;
}

/* The time after the last flower is (70 - level) * 16 ticks, or until the level is over. There's
   none once the enemies hurry, or if none is left. */
static void test_TaskFlowersAll(void)
{
    for (uint32_t i = 0; i < 16; i++) {
        uint32_t level = rnd(40), ticks = 40 + 16 * (70 - level) + 50;
        bool cut = i % 4 == 1;
        begin();
        wr16(LevelIndex, (uint16_t)level);
        wr16(EnemiesLeft, i % 8 != 2);
        wr8(HurryOn, i % 8 == 6 ? 0xFF : 0);
        wr16(SongLevel, 5);
        compare_task(
            "TaskFlowersAll", 0xA466, 0, false, (change){0, 0, 0},
            (change){(uint16_t)(cut ? 2 + rnd(ticks - 2) : 0xFFFF), ObjectEpoch + 1, 0x55});
        compare_with_c("TaskFlowersMessage1", 0xA4DE);
        compare_with_c("TaskFlowersMessage2", 0xA4E6);
        compare_with_c("TaskFlowersAll", EVERYTHING);
        assert(rd16(TaskCount) == 0 && !rd8(ObjectsFrozen));
        if (i % 4 == 2)
            assert(Count < 5 && !rd8(HurryPaused) && !rd16(ShotEpoch));
        else if (!cut)
            assert(Count >= (int)ticks && Count < (int)ticks + 5 && !rd8(HurryPaused) &&
                   rd16(ShotEpoch) == 2 && rd16(SongRequest) == 5);
    }
}

/* The bonuses that shoot or fly off, one in each round, until all of it is gone. There are walls
   for the balls, and a hit now and then, which makes a place free. */
static void test_what_bonuses_shoot(void)
{
    static const uint32_t bonuses[] = {0xA92A, 0xAB48, 0xACA0, 0xADB0};
    static const uint32_t routines[] = {0xA92A, 0xAB48, 0xABB4, 0xACA0, 0xAD4C, 0xADB0, 0xAE28, 0};
    for (uint32_t i = 0; i < 12; i++) {
        uint32_t end = 80 + rnd(200), ground = i % 4 ? 14 : 13; /* only TaskBonusBall has one */
        begin();
        wr32(RandomSeed, rnd(0x1000000));
        begin_tasks();
        call(0xEF80); /* AudioInit */
        spawn_recorder(0x5C84, TASKS, RESULTS);
        set_byte(Player1, 0xFF);
        set_a(0, bonuses[i % 4]);
        call(0x5DD2); /* ObjectSpawn */
        set_a0_long(OBJ_X, 100 << 16);
        set_a0_long(OBJ_Y, 100 << 16);
        for (uint32_t row = 0; row < 14; row++)
            set_word(FloorMap + 2 * row, row == 7 ? 0xFFFF : 0);
        set_long(Player1 + P_X, 100 << 16 | 96);
        for (uint32_t turn = 0; turn < 400; turn++) {
            /* the player has it by now. Without any walls, the balls get to the level's edges */
            for (uint32_t row = 0; turn == 60 && row < 14; row++)
                set_word(FloorMap + 2 * row, row == ground     ? 0xFFFF
                                             : i < 4 || rnd(3) ? 0
                                                               : rnd(0x10000));
            if (i >= 4 && turn > 60 && !rnd(20))
                set_long(Beams + 10 + 4 * rnd(4), 0);
            if (i >= 8 && turn == end)
                set_word(ShotEpoch, 0xFFFF);
            run_tick();
        }
        compare_each("what bonuses shoot", routines);
        assert(rd16(TaskCount) == 1 && !rd8(Beams));
    }
}

/* Points rise, and fall to a floor until a player takes them or they're over. */
static void test_the_points(void)
{
    static const uint32_t routines[] = {0x5B88, 0x999A, 0xB03E, 0xB0E0, 0};
    for (uint32_t i = 0; i < 5; i++) {
        uint32_t floor = 0, x[3] = {0};
        begin();
        set_screens();
        write_frames();
        begin_tasks();
        call(0xEF80); /* AudioInit */
        spawn_recorder(0x5C84, TASKS, RESULTS);
        set_a(5, PARENT);
        if (!i) { /* only the first ones, and they rise into a player */
            set_a(0, 0xB03E);
            call(0x5DD2); /* ObjectSpawn */
            set_a0_long(OBJ_X, 100 << 16);
            set_a0_long(OBJ_Y, 100 << 16);
            set_byte(Player1, 0xFF);
            set_long(Player1 + P_X, 100 << 16 | 75);
        }
        for (uint32_t turn = 0; turn < 400; turn++) {
            uint32_t player = rnd(2) ? Player1 : Player2, phase = turn % 100;
            if (i && phase == 0) {
                floor = 4 + rnd(9);
                for (uint32_t row = 0; row < 14; row++)
                    set_word(FloorMap + 2 * row, row == floor ? 0xFFFF : 0);
                for (int n = 0; n < 3; n++) {
                    set_a(0, 0xB03E);
                    call(0x5DD2); /* ObjectSpawn */
                    x[n] = rnd(256);
                    set_a0_long(OBJ_X, x[n] << 16);
                    set_a0_long(OBJ_Y, (16 * floor + 10 - rnd(50)) << 16);
                }
            }
            if (i && !rnd(20)) {
                set_byte(player, rnd(4) ? 0xFF : 0);
                set_long(player + P_X, x[rnd(3)] << 16 | (16 * floor - 20 + rnd(9)));
            }
            if (i && !rnd(i & 1 ? 50 : 500)) /* over early, or they get to fall */
                set_word(ShotEpoch, turn);
            if (i && !rnd(200)) /* a new level */
                set_word(PointsCount, 0);
            run_tick();
        }
        compare_each("the points", routines);
        if (!i) /* taken in each of the last 11 steps up, and once after them */
            assert(rd32(Player1 + P_SCORE) == 12 * 500 && rd16(PointsCount) == 1);
    }
}

/* The last boss's next three forms, each from its start, with the parts that show it changing, what
   goes with it and what that shoots, and players who touch it or have a rod there. In every second
   round it moves by itself, and only gets a push now and then. In the others, it's put into any
   state at any place all the time. The fourth form's end, which Boss19Beaten lets out, comes with
   them, too. Now and then there's no channel for the sound of a hit, and then its spark has another
   priority. */
static void test_the_last_boss_changes(void)
{
    static const uint32_t routines[] = {0x6D92, 0x6DA2, 0x6E38, 0x6E9C, 0x6EEE, 0x71B4, 0x722C,
                                        0x7494, 0x74EC, 0x75D8, 0x76A0, 0x7828, 0x789A, 0x796E,
                                        0x7A5A, 0x8104, 0xBEEA, 0xBF00, 0xEEF4, 0};
    static const struct {
        uint32_t entry, x, y, pose;
    } forms[] = {{0x6EEE, 0x88, 0x20, 9}, {0x722C, 0x80, 0x90, 10}, {0x76A0, 0x80, 0x70, 11}};
    uint32_t sparks = 0;
    for (int i = 0; i < 48; i++) {
        bool alone = i % 2;
        uint32_t form = 2 + i / 2 % 3, turns = alone ? 240 : 60;
        uint32_t x = forms[form - 2].x, y = forms[form - 2].y;
        begin_a_boss(25);
        wr32(BankPtrs + 4 * 27, rd32(BankPtrs)); /* what it shoots */
        uint32_t program = Code;
        Code = TASKS + 0x40;           /* a task before a spark in the list, but after one */
        op_long(0x23D5, RESULTS + 24); /* without that priority. It keeps what comes next: */
        call(0x5BC4);                  /* move.l (A5),RESULTS+24, and Yield */
        op_long(0x4EF9, TASKS + 0x40);
        Code = program;
        spawn(0x5C84, 100, TASKS + 0x40);
        for (uint32_t turn = 0; turn < 240; turn++) {
            uint32_t tick = turn % turns;
            if (tick == 0) {
                uint32_t from = near(x, y);
                set_word(EnemiesLeft, 1 + rnd(4));
                set_word(PARENT + OBJ_FRAME, 25 << 8);
                set_word(BossPose, forms[form - 2].pose);
                set_long(BossAt, from);
                set_a(5, PARENT);
                set_a(0, forms[form - 2].entry);
                call(0x5DD2); /* ObjectSpawn */
                set_a0_word(OBJ_X, from >> 16);
                set_a0_word(OBJ_Y, from & 0xFFFF);
                set_a0_word(0x170, 0x1919); /* how it's found */
                set_a(5, PARENT);
                call(0x6E38); /* Boss19Parts */
            }
            if (turn == 60 && !rnd(3)) {
                set_a(5, PARENT);
                call(0x6D92); /* Boss19Beaten */
            }
            if (tick > 2 && (alone ? tick == 30 || !rnd(40) : !rnd(4))) {
                uint32_t skip = find_object(0x0C68, 0x1919, 0x170);
                if (!alone) {
                    x = ONE_OF(rnd(0x100), rnd(0x100), rnd(16), 0xF0 + rnd(16));
                    y = ONE_OF(rnd(0xC0), 0x4E + rnd(4), 0xA9 + rnd(4));
                    set_a0_long(OBJ_X, x << 16 | rnd(0x10000));
                    set_a0_long(OBJ_Y, y << 16 | rnd(0x10000));
                    set_a0_long(OBJ_DX, rnd(0x40001) - 0x20000);
                    set_a0_long(OBJ_DY, rnd(0x60000) - 0x40000);
                    set_a0_word(0x134, form == 2   ? ONE_OF(1, 1, 1, 1, 2, 2, 2, 9, 14, 0)
                                       : form == 3 ? ONE_OF(11, 11, 11, 12, 12, 9, 14, 0)
                                                   : ONE_OF(11, 11, 11, 11, 11, 9, 14, 0));
                }
                set_a0_word(0x136, ONE_OF(rnd(3), rnd(3), rnd(0x62), 0x149 + rnd(4)));
                /* hits. In some rounds it has too many to be beaten */
                set_a0_word(0x140, i & 8 ? 40 : 1 + rnd(rnd(2) ? 2 : 8));
                set_a0_word(0x16E, rnd(3) ? 0 : rnd(10));
                wr16(skip, (uint16_t)(Code - skip));
            }
            if (form > 2 && !rnd(12)) { /* something of it, close to what that does next */
                enum { HAND, MOUTH, EYES, FIREBALL } part = form == 3 ? HAND : MOUTH + rnd(3);
                const uint32_t frames[] = {25 << 8 | ONE_OF(0x10, 0x13), 25 << 8 | 0x17,
                                           25 << 8 | 0x1B, 27 << 8 | (6 + rnd(3))};
                uint32_t skip = find_object(0x0C68, frames[part], OBJ_FRAME);
                if (part == HAND) {
                    set_a0_word(0x16C, ONE_OF(1, 0x1F, 0x1F, 0x47));
                } else if (part == MOUTH) {
                    set_a0_word(0x16C, ONE_OF(1, 0x47, 0x47, 0x51, 0x6F, 0x8D));
                } else if (part == EYES) {
                    set_a0_word(0x136, ONE_OF(1, 0x18, 0x22));
                } else { /* it lands, going either way */
                    set_a0_long(OBJ_Y, (0xC4 + rnd(8)) << 16);
                    set_a0_long(OBJ_DX, rnd(0x20001) - 0x10000);
                }
                wr16(skip, (uint16_t)(Code - skip));
            }
            if (form == 4 && !rnd(60)) { /* it waits for 500 once it's beaten */
                op_long(0x06B9, 500);    /* addi.l #500,FrameCount */
                op(FrameCount >> 16), op((uint16_t)FrameCount);
            }
            if (!rnd(4)) /* the next number has a 0 in its lower half: the third form goes away */
                set_long(RandomSeed, 1 + rnd(0x7FFF));
            for (uint32_t n = 0, v = rnd(2) ? 0 : 0xFFFF; n < 3 && turn % 10 == 0; n++)
                set_word(AudioChannels + 14 * n + 2, v); /* their priorities */
            set_player(rnd(2) ? Player1 : Player2, near(x, y), rnd(3) ? 0 : near(x, y));
            keep_in_reach();
            /* Eyes that still wait for the change once their time is over would then wait for
               FrameSkip for ever. So there's none after the first time's end. */
            set_byte(FrameSkip, rnd(5) || (form > 2 && turn >= turns - 2) ? 0 : 0xFF);
            if (tick == turns - 2) { /* as with the first one: the fourth form can be there, too */
                set_word(EnemyEpoch, turn);
                set_word(ObjectEpoch, turn);
                set_byte(FrameSkip, 0);
            }
            run_tick();
        }
        if (i < 6)
            compare_each("the last boss changes", routines);
        else
            compare("the last boss changes", EVERYTHING);
        /* what's left of them: no other object has that frame and that priority */
        for (uint32_t a = HEAP; a < HEAP + HEAP_SIZE; a += 8)
            sparks += rd16(a + TASK_SIZE) == OBJ_SIZE && !rd16(a + TASK_PRIO) &&
                      rd16(a + OBJ_FRAME) == (25 << 8 | 11);
    }
    assert(sparks);
}

/* The last boss changes once more, falls and lies there, or its time is over before that. */
static void test_TaskBoss19Fall(void)
{
    for (int i = 0; i < 12; i++) {
        begin();
        wr16(EnemiesLeft, 2);
        wr16(SongRequest, 7);
        compare_task("TaskBoss19Fall", 0x6DA2, 0, false, (change){0, 0, 0},
                     (change){(uint16_t)(i ? 2 + rnd(700) : 0xFFFF), ObjectEpoch + 1, 0x55});
        compare_with_c("Boss19Parts", 0x6E38);
        compare_with_c("TaskBoss19Part", 0x6E9C);
        compare_with_c("TaskBoss19Fall", EVERYTHING);
        assert(rd16(TaskCount) == 0 && rd16(EnemiesLeft) == 1 && !rd16(SongRequest));
        assert(i || Count > 560);
    }
}

/* Each test starts its random numbers with one that gets it to all of its code, whatever ran before
   it. With some others, the two can also be 4 cycles apart: where a VBL comes between two
   instructions that fit together (ADR 0008), C has it a little earlier. */
static const struct {
    void (*run)(void);
    uint32_t seed;
} Tests[] = {
    {test_memory, 0},
    {test_memory_runs_out, 0x623ABB69},
    {test_PaletteSet, 0x623ABB69},
    {test_the_screens, 0x0A92571A},
    {test_a_VBL_in_BlitQueueWait, 0x03C75C6C},
    {test_the_render_tasks, 0x03C75C6C},
    {test_the_text, 0x322DB0E3},
    {test_PictureBlit, 0xCF8F3EC9},
    {test_LinesCopy, 0x28B5BAA6},
    {test_the_objects, 0x5DA11ECF},
    {test_RandomNext, 0x2535B05A},
    {test_ObjectExit, 0xEA5985D8},
    {test_the_waits, 0x1F839D20},
    {test_the_HUD, 0x0FC8F7FC},
    {test_the_player, 0x85808E8F},
    {test_the_player_object, 0x4ABDF2DB},
    {test_an_enemy, 0x52FD1122},
    {test_EnemyThink, 0xC2640666},
    {test_the_throws, 0x7343C0C4},
    {test_a_bonus, 0x05C08575},
    {test_the_bolts, 0x56B21ED9},
    {test_a_lift, 0x22C45219},
    {test_a_bobber, 0x1F3E0B1E},
    {test_a_boss, 0xA77E3C54},
    {test_the_first_boss, 0xA77E3C54},
    {test_the_second_boss, 0x7BCCFED9},
    {test_the_third_boss, 0x75B44E15},
    {test_the_last_boss, 0x9F9260DD},
    {test_the_music, 0x3ABD188B},
    {test_a_voice, 0x46A9D757},
    {test_a_channel, 0xCB69344F},
    {test_the_sounds, 0xB9FF1BBF},
    {test_the_start, 0xAF722875},
    {test_the_packs, 0x33FF2F08},
    {test_the_banks, 0xE24FAF08},
    {test_the_maps, 0x743E73DC},
    {test_TileDraw, 0x8F220860},
    {test_the_levels, 0xD6453950},
    {test_the_title_and_the_story, 0xFCEAA3E0},
    {test_the_high_scores, 0x5E459988},
    {test_the_names, 0xC401CC40},
    {test_the_games, 0xDD6D19E0},
    {test_the_first_loads, 0x8E5E5A96},
    {test_from_the_entry_point, 0xC0CAB4EC},
    {test_the_scheduler, 0xC0CAB4EC},
    {test_the_interrupts, 0x88267A3C},
    {test_a_spawn_can_be_left_to_the_original, 0x564D0622},
    {test_SpriteDraw32, 0x564D0622},
    {test_SpriteDraw16, 0xBA5A156A},
    {test_SpriteDrawWide, 0x188F49B2},
    {test_TaskHurry, 0xB92AC2FA},
    {test_TaskLevelEnd, 0xA6BB6373},
    {test_TaskLoading, 0xD80376CB},
    {test_TaskWalkDrop, 0x0039131F},
    {test_CirclePoint, 0xD03C8EC7},
    {test_TaskFlowersAll, 0xB8F7059F},
    {test_a_letter, 0x33858C53},
    {test_the_extra_bonus, 0x90C51326},
    {test_what_bonuses_shoot, 0x5917EE32},
    {test_the_points, 0x54B6CC12},
    {test_the_last_boss_changes, 0x38E4BE6B},
    {test_TaskBoss19Fall, 0x4DE482C0},
};

/* test_game [PART PARTS]: all of them, or every PARTSth one from PART on, for ctest to run side by
   side. */
int main(int argc, char **argv)
{
    static uint8_t file[4 << 20];
    const char *path = getenv("RODLAND_DISK");
    size_t part = argc == 3 ? strtoul(argv[1], NULL, 10) : 0,
           parts = argc == 3 ? strtoul(argv[2], NULL, 10) : 1;
    char err[200];
    assert(part < parts);
    if (!path || !*path)
        return 77;
    FILE *f = fopen(path, "rb");
    assert(f);
    size_t size = fread(file, 1, sizeof file, f);
    fclose(f);
    assert(disk_load(file, size, err, sizeof err));
    memcpy(Image, ram, sizeof ram);
    for (size_t i = part; i < sizeof Tests / sizeof *Tests; i += parts) {
        Seed = Tests[i].seed;
        Tests[i].run();
    }
    return 0;
}
