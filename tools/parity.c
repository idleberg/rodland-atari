/* parity [--poke FRAME ADDRESS | --no-sync | --original NAME] LOG REF: replays
   an input log on the hybrid from the entry point, and compares it with the reference that `mise
   run capture` wrote to the folder REF (ADR 0007). Run from the repo root, for re/symbols.txt.
   Never shipped.

   REF/trace.txt decides where each frame starts, where each byte from the keyboard controller
   comes, and when a load is over (ADR 0008). Memory, the palette, the screen address and the sound
   chip's registers are compared at the start of each settled frame's VBL handler. So is the picture
   that the frame before showed, where the log has a SHOT. parity stops at the first difference
   outside the parity mask, and names it. --poke changes the byte at ADDRESS, in hex, at the start
   of FRAME, and parity has to fail then.

   It also reports the catch-up ticks, and the model misses: where the port's own clock would have
   had a VBL at another instruction than the reference. The ones that count are those that change
   how many ticks a frame gets.

   With --no-sync, the port's own clock decides where the interrupts come. Only the loads last as
   long as in the reference: that's the disk's time, and with another the log's inputs would come at
   the wrong moments. Memory isn't compared, because it has traces of what each VBL interrupted.
   What's reported is how long every frame gets the ticks that it has in the reference.

   Both end with the C frontier: the last frame before Musashi first ran an instruction of the
   original, and which one that was.

   With --original, the routine or task of that name in re/symbols.txt runs on Musashi, and not in
   C. What's in one trap with it does, too. The name can be all, and then nothing runs in C but
   DiskIo.

   Exits 0 on parity, 1 on a difference or a reference that ends before the log, 2 on bad arguments,
   and 77 (skip) without RODLAND_DISK or the reference. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "disk.h"
#include "game.h"
#include "hybrid.h"
#include "m68k.h"
#include "machine.h"
#include "mem.h"
#include "ref.h"
#include "scheduler.h"
#include "traps.h"
#include "video.h"

/* A frame of the reference, as tools/capture.c has it. */
#define FRAME_SIZE 0x80074
#define DUMP_PALETTE 0x80000
#define DUMP_SCREEN 0x80020
#define DUMP_PSG 0x80024
#define DUMP_REGS 0x80034 /* D0-A7, longs. SR is on the stack */

#define MAIN_STACK_END (MainStack + 0x100)

#define MAX_EVENTS 32 /* in a frame */
#define MAX_SYMBOLS 4096
#define MAX_STACKS 256
#define BLOCK 0x1000u

typedef struct {
    hybrid_event events[MAX_EVENTS]; /* from its start to the next one's */
    int count;
    uint32_t pc; /* what its VBL interrupted */
} frame;

typedef struct {
    char what; /* J, K or S, as in the log */
    long frame;
    unsigned a, b;
} input;

static frame *Frames; /* [1..Last], and [0] from the entry point to frame 1 */
static input *Inputs;
static long InputCount, End, Last, Settled, LastSettled, Longest, LongestAt; /* End is the log's */
static bool NoSync;
typedef struct {
    uint16_t run;            /* TicksRun */
    int per_picture;         /* FramesPerPicture */
    long catch_ups, overdue; /* catch-up ticks, and those that weren't due anyway */
} ticks;
static ticks Ticks, RefTicks;
static long Parted; /* with --no-sync, the first frame that didn't get the reference's ticks */
static struct {     /* how the port's own clock does (ADR 0008) */
    long vbls, misses, tick_misses;
    int64_t sum, most; /* cycles that it's off */
} Model;
static bool OwnRunning; /* VblRunning where the port's own clock has the next VBL */
static const char *RefDir;
static long Pictures; /* that match */
static ref_reader *Ref;
static const uint8_t *Dump; /* the reference at the start of the next frame */
static long PokeFrame;
static uint32_t PokeAt;
static struct {
    uint32_t addr;
    char name[64];
} Symbols[MAX_SYMBOLS];
static int SymbolCount;

static void die(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    fputs("parity: ", stderr);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
    exit(1);
}

static FILE *open_file(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        die("can't read %s", path);
    return f;
}

/* Room for one more in an array of count, which grows to a power of two at a time. */
static void *grow(void *array, long count, size_t size)
{
    if (count & (count - 1))
        return array;
    if (!(array = realloc(array, (size_t)(count ? count * 2 : 1) * size)))
        die("out of memory");
    return array;
}

/* --- The run --- */

static void read_log(const char *path)
{
    FILE *f = open_file(path);
    char line[256];
    while (fgets(line, sizeof line, f)) {
        input in = {.what = line[0]};
        if (sscanf(line, "END %ld", &End) == 1 ||
            (sscanf(line, "JOY %ld %x %x", &in.frame, &in.a, &in.b) != 3 &&
             sscanf(line, "KEY %ld %x", &in.frame, &in.a) != 2 &&
             sscanf(line, "SHOT %ld", &in.frame) != 1))
            continue;
        Inputs = grow(Inputs, InputCount, sizeof *Inputs);
        Inputs[InputCount++] = in;
    }
    fclose(f);
}

/* The next line of a kind from *at on, up to frame n, or NULL. */
static const input *next_input(char what, long *at, long n)
{
    for (; *at < InputCount && Inputs[*at].frame <= n; ++*at)
        if (Inputs[*at].what == what)
            return &Inputs[(*at)++];
    return NULL;
}

/* The trace says when something comes, and the log what it is. */
static void read_trace(const char *path)
{
    FILE *f = open_file(path);
    char line[4096], what[8];
    long traced = 0, next_joy = 0, next_key = 0;
    int port = 2; /* whose byte of the joystick reply is next, or 2 */
    unsigned pc, sp, cycle, joy[2] = {0, 0};
    const input *in;
    Frames = grow(NULL, 0, sizeof *Frames);
    Frames[0].count = 0;
    while (fgets(line, sizeof line, f)) {
        long n;
        if (line[0] == '#')
            continue;
        if (sscanf(line, "%ld %x %x %u", &n, &pc, &sp, &cycle) != 4 || n != ++traced)
            die("%s: frame %ld is missing", path, traced);
        Frames = grow(Frames, n, sizeof *Frames);
        frame *fr = &Frames[n], *before = fr - 1;
        *fr = (frame){.pc = pc};
        before->events[before->count++] =
            (hybrid_event){EVENT_VBL, .pc = pc, .sp = sp, .cycle = frame_start(n) + cycle};
        int64_t last = frame_start(n) + cycle;
        while ((in = next_input('J', &next_joy, n)))
            joy[0] = in->a, joy[1] = in->b;
        for (const char *p = line; (p = strchr(p, '|')); p++) {
            if (fr->count == MAX_EVENTS - 1 ||
                sscanf(p, "| %7s %x %x %u", what, &pc, &sp, &cycle) != 4)
                die("%s: frame %ld can't be read", path, n);
            hybrid_event e = {EVENT_KEYBOARD, .pc = pc, .sp = sp, .cycle = frame_start(n) + cycle};
            /* the picture's next frame has begun, and the handler hasn't: it's held back */
            if (e.cycle < last)
                e.cycle = frame_start(n + 1) + cycle;
            last = e.cycle;
            if (!strcmp(what, "DISK")) {
                e.what = EVENT_LOADED;
            } else if (port < 2) {
                e.byte = (uint8_t)joy[port++];
            } else if (!strcmp(what, "FD")) {
                e.byte = 0xFD, port = 0;
            } else { /* a key, of this frame or the one before, unless the log has no more */
                while ((in = next_input('K', &next_key, n)) && in->frame < n - 1)
                    ;
                if (!in)
                    continue;
                e.byte = (uint8_t)in->a;
            }
            fr->events[fr->count++] = e;
        }
    }
    fclose(f);
    Last = End && End < traced ? End : traced;
    if (Last < 1)
        die("no frames in %s", path);
}

/* --- Names --- */

static void read_symbols(const char *path)
{
    FILE *f = open_file(path);
    char line[256];
    unsigned a;
    while (fgets(line, sizeof line, f) && SymbolCount < MAX_SYMBOLS)
        if (sscanf(line, "%x %63s", &a, Symbols[SymbolCount].name) == 2)
            Symbols[SymbolCount++].addr = a;
    fclose(f);
}

/* The last symbol at or below a. The file is in order. */
static int symbol(uint32_t a)
{
    int i = 0;
    while (i + 1 < SymbolCount && Symbols[i + 1].addr <= a)
        i++;
    return i;
}

/* For --original. */
static void leave_out(const char *name)
{
    int s = 0;
    while (s < SymbolCount && strcmp(Symbols[s].name, name))
        s++;
    for (const trap *t = Traps; s < SymbolCount && t < Traps + TrapCount; t++)
        if (t->kind != TRAP_EXACT && Symbols[s].addr >= t->addr && Symbols[s].addr < t->end)
            LeftOut = trap_whole(t)->addr;
    if (!strcmp(name, "all"))
        LeftOut = EVERYTHING;
    if (!LeftOut)
        die("%s isn't in C", name);
}

/* --- The compare --- */

/* The VBL found the original between two task steps, or waiting for a load. */
static bool settled(uint32_t pc)
{
    return (pc >= 0x5BAC && pc < 0x5BD0) || /* the task lists and Yield */
           (pc >= 0x5BFA && pc < 0x5C1E) || /* the waits */
           (pc >= 0x4EFE && pc < 0x4F04) || /* MainLoop */
           (pc >= DISK_IO && pc < DISK_IO_END) ||
           /* a step of TaskHud is over: it held the VBL back while it drew, and has just let it in
              again (move #$2300,SR), with only an rts before it yields */
           (pc >= 0xB978 && pc < 0xBCAE && rd32(pc - 4) == 0x46FC2300 && rd16(pc) == 0x4E75);
}

static bool differs(long n, const char *what, uint32_t at, uint8_t ref, uint8_t port)
{
    printf("parity: frame %ld: %s+$%X differs: reference $%02X, port $%02X\n", n, what,
           (unsigned)at, ref, port);
    return false;
}

/* A run of the hardware's registers. */
static bool same(long n, const char *what, const uint8_t *ref, const uint8_t *port, uint32_t size)
{
    for (uint32_t i = 0; i < size; i++)
        if (ref[i] != port[i])
            return differs(n, what, i, ref[i], port[i]);
    return true;
}

/* --- The tasks' stacks --- */

/* A stack: what's live is in [sp, high), and what's below it is dead, or C's. What its task has
   saved as its A7 is dead too while that runs: Yield writes it again. */
typedef struct {
    uint32_t low, sp, high;
    bool runs;
} stack;

static stack Stacks[MAX_STACKS];
static int StackCount;

/* sp is what the stack's task saved when it last let others run. The one that's running is at the
   CPU's A7, and a main task that the VBL handler has interrupted for a tick where that left it. In
   a load, all that DiskIo has there is dead: the port never runs it. Where C is at work, or waits,
   only what was there before it is the original's (ADR 0006). */
static void add_stack(uint32_t low, uint32_t high, uint32_t sp)
{
    uint32_t a7 = m68k_get_reg(NULL, M68K_REG_A7), ticking = rd32(TaskListVbl + TASK_SP);
    bool runs = false;
    if (rd8(VblRunning) && ticking > low && ticking <= high)
        sp = ticking, runs = true;
    if (a7 > low && a7 <= high)
        sp = a7, runs = true;
    if (Load.on && Load.sp > low && Load.sp <= high)
        sp = Load.sp;
    if (sched_c_stack(low))
        sp = sched_c_stack(low);
    if (StackCount == MAX_STACKS || low >= sp || sp > high || high > RAM_SIZE)
        die("frame %ld: the task lists are damaged", Frame);
    Stacks[StackCount++] = (stack){low, sp, high, runs};
}

static void find_stacks(void)
{
    static const uint32_t lists[] = {TaskListMain, TaskListVbl, TaskListFrame};
    StackCount = 0;
    add_stack(MainStack, MAIN_STACK_END, rd32(TaskListMain + TASK_SP));
    for (int i = 0; i < 3; i++)
        for (uint32_t t = rd32(lists[i]); t != lists[i]; t = rd32(t))
            add_stack(t + TASK_STACK, t + TASK_PRIO, rd32(t + TASK_SP));
}

/* For Sync: what's live on them has where each task goes on. */
static bool tasks_there(void)
{
    find_stacks();
    for (const stack *s = Stacks; s < Stacks + StackCount; s++)
        for (uint32_t a = s->sp; a < s->high; a++)
            if (ram[a] != Dump[a] && !host_garbage(a))
                return false;
    return true;
}

/* --- The parity mask (ticket 05 has the reasons) --- */

static bool Masked[RAM_SIZE];

/* What ended tasks left on their stacks. A byte stays masked while the port still has it. */
static struct {
    bool on;
    uint8_t byte;
} Residue[RAM_SIZE];

/* For TaskExitHook. */
static void leave_stack(uint32_t task)
{
    for (uint32_t a = task + TASK_SP; a < task + TASK_PRIO && a < RAM_SIZE; a++)
        Residue[a].on = true, Residue[a].byte = ram[a];
}

static void mask(uint32_t from, uint32_t to) { memset(Masked + from, 1, to - from); }

static void make_mask(void)
{
    memset(Masked, 0, sizeof Masked);
    mask(0x13842, 0x1385A); /* the registers that TimerBInt interrupted */
    mask(0x13882, 0x13892); /* ...and KeyboardInt */
    find_stacks();
    for (const stack *s = Stacks; s < Stacks + StackCount; s++) {
        mask(s->low, s->sp);
        if (s->low != MainStack && (s->runs || sched_c_stack(s->low)))
            mask(s->low - TASK_STACK + TASK_SP, s->low);
    }
    if (LeftOut) { /* C calls it where the original may have jumped: 4 bytes lower, for a VBL's A7
                    */
        mask(TaskListVbl + TASK_SP, TaskListVbl + TASK_SP + 4);
        mask(TaskListFrame + TASK_SP, TaskListFrame + TASK_SP + 4);
    }
    if (Load.on) {
        mask(Load.to, Load.to + Load.size);
        mask(0x43E, 0x440);   /* set while DiskIo works, as the system ROM's own code does */
        mask(0xFA1A, 0xFA1C); /* where the head is */
    }
}

static bool residue(uint32_t a) { return Residue[a].on && Residue[a].byte == ram[a]; }
static bool masked(uint32_t a) { return Masked[a] || residue(a); }

/* After a frame that matches, the port gets what the original's ended tasks left. A new object can
   have their memory, and some start without setting all of it, such as the badge of the EXTRA
   bonus. ponytail: one that gets it in the same frame in which the task ended has the port's own.
 */
static void take_residue(void)
{
    for (uint32_t a = 0; a < RAM_SIZE; a++)
        if (Residue[a].on && !Masked[a]) {
            if (residue(a))
                ram[a] = Dump[a];
            Residue[a].on = false;
        }
}

/* True if the port matches Dump, the reference at the start of frame n. */
static bool compare(long n)
{
    const uint8_t screen[4] = {0, Io[IO_SCREEN_HIGH], Io[IO_SCREEN_MID]};
    make_mask();
    for (uint32_t block = 0; block < RAM_SIZE; block += BLOCK) {
        if (!memcmp(ram + block, Dump + block, BLOCK)) /* most of them, and it's much faster */
            continue;
        for (uint32_t a = block; a < block + BLOCK; a++)
            if (ram[a] != Dump[a] && !masked(a)) {
                char what[100];
                int s = symbol(a);
                snprintf(what, sizeof what, "$%06X, %s", (unsigned)a, Symbols[s].name);
                return differs(n, what, a - Symbols[s].addr, Dump[a], ram[a]);
            }
    }
    return same(n, "the palette", Dump + DUMP_PALETTE, Io + IO_PALETTE, 32) &&
           same(n, "the screen address", Dump + DUMP_SCREEN, screen, 4) &&
           same(n, "the sound chip", Dump + DUMP_PSG, Psg, 16);
}

/* Compares the picture that frame n - 1 showed with Hatari's, if the log has a SHOT n. Hatari's has
   each pixel twice in both directions. */
static bool compare_picture(long n)
{
    static uint32_t port[SCREEN_H][SCREEN_W];
    static long next;
    const input *in;
    char path[4096];
    while ((in = next_input('S', &next, n)) && in->frame < n)
        ;
    if (!in)
        return true;
    snprintf(path, sizeof path, "%s/shot_%ld.png", RefDir, n);
    SDL_Surface *png = SDL_LoadPNG(path), *shot = SDL_ConvertSurface(png, SDL_PIXELFORMAT_XRGB8888);
    if (!shot || shot->w != 2 * SCREEN_W || shot->h != 2 * SCREEN_H)
        die("%s isn't there, or isn't a picture of the right size: capture the run again", path);
    video_draw(Picture, port);
    for (int y = 0; y < shot->h; y++) {
        const uint32_t *row = (const uint32_t *)((const uint8_t *)shot->pixels + y * shot->pitch);
        for (int x = 0; x < shot->w; x++)
            if ((row[x] & 0xFFFFFF) != port[y / 2][x / 2]) {
                printf("parity: frame %ld: the picture differs at %d,%d: reference #%06X, port "
                       "#%06X\n",
                       n, x / 2, y / 2, (unsigned)row[x] & 0xFFFFFF, (unsigned)port[y / 2][x / 2]);
                return false;
            }
    }
    SDL_DestroySurface(shot);
    SDL_DestroySurface(png);
    Pictures++;
    return true;
}

static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint32_t be32(const uint8_t *p) { return (uint32_t)be16(p) << 16 | be16(p + 2); }

/* For Sync. */
static void own_vbl(void) { OwnRunning = rd8(VblRunning); }

/* Counts the ticks that the frame before got, from the memory at the start of this one. The VBL
   handler runs as many as frames have passed, once there are enough for a picture, and all but the
   first are catch-up ticks. In a level, that's two every second frame. It runs none if it
   interrupted an earlier one that's still at work. */
static int count_ticks(ticks *t, const uint8_t *memory)
{
    uint16_t run = be16(memory + TicksRun);
    int got = (uint16_t)(run - t->run);
    if (got > 1)
        t->catch_ups += got - 1;
    if (t->per_picture && got > t->per_picture)
        t->overdue += got - t->per_picture;
    t->run = run;
    t->per_picture = be16(memory + FramesPerPicture);
    return got;
}

/* How the port's own clock did at this VBL. */
static void count_misses(void)
{
    if (!OwnVbl.known)
        return;
    int64_t off = llabs(OwnVbl.off);
    Model.vbls++;
    Model.misses += OwnVbl.missed;
    Model.tick_misses += OwnRunning != !!rd8(VblRunning);
    Model.sum += OwnVbl.off;
    if (off > Model.most)
        Model.most = off;
}

/* --- On the port's own clock --- */

/* The log's inputs for frame n. */
static void play(long n)
{
    static long next_joy, next_key;
    const input *in;
    while ((in = next_input('J', &next_joy, n)))
        Joystick[0] = (uint8_t)in->a, Joystick[1] = (uint8_t)in->b;
    if (!Key && (in = next_input('K', &next_key, n)))
        Key = (uint8_t)in->a;
}

/* For LoadEndHook. If the reference ends in a load, so does the port. */
static int64_t next_load_end(void)
{
    static long n;
    static int i;
    for (; n < Last; n++, i = 0)
        while (i < Frames[n].count)
            if (Frames[n].events[i++].what == EVENT_LOADED)
                return Frames[n].events[i - 1].cycle;
    return INT64_MAX;
}

/* At the start of each frame's VBL handler. */
static void start_frame(void)
{
    long n = Frame;
    int got = count_ticks(&Ticks, ram);
    if (n == PokeFrame)
        ram[PokeAt] ^= 0xFF;
    if (NoSync) {
        if (got != count_ticks(&RefTicks, Dump) && !Parted)
            Parted = n - 1;
        play(n);
    } else {
        count_misses();
        if (!compare_picture(n))
            exit(1);
        if (settled(Frames[n].pc)) {
            if (!compare(n))
                exit(1);
            take_residue();
            Settled++;
            LastSettled = n;
        } else if (n - LastSettled > Longest) {
            Longest = n - LastSettled, LongestAt = n;
        }
    }
    if (n == 1) /* the disk's loader left something in them, which isn't in the entry image */
        for (int r = 0; r < 15; r++)
            m68k_set_reg((m68k_register_t)(M68K_REG_D0 + r), be32(Dump + DUMP_REGS + 4 * r));
    if (n == Last)
        return;

    if (!(Dump = ref_next(Ref)))
        die("ram.bin ends before frame %ld, or is damaged", n + 1);
    if (NoSync)
        return;
    hybrid_event *vbl = &Frames[n].events[Frames[n].count - 1];
    vbl->exact = true;
    for (int r = 0; r < 15; r++)
        vbl->regs[r] = be32(Dump + DUMP_REGS + 4 * r);
    uint32_t sp = be32(Dump + DUMP_REGS + 4 * 15) % RAM_SIZE;
    vbl->regs[15] = be16(Dump + sp);
    Sync = (hybrid_sync){Frames[n].events, (size_t)Frames[n].count, tasks_there, own_vbl, Dump};
}

static void report(void)
{
    printf("parity: frames 1-%ld match in all %ld settled frames, at most %ld without one "
           "(up to frame %ld)\n",
           Last, Settled, Longest, LongestAt);
    if (Pictures)
        printf("parity: pictures that match: %ld\n", Pictures);
    printf("parity: not found where the reference has them: %ld VBLs, %ld bytes from the keyboard "
           "controller, %ld ends of loads\n",
           Misplaced[EVENT_VBL], Misplaced[EVENT_KEYBOARD], Misplaced[EVENT_LOADED]);
    printf("parity: %ld catch-up ticks, %ld of them because a frame took too long\n",
           Ticks.catch_ups, Ticks.overdue);
    printf("parity: %ld model misses in %ld VBLs, and %ld of them change a frame's ticks; the "
           "clock is "
           "at most %lld cycles off, and %lld when added up\n",
           Model.misses, Model.vbls, Model.tick_misses, (long long)Model.most,
           (long long)Model.sum);
}

static void report_frontier(void)
{
    int s = symbol(Frontier.pc);
    if (Frontier.pc)
        printf("parity: the C frontier is frame %ld, and then Musashi ran $%06X, %s+$%X\n",
               Frontier.frame, (unsigned)Frontier.pc, Symbols[s].name,
               (unsigned)(Frontier.pc - Symbols[s].addr));
    else
        printf("parity: the C frontier is frame %ld, and the run is over\n", Last);
}

static void report_own_clock(void)
{
    if (Parted)
        printf("parity: on the port's own clock, frame %ld is the first without the reference's "
               "ticks\n",
               Parted);
    else
        puts("parity: on the port's own clock, every frame has the reference's ticks");
    printf(
        "parity: %ld catch-up ticks, %ld of them because a frame took too long; the reference has "
        "%ld and %ld\n",
        Ticks.catch_ups, Ticks.overdue, RefTicks.catch_ups, RefTicks.overdue);
}

/* False if RODLAND_DISK isn't set. */
static bool read_disk(void)
{
    static uint8_t file[4 << 20];
    const char *path = getenv("RODLAND_DISK");
    char err[200];
    if (!path || !*path)
        return false;
    FILE *f = fopen(path, "rb");
    if (!f)
        die("can't read %s", path);
    size_t size = fread(file, 1, sizeof file, f);
    fclose(f);
    if (!disk_load(file, size, err, sizeof err))
        die("%s: %s", path, err);
    return true;
}

int main(int argc, char **argv)
{
    char path[4096], err[256], rest;
    unsigned poke = 0;
    bool poking = argc == 6 && !strcmp(argv[1], "--poke") &&
                  sscanf(argv[2], "%ld%c", &PokeFrame, &rest) == 1 &&
                  sscanf(argv[3], "%x%c", &poke, &rest) == 1 && poke < RAM_SIZE;
    NoSync = argc == 4 && !strcmp(argv[1], "--no-sync");
    bool original = argc == 5 && !strcmp(argv[1], "--original");
    if (argc != 3 && !poking && !NoSync && !original) {
        fputs("usage: parity [--poke FRAME ADDRESS | --no-sync | --original NAME] LOG REF\n",
              stderr);
        return 2;
    }
    PokeAt = poke;
    const char *log = argv[argc - 2], *ref = argv[argc - 1];
    RefDir = ref;
    if (!read_disk()) {
        puts("parity: skipped, no disk image (RODLAND_DISK)");
        return 77;
    }
    snprintf(path, sizeof path, "%s/ram.bin", ref);
    if (!(Ref = ref_open(path, FRAME_SIZE))) {
        printf("parity: skipped, no reference %s; `mise run capture` writes it\n", path);
        return 77;
    }
    read_log(log);
    snprintf(path, sizeof path, "%s/trace.txt", ref);
    read_trace(path);
    read_symbols("re/symbols.txt");
    if (original)
        leave_out(argv[2]);

    if (!(Dump = ref_next(Ref)))
        die("ram.bin has no frame, or is damaged");
    memcpy(ram, Dump, 8); /* the system ROM's, which the game reads into registers (ticket 02) */
    host_init();
    if (NoSync)
        LoadEndHook = next_load_end;
    else
        Sync = (hybrid_sync){Frames[0].events, 1, NULL, own_vbl, NULL};
    VblHook = start_frame;
    TaskExitHook = leave_stack;
    if (!host_run(Last, err, sizeof err))
        die("%s", err);
    if (NoSync)
        report_own_clock();
    else
        report();
    report_frontier();
    ref_close(Ref);
    if (!Settled && !NoSync)
        die("no settled frame, so nothing was compared");
    if (Last < End)
        die("the reference ends before the log, which goes on to frame %ld", End);
    return 0;
}
