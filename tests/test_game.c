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
#include "traps.h"

#define PROGRAM 0x60000
#define STACK 0x70000
#define HEAP 0x20000
#define HEAP_SIZE 0x10000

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
    static uint8_t copy[HEAP + HEAP_SIZE];
    uint32_t sum = r << 8 | v;
    memcpy(copy, ram, sizeof copy);
    clear_stacks(copy);
    for (uint32_t a = Vars; a < sizeof copy; a++)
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
static void call(uint32_t a) { op_long(0x4EB9, a); }             /* jsr a */
static void checkpoint_here(void) { op_long(0x4239, 0xFF8802); } /* clr.b $FF8802 */
static void interrupts(uint16_t sr) { op(0x46FC), op(sr); }      /* move #sr,SR */

/* Memory for the program, as MemInit has it for the game. */
static void add_heap(void)
{
    call(0x5B70); /* FreeListsInit */
    set_a(0, HEAP);
    set_d(0, HEAP_SIZE);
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
    op(0x60FE); /* bra to itself */
    memcpy(Before, ram, sizeof ram);
}

/* Runs the program that's in Before both ways. The routine may be EVERYTHING. */
static void compare_ended(const char *name, uint32_t routine)
{
    static uint8_t io[IO_SIZE], psg[16];
    bool translated = routine == EVERYTHING;
    for (int i = 0; i < TrapCount; i++)
        translated |= Traps[i].addr == routine;
    if (!translated) {
        printf("%s isn't in C\n", name);
        abort();
    }
    memcpy(ram, Before, sizeof ram);
    Run = 0;
    run(0);
    int count = Count;
    clear_stacks(ram);
    memcpy(C, ram, sizeof ram);
    memcpy(io, Io, sizeof io);
    memcpy(psg, Psg, sizeof psg);
    memcpy(ram, Before, sizeof ram);
    Run = 1;
    run(routine);
    clear_stacks(ram);
    for (int i = 0; i < count || i < Count; i++)
        if (count != Count || Seen[0][i].clock != Seen[1][i].clock ||
            Seen[0][i].sum != Seen[1][i].sum) {
            printf("%s: checkpoint %d of %d and %d: C %lld %08X, the original %lld %08X\n", name, i,
                   count, Count, (long long)Seen[0][i].clock, (unsigned)Seen[0][i].sum,
                   (long long)Seen[1][i].clock, (unsigned)Seen[1][i].sum);
            for (uint32_t a = 0; a < RAM_SIZE; a++)
                if (C[a] != ram[a] && (a < STACK - 0x400 || a >= STACK)) {
                    printf("$%06X: C $%02X, the original $%02X\n", (unsigned)a, C[a], ram[a]);
                    break;
                }
            abort();
        }
    memset(C + STACK - 0x400, 0, 0x400);
    memset(ram + STACK - 0x400, 0, 0x400);
    assert(memcmp(C, ram, sizeof ram) == 0);
    assert(memcmp(io, Io, sizeof io) == 0 && memcmp(psg, Psg, sizeof psg) == 0);
}

static void compare(const char *name, uint32_t routine)
{
    end_program();
    compare_ended(name, routine);
}

/* With each routine left to the original, and then with everything. So C also calls each of them.
 */
static void compare_each(const char *names, const uint32_t *routines)
{
    end_program();
    for (; *routines; routines++)
        compare_ended(names, *routines);
    compare_ended(names, EVERYTHING);
}

/* --- The routines --- */

static void test_HudDrawScore(void)
{
    for (int i = 0; i < 300; i++) {
        uint32_t player = rnd(2) ? Player1 : Player2;
        begin();
        wr8(HudOn, rnd(4) ? 0xFF : 0);
        wr8(DemoMode, rnd(3) ? 0 : 0xFF);
        wr8(FontAlt, rnd(2) ? 0xFF : 0);
        wr16(IntsOffNest, (uint16_t)rnd(2));
        wr8(player + P_RECORDING, rnd(3) ? 0 : 1);
        wr32(player + P_SCORE, rnd(1000000));
        set_a(4, player);
        call(0xBA28);
        compare("HudDrawScore", 0xBA28);
    }
}

/* The picture is a random one, with room for what's drawn outside. */
#define PICTURE 0x40000

static void test_SpriteDraw32(void)
{
    for (uint32_t a = PICTURE; a < PICTURE + 0x10000; a += 2)
        wr16(a, (uint16_t)rnd(0x10000));
    memcpy(Image + PICTURE, ram + PICTURE, 0x10000);
    for (int i = 0; i < 3000; i++) {
        uint32_t x = rnd(460) - 60;
        begin();
        wr8(HudOn, rnd(2) ? 0xFF : 0);
        wr16(SpriteLeft, (uint16_t)(rnd(3) * 0x10));
        wr32(HEAP, PICTURE + 0x2000);
        wr32(HEAP + 4, HEAP + 0x100);
        set_d(0, x);
        set_d(4, rnd(17));
        set_d(7, rnd(66) - 1);
        set_a(1, HEAP);
        set_a(2, PICTURE + 0xE000 + 4 * rnd(100));
        set_a(3, PICTURE + 0xF000 + 4 * rnd(100));
        set_a(4, 160 * rnd(150) + 8 * rnd(20) - 160);
        call(0xD08C);
        op_long(0x23CC, HEAP + 8); /* move.l A4,HEAP+8, and A3: they're LeftA4 and LeftA3 */
        op_long(0x23CB, HEAP + 12);
        compare("SpriteDraw32", 0xD08C);
    }
}

#define TASKS 0x1E000
#define RESULTS 0x1F000

/* Blocks of all sizes, in and out in any order. */
static void test_memory(void)
{
    static const uint32_t routines[] = {0x5A74, 0x5ACC, 0x5B5A, 0x5B70, 0};
    for (int i = 0; i < 100; i++) {
        uint32_t sizes[16] = {0};
        begin();
        wr16(IntsOffNest, (uint16_t)rnd(2));
        call(0x5B70);
        set_a(0, HEAP + rnd(16));
        set_d(0, HEAP_SIZE - rnd(16));
        call(0x5B5A);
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
                call(0x5A74);        /* AllocMemWait */
                op(0x57C1);          /* seq D1, for who looks at the flags */
                op_long(0x23C8, at); /* move.l A0,at */
                op_long(0x13C1, RESULTS + 64 + n);
            }
        }
        set_a(0, 0);
        set_d(0, 100);
        call(0x5ACC); /* these two do nothing */
        set_a(0, HEAP);
        set_d(0, 0);
        call(0x5ACC);
        compare_each("memory", routines);
    }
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
    static const uint32_t routines[] = {0xC45A, 0xC528, 0xC55A, 0xC56A, 0xC820,
                                        0xC8C2, 0xC8D4, 0xEDBC, 0};
    LastFrame = 20;
    for (int i = 0; i < 20; i++) {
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
        add_heap();
        call(0x5C1E); /* TaskListsInit */
        for (int t = 0; t < 2; t++) {
            set_a(0, tasks[t]);
            set_d(0, 0);
            set_d(1, 0x116);
            call(t ? 0x5CA8 : 0x5C84); /* SpawnTaskFrame, SpawnTaskVbl */
        }
        set_word(IntsOffNest, 0);
        set_word(FramesPerPicture, rnd(3));
        set_long(VEC_TIMER_B, 0xEDF6);
        set_d(0, 0);
        call(0xC8C2);
        for (int b = 0; b < 3; b++) /* the third one has to wait */
            call(0xC55A);           /* KeyboardSend */
        for (int turn = 0; turn < 30; turn++) {
            for (uint32_t a = KeyMatrix; a < KeyMatrix + 16; a += 2)
                set_word(a, rnd(0x10000));
            set_word(LastKeyCode, rnd(3) ? ONE_OF(0, 1, 0x19, 0x32, 0x39, 0x53, 0x62) : rnd(256));
            set_byte(Paused, rnd(3) ? 0 : 0xFF);
            set_byte(HudOn, rnd(3) ? 0xFF : 0);
            set_byte(DemoMode, rnd(2) ? 0xFF : 0);
            set_byte(CheatOn, rnd(2) ? 0xFF : 0);
            set_byte(CheatHelps, rnd(7));
            set_byte(Player1 + P_RECORDING, rnd(3) ? 0 : 0xFF);
            set_byte(Player2 + P_RECORDING, rnd(3) ? 0 : 0xFF);
            set_long(PaletteSplits, rnd(2) ? SPLITS : 0);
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
        compare_each("the interrupts", routines);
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
    static const uint32_t routines[] = {0x5A74, 0xC676, 0xC704, 0xC7FC, 0xD7A8, 0xF4DA, 0};
    for (int i = 0; i < 10; i++) {
        begin();
        Code = TASKS;
        for (uint32_t n = rnd(3); n; n--) {
            set_d(7, 0x3214), set_d(6, 0), set_d(0, rnd(0x7D00));
            call(0xC7CA); /* BlitQueueAdd */
        }
        call(rnd(2) ? 0xC704 : 0xC7FC); /* ScreenClear, BlitQueueWait */
        op_long(0x52B9, RESULTS);       /* addq.l #1,RESULTS */
        op_long(0x23CB, RESULTS + 4);   /* move.l A3,RESULTS+4, and A4: from the other task */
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
        call(0x5B70); /* FreeListsInit */
        set_a(0, 0x30000);
        set_d(0, 0x2C000);
        call(0x5B5A); /* MemAddRegion */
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
        compare_ended("CopperInit", 0xC648);
        LastFrame = 2;
        assert(rd32(RESULTS) == 1 && rd16(TaskCount) == 0);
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
        add_heap();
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
        compare_ended("a VBL in BlitQueueWait", 0xC7FC);
        compare_ended("a VBL in BlitQueueWait", EVERYTHING);
        assert(rd32(RESULTS + 4) > 100 && rd32(RESULTS) == 800);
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
    add_heap();
    call(0x5C1E); /* TaskListsInit */
    call(0x6906); /* TileMasksBuild */
    call(0xBCAE); /* PlayersInit */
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
    for (const uint32_t *r = routines; *r; r++)
        compare_ended("from the entry point", *r);
    compare_ended("from the entry point", EVERYTHING);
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
        add_heap();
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
        add_heap();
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
#define PARENT 0x38000
static void compare_task(const char *name, uint32_t entry, uint16_t frame, bool mirrored, change a,
                         change b)
{
    memset(ram + PARENT, 0, 0x200);
    wr32(FrameCount, frame);
    wr16(IntsOffNest, 1); /* no VBL gets in */
    interrupts(0x2700);
    add_heap();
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

int main(void)
{
    static uint8_t file[4 << 20];
    const char *path = getenv("RODLAND_DISK");
    char err[200];
    if (!path || !*path)
        return 77;
    FILE *f = fopen(path, "rb");
    assert(f);
    size_t size = fread(file, 1, sizeof file, f);
    fclose(f);
    assert(disk_load(file, size, err, sizeof err));
    memcpy(Image, ram, sizeof ram);
    test_memory();
    test_memory_runs_out();
    test_PaletteSet();
    test_the_screens();
    test_a_VBL_in_BlitQueueWait();
    test_the_start();
    test_from_the_entry_point();
    test_the_scheduler();
    test_the_interrupts();
    test_a_spawn_can_be_left_to_the_original();
    test_HudDrawScore();
    test_SpriteDraw32();
    test_TaskHurry();
    test_TaskLoading();
    return 0;
}
