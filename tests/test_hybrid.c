/* The hybrid (hybrid.h) on small programs of our own in place of the game, so no disk image is
   needed. Each starts at the entry point and leaves its results from $7000 on.
   test_hybrid data runs the game itself, without a reference (tools/parity.c has that). It exits
   with 77 without RODLAND_DISK. */
#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "disk.h"
#include "hybrid.h"
#include "mem.h"

#define ENTRY_POINT 0x4EB4
#define FRAMES_SEEN 0x7000
#define LINES_SEEN 0x7002
#define RESULT 0x7004
#define DONE 0x7008
#define BYTES 0x7010 /* from the keyboard controller */

/* The game's */
#define DEMO_MODE 0x13706
#define DEMO_INDEX 0x1371C

#define SPIN 0x60FE                  /* bra to itself */
#define INTERRUPTS_ON 0x46FC, 0x2300 /* move #$2300,SR */
#define COUNT(a) 0x5279, 0x0000, a   /* addq.w #1,a */
#define RTE 0x4E73
#define CODE(a, ...)                                                                               \
    put(a, (const uint16_t[]){__VA_ARGS__}, sizeof (uint16_t[]){__VA_ARGS__} / sizeof(uint16_t))

static char Err[200];

static void put(uint32_t a, const uint16_t *words, size_t n)
{
    for (size_t i = 0; i < n; i++)
        wr16(a + 2 * (uint32_t)i, words[i]);
}

/* An empty memory, but for a VBL handler that counts. */
static void clear(void)
{
    memset(ram, 0, sizeof ram);
    Sync = (hybrid_sync){0};
    VblHook = NULL;
    wr32(0x70, 0x6000);
    CODE(0x6000, COUNT(FRAMES_SEEN), RTE);
}

/* Runs the program from the entry point to the start of frame last. It gets a stack first. */
#define RUN(last, ...)                                                                             \
    (CODE(ENTRY_POINT, 0x4FF9, 0x0007, 0x0000 /* lea $70000,A7 */, __VA_ARGS__), host_init(),      \
     host_run(last, Err, sizeof Err))

static int64_t Starts[10];
static void note_start(void) { Starts[Frame] = Clock; }

/* One VBL is pending at the entry point, and then they come at 50 Hz. */
static void test_the_vbl_comes_once_a_frame(void)
{
    clear();
    VblHook = note_start;
    assert(RUN(5, INTERRUPTS_ON, SPIN));
    assert(rd16(FRAMES_SEEN) == 4); /* the fifth's handler hasn't run yet */
    assert(Starts[1] < 200);
    for (int n = 3; n <= 5; n++) {
        int64_t length = Starts[n] - Starts[n - 1];
        assert(length > 160256 - 20 && length < 160256 + 20);
    }
}

/* Every 50 lines of the 200 that the picture has. */
static void test_timer_b_counts_the_lines_of_the_picture(void)
{
    clear();
    wr32(0x120, 0x6100);
    CODE(0x6100, COUNT(LINES_SEEN), 0x08B9, 0, 0xFFFF, 0xFA0F /* bclr #0,$FFFA0F */, RTE);
    assert(RUN(6, 0x13FC, 50, 0xFFFF, 0xFA21, /* move.b #50,$FFFA21 */
               0x13FC, 8, 0xFFFF, 0xFA1B,     /* move.b #8,$FFFA1B */
               0x08F9, 0, 0xFFFF, 0xFA07,     /* bset #0,$FFFA07 */
               0x08F9, 0, 0xFFFF, 0xFA13,     /* bset #0,$FFFA13 */
               INTERRUPTS_ON, SPIN));
    assert(rd16(LINES_SEEN) == 4 * 4); /* frames 2 to 5 */
}

/* Timer B's interrupt has come but is masked, and turning it off takes it back. */
static void test_turning_timer_b_off_drops_its_interrupt(void)
{
    clear();
    wr32(0x120, 0x6100);
    CODE(0x6100, COUNT(LINES_SEEN), 0x08B9, 0, 0xFFFF, 0xFA0F /* bclr #0,$FFFA0F */, RTE);
    assert(RUN(4, 0x46FC, 0x2700,              /* move #$2700,SR */
               0x13FC, 1, 0xFFFF, 0xFA21,      /* move.b #1,$FFFA21 */
               0x13FC, 8, 0xFFFF, 0xFA1B,      /* move.b #8,$FFFA1B */
               0x08F9, 0, 0xFFFF, 0xFA07,      /* bset #0,$FFFA07 */
               0x08F9, 0, 0xFFFF, 0xFA13,      /* bset #0,$FFFA13 */
               0x303C, 0xFFFF, 0x51C8, 0xFFFE, /* move.w #-1,D0; dbra D0 to itself: 5 frames */
               0x13FC, 0, 0xFFFF, 0xFA1B,      /* move.b #0,$FFFA1B */
               0x08B9, 0, 0xFFFF, 0xFA07,      /* bclr #0,$FFFA07 */
               0x08F9, 0, 0xFFFF, 0xFA07,      /* bset #0,$FFFA07 */
               INTERRUPTS_ON, SPIN));
    assert(rd16(LINES_SEEN) == 0);
}

/* The VBL handler asks, and waits for the answer: the keyboard controller's interrupt comes in the
   middle of it. */
static void test_the_joystick_reply_interrupts_the_vbl_handler(void)
{
    clear();
    wr32(0x118, 0x6200);
    CODE(0x6200, 0x12F9, 0xFFFF, 0xFC02,       /* move.b $FFFC02,(A1)+ */
         0x08B9, 6, 0xFFFF, 0xFA11, RTE);      /* bclr #6,$FFFA11 */
    CODE(0x6000, 0x13FC, 0x16, 0xFFFF, 0xFC02, /* move.b #$16,$FFFC02 */
         0xB3FC, 0x0000, BYTES + 3, 0x65F8,    /* cmpa.l #BYTES+3,A1; bcs back */
         COUNT(FRAMES_SEEN), RTE);
    Joystick[0] = 0x04, Joystick[1] = 0x88;
    assert(RUN(3, 0x43F9, 0x0000, BYTES /* lea BYTES,A1 */, INTERRUPTS_ON, SPIN));
    assert(rd16(FRAMES_SEEN) == 2);
    assert(memcmp(ram + BYTES, "\xFD\x04\x88", 3) == 0);
}

#define DISK_IO_CALL 0x4EB9, 0x0000, 0xF518
#define TO_20000 0x41F9, 0x0002, 0x0000 /* lea $20000,A0 */

/* The disk turns 5 times a second, which is 10 frames for a track's 10 sectors. So 20 of them take
   20 frames at least. */
static void test_a_load_takes_its_time_and_frames_go_on(void)
{
    clear();
    for (unsigned i = 0; i < DISK_SIZE; i++)
        disk[i] = (uint8_t)(i / SECTOR_SIZE + i);
    assert(RUN(20, INTERRUPTS_ON, 0x70FF, 0x721E, 0x7414, 0x7600, /* D0 to D3: -1, 30, 20, 0 */
               TO_20000, DISK_IO_CALL, 0x23C0, 0x0000, RESULT, COUNT(DONE), SPIN));
    assert(rd16(DONE) == 0 && rd16(FRAMES_SEEN) == 19);
    assert(host_run(40, Err, sizeof Err));
    assert(rd16(DONE) == 1 && rd32(RESULT) == 0);
    assert(memcmp(ram + 0x20000, disk + 30 * SECTOR_SIZE, 20 * SECTOR_SIZE) == 0);
    assert(ram[0x20000 + 20 * SECTOR_SIZE] == 0);
}

static void test_what_the_game_writes_goes_to_the_disk(void)
{
    clear();
    memset(disk, 0, sizeof disk);
    memset(ram + 0x20000, 0x5A, SECTOR_SIZE);
    assert(RUN(20, INTERRUPTS_ON, 0x323C, 0x031F, 0x7401, 0x7601, /* D1 to D3: $31F, 1, 1 */
               TO_20000, DISK_IO_CALL, SPIN));
    assert(disk[0x31F * SECTOR_SIZE] == 0x5A && disk[0x320 * SECTOR_SIZE - 1] == 0x5A);
    assert(disk[0x31F * SECTOR_SIZE - 1] == 0 && disk[0x320 * SECTOR_SIZE] == 0);
}

/* The port has no floppy controller, no system ROM, and nothing past the end of memory. */
static void test_what_isnt_there_stops_it_with_the_reason(void)
{
    clear();
    assert(!RUN(9, 0x4EF9, 0x00E0, 0x0030)); /* jmp $E00030 */
    assert(strstr(Err, "$E00030"));
    clear();
    assert(!RUN(9, 0x4AFC)); /* an illegal instruction, and its vector is 0 */
    assert(strstr(Err, "$000000"));
    clear();
    assert(!RUN(9, 0x7200, 0x7401, 0x7602, TO_20000, DISK_IO_CALL)); /* formats a track */
    assert(strstr(Err, "DiskIo"));
    clear();
    assert(!RUN(9, 0x7200, 0x7402, 0x7600, 0x41F9, 0x0007, 0xFE00, DISK_IO_CALL));
    assert(strstr(Err, "$07FE00")); /* the second sector would be past the end */
}

static void test_writes_past_the_end_are_dropped(void)
{
    clear();
    assert(RUN(1, 0x23FC, 0x1234, 0x5678, 0x0020, 0x0000, /* move.l #$12345678,$200000 */
               0x23F9, 0x0020, 0x0000, 0x0000, RESULT,    /* move.l $200000,RESULT */
               INTERRUPTS_ON, SPIN));
    assert(rd32(RESULT) == 0 && rd32(0) == 0);
}

/* A reference's VBL comes at the 1,000th turn of a loop, and not where the port's clock has it. */
static void test_sync_puts_the_vbl_where_the_reference_has_it(void)
{
    static const hybrid_event vbl = {.what = EVENT_VBL,
                                     .pc = ENTRY_POINT + 12,
                                     .sp = 0x70000,
                                     .cycle = 25000,
                                     .exact = true,
                                     .regs = {[0] = 1000, [14] = 0x12470, [15] = 0x2300}};
    clear();
    CODE(0x6000, 0x23C0, 0x0000, RESULT, RTE); /* move.l D0,RESULT */
    Sync = (hybrid_sync){&vbl, 1, NULL};
    assert(RUN(1, 0x7000, INTERRUPTS_ON, 0x5280, 0x60FC)); /* addq.l #1,D0; bra back */
    assert(Misplaced[EVENT_VBL] == 0 && Clock == 25000);
    Sync = (hybrid_sync){0};
    assert(host_run(2, Err, sizeof Err));
    assert(rd32(RESULT) == 1000);
}

/* The port's own clock takes it through the title, the pictures and a demo, and on to the second
   demo's turn. On the way, from about frame 3,700 on, it draws through a null pointer. */
static void test_the_game_shows_itself(const char *path)
{
    static uint8_t file[4 << 20];
    FILE *f = fopen(path, "rb");
    assert(f);
    size_t size = fread(file, 1, sizeof file, f);
    fclose(f);
    assert(disk_load(file, size, Err, sizeof Err));
    Sync = (hybrid_sync){0};
    VblHook = NULL;
    host_init();
    assert(host_run(3000, Err, sizeof Err));
    assert(rd8(DEMO_MODE) && rd16(DEMO_INDEX) == 0);
    assert(host_run(4500, Err, sizeof Err));
    assert(!rd8(DEMO_MODE) && rd16(DEMO_INDEX) == 1);
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "data")) {
        const char *path = getenv("RODLAND_DISK");
        if (!path || !*path)
            return 77;
        test_the_game_shows_itself(path);
        return 0;
    }
    test_the_vbl_comes_once_a_frame();
    test_timer_b_counts_the_lines_of_the_picture();
    test_turning_timer_b_off_drops_its_interrupt();
    test_the_joystick_reply_interrupts_the_vbl_handler();
    test_a_load_takes_its_time_and_frames_go_on();
    test_what_the_game_writes_goes_to_the_disk();
    test_what_isnt_there_stops_it_with_the_reason();
    test_writes_past_the_end_are_dropped();
    test_sync_puts_the_vbl_where_the_reference_has_it();
    return 0;
}
