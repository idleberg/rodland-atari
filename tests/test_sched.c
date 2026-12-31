/* The scheduler and charge (game.h) under the hybrid, with made-up tasks: some in C, by the table
   below in place of src/traps.c, and some on Musashi. No disk image is needed. */
#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "hybrid.h"
#include "m68k.h"
#include "traps.h"

#define ENTRY_POINT 0x4EB4
#define NEXT_BLOCK 0x7000 /* the blocks start at the address there */
#define BLOCKS 0x20000
#define RUNNING 0x7004 /* the VBL handler runs the lists */
#define TURNS 0x7008
#define SIGNAL 0x700C
#define LOG_END 0x7010 /* where the next letter goes */
#define LOG 0x7100
#define VBL_HANDLER 0x6000

#define CODE(a, ...)                                                                               \
    put(a, (const uint16_t[]){__VA_ARGS__}, sizeof (uint16_t[]){__VA_ARGS__} / sizeof(uint16_t))
#define LONG(v) (uint16_t)((v) >> 16), (uint16_t)(v)
#define JSR(a) 0x4EB9, LONG(a)
#define JMP(a) 0x4EF9, LONG(a)
#define INTERRUPTS_ON 0x46FC, 0x2300
/* moveq #prio,D0; move.w #size,D1; lea entry,A0; jsr spawn */
#define SPAWN(spawn, prio, entry) 0x7000 | (prio), 0x323C, 0x116, 0x41F9, LONG(entry), JSR(spawn)
#define MAIN 0x5C60
#define VBL 0x5C84
#define FRAME 0x5CA8
#define WAIT_FRAME 0x5BFA
#define TASK_EXIT 0x5BD0
/* movea.l LOG_END,A0; move.b #letter,(A0)+; move.l A0,LOG_END */
#define WRITE(letter) 0x2079, LONG(LOG_END), 0x10FC, letter, 0x23C8, LONG(LOG_END)

static char Err[200];

static void put(uint32_t a, const uint16_t *words, size_t n)
{
    for (size_t i = 0; i < n; i++)
        wr16(a + 2 * (uint32_t)i, words[i]);
}

/* What the tasks do, a letter each time. */
static void write_letter(char letter)
{
    wr8(rd32(LOG_END), (uint8_t)letter);
    wr32(LOG_END, rd32(LOG_END) + 1);
}
static const char *written(void)
{
    ram[rd32(LOG_END)] = 0;
    return (const char *)ram + LOG;
}

/* In place of the game's */
uint32_t AllocMemWait(uint32_t size)
{
    uint32_t block = rd32(NEXT_BLOCK);
    wr32(NEXT_BLOCK, block + size + 2);
    return block;
}
static bool FreedAgain; /* a VBL comes before FreeMemOnNext is over, and the block is used again */
void FreeMemOnNext(uint32_t addr, uint32_t size)
{
    (void)size;
    if (!FreedAgain)
        return;
    FreedAgain = false;
    wr32(NEXT_BLOCK, addr);
    wr16(SIGNAL, 1);
    charge(0x5B06, 400 * 512);
    charge(0x5B06, 8);
}

/* An empty memory, but for a VBL handler like the game's: it runs two of the lists, and lets the
   next VBL in while the second is at work. That one only counts. */
static void clear(void)
{
    memset(ram, 0, sizeof ram);
    Sync = (hybrid_sync){0};
    VblHook = NULL;
    LeftOut = 0;
    FreedAgain = false;
    wr32(NEXT_BLOCK, BLOCKS);
    wr16(IntsOffNest, 1); /* no VBL while MainLoop spawns the tasks */
    wr32(LOG_END, LOG);
    wr32(0x70, VBL_HANDLER);
    CODE(VBL_HANDLER, 0x52B9, LONG(FrameCount), /* addq.l #1,FrameCount */
         0x4A39, LONG(RUNNING), 0x6624,         /* tst.b RUNNING; bne to the rte */
         0x50F9, LONG(RUNNING),                 /* st RUNNING */
         0x48E7, 0xFFFE,                        /* movem.l D0-A6,-(A7) */
         JSR(0x5BBC), INTERRUPTS_ON, JSR(0x5BB4), 0x4CDF, 0x7FFF, 0x51F9, LONG(RUNNING), 0x4E73);
}

/* MainLoop: spawns the tasks and runs the main list for ever. */
#define PROGRAM(...)                                                                               \
    CODE(ENTRY_POINT, 0x4FF9, LONG(0x70000) /* lea $70000,A7 */, JSR(0x5C1E), __VA_ARGS__, 0x4279, \
         LONG(IntsOffNest) /* clr.w IntsOffNest */, INTERRUPTS_ON, JSR(0x5BAC),                    \
         0x60F8 /* bra to the jsr */)
static bool run(long last)
{
    bool ok = host_run(last, Err, sizeof Err);
    if (!ok)
        puts(Err);
    return ok;
}

/* --- The tasks in C. Each has an address, and there's 68000 code there only if it matters --- */

#define C_WAITS 0x8000u
static void c_waits(void)
{
    for (;;) {
        charge(C_WAITS, 8);
        write_letter('c');
        WaitFrame();
    }
}

/* Spawns one of the other kind, waits until it's there, ends it, and waits until it's gone. */
#define C_PARENT 0x8100u
#define M_CHILD 0x8200u
static void c_parent(void)
{
    charge(C_PARENT, 8);
    write_letter('<');
    SpawnTaskMain(5, 0x116, M_CHILD);
    uint16_t tasks = rd16(TaskCount);
    YieldN(3);
    wr16(SIGNAL, 1);
    while (rd16(TaskCount) == tasks)
        Yield();
    write_letter('>');
    TaskExit();
}

#define M_PARENT 0x8300u
#define C_CHILD 0x8400u
static void c_child(void)
{
    do {
        charge(C_CHILD, 8);
        write_letter('c');
        Yield();
    } while (!rd16(SIGNAL));
    TaskExit();
}

/* Spawns one in the VBL list when it gets the signal. */
#define C_SPAWNS 0x8A00u
static void c_spawns(void)
{
    for (;;) {
        charge(C_SPAWNS, 8);
        if (rd16(SIGNAL)) {
            wr16(SIGNAL, 0);
            SpawnTaskVbl(0, 0x116, M_CHILD);
        }
        WaitFrame();
    }
}

/* Spawns more tasks than there can be at once. */
#define C_MANY 0x8800u
#define M_ENDS 0x8900u
static void c_many(void)
{
    for (int i = 0; i < 300; i++) {
        SpawnTaskMain(5, 0x116, M_ENDS);
        Yield();
    }
    write_letter('c');
    TaskExit();
}

/* Two and a half frames without a wait. */
#define C_WORKS 0x8500u
static void c_works(void)
{
    write_letter('<');
    for (uint32_t i = 0; i < 1000; i++) {
        wr32(TURNS, i);
        charge(C_WORKS, 400);
    }
    write_letter('>');
    for (;;)
        WaitFrame();
}

/* A loop with other tasks in it. What's on the native stack has to go with what's in ram. */
#define C_COUNTS 0x8600u
#define C_COUNTS_CODE 0x5280, 0x5280, 0x4E71, 0x4E71, 0x60F6 /* 8, 8, 4, 4 and 12 cycles */
static int64_t TurnAt[100000];
static int TurnCycles = 36;
#define C_NOTHING (C_COUNTS + 0x20) /* a block of its own: a nop */
static bool WithNothing;
static void c_counts(void)
{
    volatile uint32_t turns = 0, sp = cpu_sp();
    for (;;) {
        assert(turns == rd32(TURNS) && turns < 100000 && cpu_sp() == sp);
        TurnAt[turns] = Clock;
        cpu_set_a3(turns), cpu_set_a4(~turns);
        if (WithNothing)
            charge(C_NOTHING, -4 + 4);
        charge(C_COUNTS, TurnCycles);
        /* also if the reference's VBL came */
        assert(cpu_reg(A3) == turns && cpu_reg(A4) == ~turns && cpu_reg(A6) == Vars);
        turns++;
        wr32(TURNS, turns);
        if (turns % 2)
            Yield();
    }
}

/* Reads what the keyboard's handler writes, once in each frame. */
#define C_READS 0x9400u
#define BYTE 0x7040
#define SEEN 0x7041 /* by the first task, and by the second */
static int64_t ReadAt[2];
static void c_reads(void)
{
    int task = CurrentTask != BLOCKS;
    for (;;) {
        WaitFrame();
        ReadAt[task] = Clock;
        charge(C_READS, 24); /* addq.l #1,D0; move.b BYTE,D0 */
        uint8_t byte = rd8(BYTE);
        charge(C_READS + 8, 8); /* nop; nop */
        wr8(SEEN + (uint32_t)task, byte);
    }
}

/* A routine for the original. It returns 5 in D0, and leaves something in D1 and D2. */
#define C_ROUTINE 0x8700u
static void c_routine(uint32_t *r)
{
    charge(C_ROUTINE, 24);
    r[0] = 5;
    r[1] = 0xCCCCCCCC, r[2] = 0xDDDDDDDD;
    write_letter('c');
}

/* One that C calls, and the other way around if it's left out. */
#define C_DOUBLES 0x8E00u
#define C_CALLS 0x8F00u
static uint16_t c_doubles(uint16_t n)
{
    if (ORIGINAL(C_DOUBLES, D0, n))
        return (uint16_t)cpu_reg(D1);
    charge(C_DOUBLES, 24);
    wr32(SIGNAL, 1);
    return (uint16_t)(2 * n);
}
static void c_calls(void)
{
    charge(C_CALLS, 20);
    wr32(TURNS, c_doubles(21));
    charge(C_CALLS + 4, 16);
}
static void doubles(uint32_t *r) { r[D1] = c_doubles((uint16_t)r[D0]); }

/* MainInit and MainLoop in C, with a task that spawns one on Musashi in its third frame. */
#define C_MAIN 0x8B00u
#define C_LATE 0x8C00u
#define M_LATE 0x9200u
static void c_late(void)
{
    charge(C_LATE, 8);
    WaitTicks(2);
    SpawnTaskMain(5, 0x116, M_LATE);
    for (;;)
        WaitFrame();
}
static void c_main(void)
{
    charge(C_MAIN, 8);
    TaskListsInit();
    SpawnTaskMain(0, 0x116, C_LATE);
    wr16(IntsOffNest, 0);
    cpu_mask(3);
    for (;;) {
        charge(C_MAIN + 2, 20);
        cpu_push(C_MAIN + 6);
        RunTaskListMain();
        cpu_drop(4);
    }
}

/* A VBL handler in C. It changes registers, as the original's does before it takes them back. */
#define C_VBL 0x8D00u
#define SAVED 0x7020
static void c_vbl(void)
{
    charge(C_VBL, 40);
    cpu_store(SAVED, 0x0107);
    cpu_set_d0(0xDDDDDDDD);
    cpu_set_a0(0xAAAAAAAA);
    cpu_set_a4(0xAAAAAAAA);
    wr32(FrameCount, rd32(FrameCount) + 1);
}

static void wait_ticks(uint32_t *r) { WaitTicks((int16_t)r[0]); }
static void yield_n(uint32_t *r) { YieldN((uint16_t)r[0]); }
static void spawn_main(uint32_t *r) { SpawnTaskMain((int16_t)r[0], (uint16_t)r[1], r[8]); }
static void spawn_vbl(uint32_t *r) { SpawnTaskVbl((int16_t)r[0], (uint16_t)r[1], r[8]); }
static void spawn_frame(uint32_t *r) { SpawnTaskFrame((int16_t)r[0], (uint16_t)r[1], r[8]); }

const trap Traps[] = {
    {0x5A74, 0x5B24, TRAP_ROUTINE, NULL, NULL}, /* the heap, which only C calls */
    {0x5BAC, 0x5BB4, TRAP_EXACT, RunTaskListMain, NULL},
    {0x5BB4, 0x5BBC, TRAP_EXACT, RunTaskListVbl, NULL},
    {0x5BBC, 0x5BC4, TRAP_EXACT, RunTaskListFrame, NULL},
    {0x5BC4, 0x5BD0, TRAP_EXACT, Yield, NULL},
    {0x5BD0, 0x5BFA, TRAP_EXACT, TaskExit, NULL},
    {0x5BFA, 0x5BFC, TRAP_EXACT, WaitFrame, NULL},
    {0x5BFC, 0x5C12, TRAP_EXACT, NULL, wait_ticks},
    {0x5C12, 0x5C1E, TRAP_EXACT, NULL, yield_n},
    {0x5C1E, 0x5C42, TRAP_ROUTINE, TaskListsInit, NULL},
    {MAIN, 0x5C66, TRAP_ROUTINE, NULL, spawn_main},
    {VBL, 0x5C8A, TRAP_ROUTINE, NULL, spawn_vbl},
    {FRAME, 0x5D18, TRAP_ROUTINE, NULL, spawn_frame},
    {C_WAITS, C_WAITS + 0x100, TRAP_TASK, c_waits, NULL},
    {C_PARENT, C_PARENT + 0x100, TRAP_TASK, c_parent, NULL},
    {C_CHILD, C_CHILD + 0x100, TRAP_TASK, c_child, NULL},
    {C_SPAWNS, C_SPAWNS + 0x100, TRAP_TASK, c_spawns, NULL},
    {C_MANY, C_MANY + 0x100, TRAP_TASK, c_many, NULL},
    {C_WORKS, C_WORKS + 0x100, TRAP_TASK, c_works, NULL},
    {C_READS, C_READS + 0x100, TRAP_TASK, c_reads, NULL},
    {C_COUNTS, C_COUNTS + 0x100, TRAP_TASK, c_counts, NULL},
    {C_ROUTINE, C_ROUTINE + 0x100, TRAP_ROUTINE, NULL, c_routine},
    {C_DOUBLES, C_DOUBLES + 0x100, TRAP_ROUTINE, NULL, doubles},
    {C_CALLS, C_CALLS + 0x100, TRAP_ROUTINE, c_calls, NULL},
    {C_MAIN, C_MAIN + 0x100, TRAP_TASK, c_main, NULL},
    {C_LATE, C_LATE + 0x100, TRAP_TASK, c_late, NULL},
    {C_VBL, C_VBL + 0x100, TRAP_INTERRUPT, c_vbl, NULL},
};
const int TrapCount = sizeof Traps / sizeof *Traps;

/* A task on Musashi that writes a letter each frame. */
#define M_WAITS(a, letter) CODE(a, WRITE(letter), JSR(WAIT_FRAME), 0x60E8 /* bra to a */)
#define M_1 0x9000
#define M_2 0x9100

/* --- The tests --- */

/* In each list by priority, once a frame, and the frame list comes before the VBL list. A VBL in
   the middle of the main list lets the tasks after that go on first. */
static void test_tasks_of_both_kinds_take_turns_in_all_lists(void)
{
    static const uint32_t lists[] = {MAIN, VBL, FRAME};
    for (int i = 0; i < 3; i++) {
        clear();
        M_WAITS(M_1, '1');
        M_WAITS(M_2, '2');
        PROGRAM(SPAWN(lists[i], 3, M_2), SPAWN(lists[i], 1, M_1), SPAWN(lists[i], 2, C_WAITS));
        host_init();
        assert(run(5));
        assert(rd16(TaskCount) == 3);
        const char *w = written();
        size_t n = strlen(w);
        assert(n >= 12 && n <= 15 && strncmp(w, "1c2", 3) == 0);
        for (size_t j = 0; j + 3 <= n; j += 3) /* the main list starts wherever the VBL found it */
            assert(memcmp(w + j, "1c2", 3) == 0 ||
                   (i == 0 && w[j] + w[j + 1] + w[j + 2] == '1' + 'c' + '2'));
    }
    clear();
    M_WAITS(M_1, '1');
    M_WAITS(M_2, '2');
    PROGRAM(SPAWN(VBL, 0, M_1), SPAWN(FRAME, 0, C_WAITS), SPAWN(MAIN, 0, M_2));
    host_init();
    assert(run(4));
    assert(strncmp(written(), "c12c12", 6) == 0);
}

static void test_each_kind_spawns_waits_for_and_ends_the_other(void)
{
    clear();
    PROGRAM(SPAWN(MAIN, 0, C_PARENT));
    CODE(M_CHILD, WRITE('m'), JSR(0x5BC4), /* Yield */
         0x4A79, LONG(SIGNAL), 0x67E2,     /* tst.w SIGNAL; beq to M_CHILD */
         JMP(TASK_EXIT));
    host_init();
    assert(run(3));
    assert(strcmp(written(), "<mmm>") == 0 && rd16(TaskCount) == 0);

    clear();
    PROGRAM(SPAWN(MAIN, 0, M_PARENT));
    CODE(M_PARENT, WRITE('<'), SPAWN(MAIN, 5, C_CHILD), JSR(0x5BC4), JSR(0x5BC4), 0x33FC, 1,
         LONG(SIGNAL),                                    /* move.w #1,SIGNAL */
         JSR(0x5BC4), 0x0C79, 1, LONG(TaskCount), 0x66F0, /* cmpi.w #1,TaskCount; bne to the jsr */
         WRITE('>'), JMP(TASK_EXIT));
    host_init();
    assert(run(3));
    assert(strcmp(written(), "<cc>") == 0 && rd16(TaskCount) == 0);
}

static void test_a_task_that_has_ended_makes_room_for_another(void)
{
    clear();
    PROGRAM(SPAWN(MAIN, 0, C_MANY));
    CODE(M_ENDS, JMP(TASK_EXIT));
    host_init();
    assert(run(5));
    assert(strcmp(written(), "c") == 0 && rd16(TaskCount) == 0);
}

/* The VBL comes while a task's block is being freed, and its handler has another task start there.
 */
static void test_a_task_can_start_in_the_block_of_one_that_is_ending(void)
{
    clear();
    M_WAITS(M_CHILD, 'm');
    CODE(M_ENDS, JMP(TASK_EXIT));
    PROGRAM(SPAWN(FRAME, 0, C_SPAWNS), SPAWN(MAIN, 0, M_ENDS), SPAWN(MAIN, 1, C_WAITS));
    FreedAgain = true;
    host_init();
    assert(run(6));
    assert(rd16(TaskCount) == 3 && !FreedAgain);
    int turns = 0;
    for (const char *w = written(); (w = strchr(w, 'm')); w++)
        turns++;
    assert(turns >= 4);
}

/* The lists run on top of a task in C that doesn't wait. */
static void test_the_vbl_comes_in_the_middle_of_c(void)
{
    clear();
    M_WAITS(M_1, '1');
    PROGRAM(SPAWN(FRAME, 0, C_WAITS), SPAWN(VBL, 0, M_1), SPAWN(MAIN, 0, C_WORKS));
    host_init();
    assert(run(6));
    assert(strcmp(written(), "c1<c1c1>c1c1") == 0 || strcmp(written(), "<c1c1c1>c1c1") == 0);
}

/* The VBL list's own C takes longer than a frame. The VBLs until it's through only count. */
static void test_a_nested_vbl_in_c_takes_the_short_path(void)
{
    clear();
    PROGRAM(SPAWN(VBL, 0, C_WORKS), SPAWN(FRAME, 0, C_WAITS));
    host_init();
    assert(run(3));
    assert(strcmp(written(), "c<") == 0 && rd32(FrameCount) == 2 && rd8(RUNNING));
    assert(run(6));
    assert(strncmp(written(), "c<>c", 4) == 0 && rd32(FrameCount) == 5);
}

/* The second VBL's handler takes longer than a frame. The next VBL comes where that one returns to,
   before C has gone on. */
static uint32_t TurnsSeen[10];
static void note_turns(void) { TurnsSeen[Frame] = rd32(TURNS); }
static void start_long_handler(void)
{
    clear();
    PROGRAM(SPAWN(MAIN, 0, C_WORKS));
    CODE(VBL_HANDLER, 0x52B9, LONG(FrameCount),   /* addq.l #1,FrameCount */
         0x0C79, 2, LONG(FrameCount + 2), 0x6608, /* cmpi.w #2,FrameCount+2; bne to the rte */
         0x303C, 20000, 0x51C8, 0xFFFE, 0x4E73);  /* move.w #20000,D0; dbra to itself; rte */
    host_init();
}
static void test_a_vbl_comes_again_where_a_handler_returns_to_c(void)
{
    start_long_handler();
    VblHook = note_turns;
    assert(run(3));
    assert(TurnsSeen[2] > 0 && TurnsSeen[3] == TurnsSeen[2]);

    /* and a reference that has it there finds it there */
    hybrid_event vbl = {.what = EVENT_VBL,
                        .pc = C_WORKS,
                        .sp = m68k_get_reg(NULL, M68K_REG_A7) + 6,
                        .cycle = Clock,
                        .exact = true,
                        .regs = {[13] = BLOCKS, [14] = Vars, [15] = 0x2300}};
    uint32_t turns = rd32(TURNS);
    start_long_handler();
    assert(run(2));
    Sync = (hybrid_sync){&vbl, 1, NULL, NULL, NULL};
    assert(run(3));
    assert(Misplaced[EVENT_VBL] == 0 && Clock == vbl.cycle && rd32(TURNS) == turns);
}

/* The reference has the third VBL some turns of the loop away from where the port's clock does, and
   in the middle of the block that C charges at once. The look ahead goes through the other tasks
   and back, and then C goes on from there. */
static void count_with(const hybrid_event *vbl)
{
    clear();
    CODE(C_COUNTS, C_COUNTS_CODE);
    M_WAITS(M_1, '1');
    PROGRAM(SPAWN(MAIN, 0, C_COUNTS), SPAWN(MAIN, 1, M_1), SPAWN(VBL, 0, C_WAITS));
    host_init();
    assert(run(2));
    Sync = (hybrid_sync){vbl, 1, NULL, NULL, NULL};
    assert(run(3));
}
static void test_sync_finds_the_vbl_in_c(void)
{
    static hybrid_event vbl;
    static int64_t turn_at[100000];
    vbl = (hybrid_event){EVENT_VBL, .pc = 2, .cycle = frame_start(3) + 128};
    count_with(&vbl); /* it's nowhere, so the clock goes on without it */
    assert(Misplaced[EVENT_VBL] == 1);
    memcpy(turn_at, TurnAt, sizeof turn_at);
    uint32_t own = 0;
    while (turn_at[own + 1] < frame_start(3) + 72)
        own++;
    for (uint32_t turn = own - 8; turn <= own + 8; turn += 4) {
        int64_t handler = 0;
        for (uint32_t into = 0; into < 3; into++) {
            vbl = (hybrid_event){EVENT_VBL,
                                 .pc = C_COUNTS + 2 * into,
                                 .sp = BLOCKS + TASK_PRIO - 0x20, /* the original's */
                                 .cycle = turn_at[turn] + 8 * into + 56,
                                 .exact = true,
                                 .regs = {[0] = 77, [13] = BLOCKS, [14] = Vars, [15] = 0x2300}};
            count_with(&vbl);
            assert(Misplaced[EVENT_VBL] == 0 && Clock == vbl.cycle && rd32(TURNS) == turn);
            assert(m68k_get_reg(NULL, M68K_REG_D0) == 77);
            assert(m68k_get_reg(NULL, M68K_REG_A7) == vbl.sp - 6);
            Sync = (hybrid_sync){0};
            assert(run(5));
            /* the rest of the block comes after the handler, however much that is */
            int64_t took = TurnAt[turn + 1] - turn_at[turn] - 36;
            assert(into == 0 || took == handler);
            handler = took;
        }
    }
}

/* A block after a branch that isn't taken is charged 4 cycles less than its instructions take. The
   VBL can still come before the last of them, a nop here, and C has done all of the block then. */
static void test_sync_finds_the_vbl_at_a_blocks_last_instruction(void)
{
    hybrid_event vbl = {EVENT_VBL, .pc = 2, .cycle = frame_start(3) + 128};
    TurnCycles = -4 + 24;
    count_with(&vbl);
    uint32_t turn = 0;
    while (TurnAt[turn + 1] < frame_start(3) + 72)
        turn++;
    vbl = (hybrid_event){EVENT_VBL,
                         .pc = C_COUNTS + 6,
                         .sp = BLOCKS + TASK_PRIO - 0x20,
                         .cycle = TurnAt[turn] + TurnCycles + 56,
                         .exact = true,
                         .regs = {[13] = BLOCKS, [14] = Vars, [15] = 0x2300}};
    count_with(&vbl);
    assert(Misplaced[EVENT_VBL] == 0 && Clock == vbl.cycle && rd32(TURNS) == turn + 1);
    TurnCycles = 36;
}

/* After a branch that isn't taken, a block of one instruction can be charged nothing at all. The
   VBL comes there too. The reference has another A6, as in Unpack, and C keeps its own. */
static void test_sync_finds_the_vbl_at_a_block_without_a_charge(void)
{
    hybrid_event vbl = {EVENT_VBL, .pc = 2, .cycle = frame_start(3) + 128};
    WithNothing = true;
    count_with(&vbl);
    uint32_t turn = 0;
    while (TurnAt[turn + 1] < frame_start(3) + 72)
        turn++;
    vbl = (hybrid_event){EVENT_VBL,
                         .pc = C_NOTHING,
                         .sp = BLOCKS + TASK_PRIO - 0x20,
                         .cycle = TurnAt[turn] + 56,
                         .exact = true,
                         .regs = {[0] = 77, [13] = BLOCKS, [14] = 0x12345, [15] = 0x2300}};
    count_with(&vbl);
    assert(Misplaced[EVENT_VBL] == 0 && Clock == vbl.cycle && rd32(TURNS) == turn);
    Sync = (hybrid_sync){0};
    assert(run(5) && rd32(TURNS) > turn);
    WithNothing = false;
}

/* The reference has a byte from the keyboard controller come before one of the instructions of C's
   two blocks, in the first task or in the second, and its clock is some cycles off. */
static void test_a_byte_comes_at_the_references_instruction_in_c(void)
{
    static const int before[] = {0, 2, 8, 10}, cycles[] = {0, 8, 24, 28};
    for (int i = 0; i < 4 * 2 * 3; i++) {
        int insn = i % 4, task = i / 4 % 2;
        clear();
        CODE(C_READS, 0x5280, 0x1039, LONG(BYTE), 0x4E71, 0x4E71);
        CODE(0x6100, 0x13F8, 0xFC02, LONG(BYTE), /* move.b $FFFC02,BYTE */
             0x08B8, 6, 0xFA11, 0x4E73);         /* bclr #6,$FFFA11; rte */
        wr32(0x118, 0x6100);
        PROGRAM(SPAWN(MAIN, 0, C_READS), SPAWN(MAIN, 0, C_READS));
        host_init();
        assert(run(3));
        hybrid_event events[] = {
            {EVENT_KEYBOARD, .pc = C_READS + (uint32_t)before[insn],
             .sp = BLOCKS + (uint32_t)task * 0x118 + TASK_PRIO - 8,
             .cycle = ReadAt[task] + FRAME_CYCLES + cycles[insn] + 56 + (i / 8 - 1) * 700,
             .byte = 'x'},
            {EVENT_VBL, .pc = 2, .cycle = frame_start(4) + 128}};
        Sync = (hybrid_sync){events, 2, NULL, NULL, NULL};
        assert(run(4));
        assert(Misplaced[EVENT_KEYBOARD] == 0 && rd8(BYTE) == 'x');
        assert(rd8(SEEN + 1) == (!task || insn < 2 ? 'x' : 0));
        assert(rd8(SEEN) == (!task && insn < 2 ? 'x' : 0));
    }
}

/* The original saves what C has left in D1, which the reference has something else for. */
static void test_what_c_leaves_in_registers_doesnt_count(void)
{
    static uint8_t memory[RAM_SIZE];
    static hybrid_event vbl;
    clear();
    CODE(ENTRY_POINT, 0x4FF9, LONG(0x70000), JSR(C_ROUTINE), 0x3F01, /* move.w D1,-(A7) */
         0x7200, INTERRUPTS_ON, 0x5280, 0x60FC); /* moveq #0,D1; addq.l #1,D0; bra back */
    vbl = (hybrid_event){.what = EVENT_VBL,
                         .pc = ENTRY_POINT + 20,
                         .sp = 0x6FFFE,
                         .cycle = 2256,
                         .exact = true,
                         .regs = {[0] = 105, [2] = 0x99, [14] = Vars, [15] = 0x2300}};
    memcpy(memory, ram, sizeof ram);
    memory[0x6FFFE] = 0x12, memory[0x6FFFF] = 0x34;
    Sync = (hybrid_sync){&vbl, 1, NULL, NULL, memory};
    host_init();
    assert(run(1));
    assert(Misplaced[EVENT_VBL] == 0);
    assert(m68k_get_reg(NULL, M68K_REG_D0) == 105 && rd16(0x6FFFE) == 0x1234);
    assert(m68k_get_reg(NULL, M68K_REG_D2) == 0x99);
}

/* A task on Musashi ends, and the VBL comes before each of TaskExit's instructions. The original
   has gone over to the next one's stack by then, here MainLoop's. */
static void test_sync_finds_the_vbl_in_the_end_of_a_task(void)
{
    static const struct {
        uint16_t pc;
        uint32_t d0, a0, a4, a5; /* a0 and a4 are the task, its next and so on */
        bool gone, pushed;       /* A7 is the next one's, with A0 and A4 on it */
    } places[] = {{0x5BD0, 7, 8, 0x44, BLOCKS, false, false},
                  {0x5BD2, 0, 8, 0x44, BLOCKS, false, false},
                  {0x5BD6, 0x116, 8, 0x44, BLOCKS, false, false},
                  {0x5BD8, 0x116, BLOCKS, 0x44, BLOCKS, false, false},
                  {0x5BDA, 0x116, BLOCKS, 0x44, TaskListMain, false, false},
                  {0x5BDE, 0x116, BLOCKS, 0x44, TaskListMain, true, false},
                  {0x5BE2, 0x116, BLOCKS, 0x44, TaskListMain, true, true},
                  {0x5BE4, 0x116, BLOCKS, TaskListMain, TaskListMain, true, true},
                  {0x5BE8, 0x116, TaskListMain, TaskListMain, TaskListMain, true, true},
                  {0x5BEA, 0x116, TaskListMain, TaskListMain, TaskListMain, true, true},
                  {0x5BEE, 0x116, TaskListMain, TaskListMain, TaskListMain, true, true},
                  {0x5BF2, 0x116, BLOCKS, 0x44, TaskListMain, true, false},
                  {0x5BF6, 0x116, BLOCKS, 0x44, TaskListMain, true, false}};
    for (size_t i = 0; i < sizeof places / sizeof *places; i++) {
        clear();
        PROGRAM(SPAWN(MAIN, 0, M_ENDS));
        /* moveq #7,D0; movea.w #8,A0; movea.w #$44,A4; jmp TaskExit */
        CODE(M_ENDS, 0x7007, 0x307C, 8, 0x387C, 0x44, JMP(TASK_EXIT));
        hybrid_event vbl = {EVENT_VBL, .pc = places[i].pc, .sp = BLOCKS + TASK_PRIO, .exact = true};
        if (places[i].gone)
            vbl.sp = 0x6FFF8 - (places[i].pushed ? 8 : 0);
        vbl.cycle = 1200;
        vbl.regs[0] = places[i].d0, vbl.regs[8] = places[i].a0, vbl.regs[12] = places[i].a4;
        vbl.regs[13] = places[i].a5, vbl.regs[14] = Vars, vbl.regs[15] = 0x2300;
        Sync = (hybrid_sync){&vbl, 1, NULL, NULL, NULL};
        host_init();
        assert(run(1));
        assert(Misplaced[EVENT_VBL] == 0 && Clock == vbl.cycle);
        Sync = (hybrid_sync){0};
        assert(run(4));
        assert(rd16(TaskCount) == 0 && rd32(TaskListMain) == TaskListMain);
    }
}

/* The original clears a bit in what C has left, and never reads that before it loads the register.
 */
static void test_a_change_to_what_c_leaves_doesnt_count(void)
{
    static hybrid_event vbl;
    clear();
    CODE(ENTRY_POINT, 0x4FF9, LONG(0x70000), JSR(C_ROUTINE), 0x7400, /* moveq #0,D2 */
         0x08C1, 0x0001, INTERRUPTS_ON, 0x5280, 0x60FC); /* bset #1,D1; addq.l #1,D0; bra back */
    vbl = (hybrid_event){.what = EVENT_VBL,
                         .pc = ENTRY_POINT + 22,
                         .sp = 0x70000,
                         .cycle = 2256,
                         .exact = true,
                         .regs = {[0] = 105, [1] = 0x1236, [14] = Vars, [15] = 0x2300}};
    Sync = (hybrid_sync){&vbl, 1, NULL, NULL, NULL};
    host_init();
    assert(run(1));
    assert(Misplaced[EVENT_VBL] == 0);
    assert(m68k_get_reg(NULL, M68K_REG_D1) == 0x1236);

    vbl.regs[2] = 1; /* but this one is the original's */
    clear();
    CODE(ENTRY_POINT, 0x4FF9, LONG(0x70000), JSR(C_ROUTINE), 0x7400, 0x08C1, 0x0001, INTERRUPTS_ON,
         0x5280, 0x60FC);
    Sync = (hybrid_sync){&vbl, 1, NULL, NULL, NULL};
    host_init();
    assert(run(1));
    assert(Misplaced[EVENT_VBL] == 1);
}

/* After the VBL's place, the original saves something else that C has left at the same address. The
   look ahead gets there, and then it's undone. */
static void test_what_the_look_ahead_saves_doesnt_count(void)
{
    static uint8_t memory[RAM_SIZE];
    static hybrid_event vbl;
    clear();
    CODE(ENTRY_POINT, 0x4FF9, LONG(0x70000), JSR(C_ROUTINE), 0x3F01, /* move.w D1,-(A7) */
         INTERRUPTS_ON, 0x303C, 3000, 0x51C8, 0xFFFE, /* move.w #3000,D0; dbra to itself */
         0x4E71, 0x548F, 0x3F02, 0x60FE);             /* nop; addq.l #2,A7; move.w D2,-(A7) */
    vbl = (hybrid_event){.what = EVENT_VBL,
                         .pc = ENTRY_POINT + 26,
                         .sp = 0x6FFFE,
                         .cycle = 36200,
                         .exact = true,
                         .regs = {[0] = 0xFFFF, [1] = 0x1234, [14] = Vars, [15] = 0x2300}};
    memcpy(memory, ram, sizeof ram);
    memory[0x6FFFE] = 0x12, memory[0x6FFFF] = 0x34;
    Sync = (hybrid_sync){&vbl, 1, NULL, NULL, memory};
    host_init();
    assert(run(1));
    assert(Misplaced[EVENT_VBL] == 0);
    assert(rd16(0x6FFFE) == 0x1234);
}

/* The same address, in C and on Musashi. */
static void test_a_routine_can_be_left_to_the_original(void)
{
    for (int c = 0; c < 2; c++) {
        clear();
        CODE(C_ROUTINE, WRITE('m'), 0x7005, 0x4E75); /* moveq #5,D0; rts */
        CODE(ENTRY_POINT, 0x4FF9, LONG(0x70000), JSR(C_ROUTINE), INTERRUPTS_ON, 0x60FE);
        LeftOut = c ? 0 : C_ROUTINE;
        host_init();
        assert(run(1));
        assert(m68k_get_reg(NULL, M68K_REG_D0) == 5 && strcmp(written(), c ? "c" : "m") == 0);
    }
}

/* The interrupt is over as the 68000 has it: every register, the flags and the stack. */
static void test_a_handler_in_c_gives_everything_back(void)
{
    clear();
    wr32(0x70, C_VBL);
    CODE(ENTRY_POINT, 0x4FF9, LONG(0x70000), 0x203C, LONG(0x12345678), /* move.l #$12345678,D0 */
         0x223C, LONG(1), 0x243C, LONG(2), 0x207C, LONG(0x8888),       /* D1, D2, A0 */
         0x287C, LONG(0xCCCC), 0x2A7C, LONG(0x5555),                   /* A4, A5 */
         0x46FC, 0x2315, 0x60FE);                                      /* X, Z and C are set */
    host_init();
    assert(run(3));
    assert(rd32(FrameCount) == 2 && rd32(SAVED) == 0x12345678 && rd32(SAVED + 4) == 1);
    assert(rd32(SAVED + 8) == 2 && rd32(SAVED + 12) == 0x8888);
    assert(m68k_get_reg(NULL, M68K_REG_D0) == 0x12345678);
    assert(m68k_get_reg(NULL, M68K_REG_A0) == 0x8888 && m68k_get_reg(NULL, M68K_REG_A4) == 0xCCCC);
    assert(m68k_get_reg(NULL, M68K_REG_A5) == 0x5555);
    assert(m68k_get_reg(NULL, M68K_REG_A7) == 0x6FFFA && rd16(0x6FFFA) == 0x2315); /* the third's */
}

/* A program that starts in C stays there, with its interrupts, until a task on Musashi runs. */
static void test_the_c_frontier_is_the_frame_before_musashi_first_runs(void)
{
    clear();
    PROGRAM(SPAWN(MAIN, 0, C_WAITS));
    host_init();
    assert(run(3));
    assert(Frontier.frame == 0 && Frontier.pc == ENTRY_POINT);

    clear();
    wr32(0x70, C_VBL);
    M_WAITS(M_LATE, 'm');
    host_init();
    m68k_set_reg(M68K_REG_PC, C_MAIN);
    assert(run(3));
    assert(!Frontier.pc && strcmp(written(), "") == 0);
    assert(run(6));
    assert(Frontier.frame == 2 && Frontier.pc == M_LATE && written()[0] == 'm');
}

/* C calls it, and it's left to the original. So it gets its parameters in registers, and leaves its
   result in one. */
static void test_c_calls_the_original_of_what_is_left_out(void)
{
    for (int c = 0; c < 2; c++) {
        clear();
        CODE(C_DOUBLES, 0xD040, 0x3200, 0x4E75); /* add.w D0,D0; move.w D0,D1; rts */
        CODE(ENTRY_POINT, 0x4FF9, LONG(0x70000), JSR(C_CALLS), INTERRUPTS_ON, 0x60FE);
        LeftOut = c ? 0 : C_DOUBLES;
        host_init();
        assert(run(1));
        assert(rd32(TURNS) == 42 && rd32(SIGNAL) == (c ? 1 : 0));
    }
}

int main(void)
{
    test_tasks_of_both_kinds_take_turns_in_all_lists();
    test_each_kind_spawns_waits_for_and_ends_the_other();
    test_a_task_that_has_ended_makes_room_for_another();
    test_a_task_can_start_in_the_block_of_one_that_is_ending();
    test_the_vbl_comes_in_the_middle_of_c();
    test_a_nested_vbl_in_c_takes_the_short_path();
    test_a_vbl_comes_again_where_a_handler_returns_to_c();
    test_sync_finds_the_vbl_in_c();
    test_sync_finds_the_vbl_at_a_blocks_last_instruction();
    test_sync_finds_the_vbl_at_a_block_without_a_charge();
    test_a_byte_comes_at_the_references_instruction_in_c();
    test_sync_finds_the_vbl_in_the_end_of_a_task();
    test_what_c_leaves_in_registers_doesnt_count();
    test_a_change_to_what_c_leaves_doesnt_count();
    test_what_the_look_ahead_saves_doesnt_count();
    test_a_routine_can_be_left_to_the_original();
    test_c_calls_the_original_of_what_is_left_out();
    test_a_handler_in_c_gives_everything_back();
    test_the_c_frontier_is_the_frame_before_musashi_first_runs();
    return 0;
}
