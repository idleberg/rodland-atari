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
#include "traps.h"

#define ENTRY_POINT 0x4EB4
#define FREE_LIST 0x124EA  /* each block has the next one's address, and its own size */
#define FRAME_SKIP 0x13284 /* nothing is drawn */
#define STACK 0x70000
#define HEAP 0x20000
#define HEAP_SIZE 0x10000

static uint8_t Image[RAM_SIZE], Before[RAM_SIZE], C[RAM_SIZE];
static uint32_t Code; /* where the program goes on */

/* What the program was like each time that it wrote to the sound chip. */
typedef struct {
    int64_t clock;
    uint32_t sum; /* of the game's variables and the heap */
} checkpoint;
#define MAX_CHECKPOINTS 10000
static checkpoint Seen[2][MAX_CHECKPOINTS];
static int Run, Count;

/* A task's stack isn't compared, and neither is where it is on that. But with Exact, it's only the
   dead part that isn't, and free memory with what ended tasks left there. */
static bool Exact;
static void clear_stack(uint32_t task) { memset(ram + task + TASK_SP, 0, TASK_PRIO - TASK_SP); }
static void clear_stacks(uint8_t *memory)
{
    for (uint32_t list = TaskListMain; list <= TaskListFrame; list += TaskListVbl - TaskListMain)
        for (uint32_t t = rd32(list); t && t != list; t = rd32(t)) {
            uint32_t from = Exact ? TASK_STACK : TASK_SP,
                     to = Exact ? rd32(t + TASK_SP) - t : TASK_PRIO;
            memset(memory + t + from, 0, to - from);
        }
    for (uint32_t f = rd32(FREE_LIST); Exact && f; f = rd32(f))
        memset(memory + f + 8, 0, rd32(f + 4) - 8);
}

static void check(unsigned r, uint8_t v)
{
    static uint8_t copy[HEAP + HEAP_SIZE];
    uint32_t sum = 0;
    (void)r, (void)v;
    memcpy(copy, ram, sizeof copy);
    clear_stacks(copy);
    for (uint32_t a = Vars; a < sizeof copy; a++)
        sum = (sum << 1 | sum >> 31) ^ copy[a];
    assert(Count < MAX_CHECKPOINTS);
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
static void checkpoint_here(void) { op_long(0x13C0, 0xFF8802); } /* move.b D0,$FF8802 */
static void interrupts(uint16_t sr) { op(0x46FC), op(sr); }      /* move #sr,SR */

/* From the game's memory, with interrupts on. The first VBL comes at once, and the next one only
   after 121,000 cycles. */
static void begin(void)
{
    memcpy(ram, Image, sizeof ram);
    wr32(0x70, 0x1000);
    wr16(0x1000, 0x4E73); /* rte */
    Code = ENTRY_POINT;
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
    if (!host_run(2, err, sizeof err)) {
        puts(err);
        abort();
    }
}

/* Runs the program that's there both ways. The routine may be EVERYTHING. */
static void compare(const char *name, uint32_t routine)
{
    bool translated = routine == EVERYTHING;
    for (int i = 0; i < TrapCount; i++)
        translated |= Traps[i].addr == routine;
    if (!translated) {
        printf("%s isn't in C\n", name);
        abort();
    }
    checkpoint_here();
    interrupts(0x2300);
    op(0x60FE); /* bra to itself */
    memcpy(Before, ram, sizeof ram);

    Run = 0;
    run(0);
    int count = Count;
    clear_stacks(ram);
    memcpy(C, ram, sizeof ram);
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

/* The scheduler has nothing in C but itself here, so all of the registers and stacks count. Tasks
   of each kind of wait are in each list. */
#define TASKS 0x1E000
#define RESULTS 0x1F000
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
                             : 0x5BFC);                    /* WaitFrame, YieldN, WaitTicks */
            op_long(0x23C0, RESULTS + 4 * (uint32_t)kind); /* move.l D0,RESULTS */
            op((uint16_t)(0x6000 | ((entries[kind] - Code - 2) & 0xFF)));
        }
        Code = entries[2] + 0x100;
        call(0x5BFA);
        call(0x5BFA);
        op_long(0x4EF9, 0x5BD0);

        Code = ENTRY_POINT + 10; /* after begin's */
        wr32(FrameCount, 0xFFFE);
        wr16(IntsOffNest, 1);
        interrupts(0x2700);
        call(0x5B70); /* FreeListsInit */
        set_a(0, HEAP);
        set_d(0, HEAP_SIZE);
        call(0x5B5A); /* MemAddRegion */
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
    call(0x5B70); /* FreeListsInit */
    set_a(0, HEAP);
    set_d(0, HEAP_SIZE);
    call(0x5B5A); /* MemAddRegion */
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
        begin();
        wr8(HurryPaused, 1);
        compare_task("TaskHurry", 0xA50C, 0, false,
                     (change){(uint16_t)(2 + rnd(98)), HurryPaused, 0},
                     (change){(uint16_t)(i ? 100 + rnd(4600) : 0xFFFF), ObjectEpoch + 1, 0x55});
        assert(rd16(TaskCount) == 0 && rd8(HurryOn) == (Count > 3100 ? 0xFF : 0));
    }
}

/* It turns to the other side in the frames that $2000 divides. */
static void test_TaskLoading(void)
{
    for (int i = 0; i < 100; i++) {
        uint16_t from = (uint16_t)(0x1FF0 + rnd(12));
        begin();
        wr8(FRAME_SKIP, 1);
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
    test_the_scheduler();
    test_HudDrawScore();
    test_SpriteDraw32();
    test_TaskHurry();
    test_TaskLoading();
    return 0;
}
