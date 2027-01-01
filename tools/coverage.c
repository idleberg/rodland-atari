/* coverage IMAGE SYMBOLS DEAD FILE...: what milestone 1 still lacks, for the entry image that
   extract wrote. A FILE that ends in .c is one of the port's sources. The others say what ran in a
   run or in the differential tests, as the hybrid writes them for $RODLAND_COVERAGE. Prints three
   lists:

   1. untranslated: the calls to the original in the sources, and code that isn't in C, though the
      code that is goes on to it, a run's C frontier is there, or it's a routine with a name.
   2. unverified: code in C, which is all that the traps have, that never ran.
   3. dead: what DEAD has as code that no input can reach: lines of its start, its end and the
      reason.

   DiskIo isn't in any of them: it's the host's. Nothing looks for a routine without a name that
   nothing calls. Ticket 21 of milestone 1 went through all that the traps leave out for those.

   Exits 1 if either of the first two has anything in it, or if something dead did run, and 2 on bad
   arguments or files. Never shipped. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m68k.h"
#include "machine.h"
#include "mem.h"
#include "timing.h"
#include "traps.h"

#define MAX_DEAD 256
typedef struct {
    unsigned start, end;
    char reason[200];
} dead_code;
static dead_code Dead[MAX_DEAD];
static int DeadCount;
/* By address, halved. What ran is marked at each instruction. Listed is what's dead, and then also
   what list 1 has had. */
static bool Ran[RAM_SIZE / 2], Original[RAM_SIZE / 2], InC[RAM_SIZE / 2], Listed[RAM_SIZE / 2];
static char Names[RAM_SIZE / 2][64];
static bool IsCode[RAM_SIZE / 2]; /* the name is a routine's */
static uint32_t Start, End;       /* of all the traps */

static void die(const char *what, const char *which)
{
    fprintf(stderr, "coverage: %s: %s\n", what, which);
    exit(2);
}

static FILE *open_file(const char *path, const char *mode)
{
    FILE *f = fopen(path, mode);
    if (!f)
        die("can't read", path);
    return f;
}

static void read_image(const char *path)
{
    FILE *f = open_file(path, "rb");
    if (fread(ram, 1, RAM_SIZE, f) != RAM_SIZE)
        die("not 512 KB of memory, such as `mise run extract` writes", path);
    fclose(f);
}

static void read_symbols(const char *path)
{
    FILE *f = open_file(path, "r");
    char line[256], name[sizeof Names[0]], kind[16];
    unsigned a;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "%x %63s %15s", &a, name, kind) == 3 && a < RAM_SIZE) {
            strcpy(Names[a / 2], name);
            IsCode[a / 2] = !strcmp(kind, "code");
        }
    fclose(f);
}

static void read_dead(const char *path)
{
    FILE *f = open_file(path, "r");
    char line[256];
    while (fgets(line, sizeof line, f)) {
        dead_code d;
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0] || line[0] == '#')
            continue;
        if (sscanf(line, "%x %x %199[^\n]", &d.start, &d.end, d.reason) != 3 || d.start % 2 ||
            d.end % 2 || d.start < Start || d.start >= d.end || d.end > End)
            die("not a start, an end and a reason", line);
        if (DeadCount == MAX_DEAD)
            die("too many lines", path);
        Dead[DeadCount++] = d;
        for (unsigned a = d.start; a < d.end; a += 2)
            Listed[a / 2] = true;
    }
    fclose(f);
}

static void read_traps(void)
{
    Start = RAM_SIZE, End = 0;
    for (const trap *t = Traps; t < Traps + TrapCount; t++) {
        Start = t->addr < Start ? t->addr : Start;
        End = t->end > End ? t->end : End;
        for (uint32_t a = t->addr; a < t->end; a += 2)
            InC[a / 2] = true;
    }
}

static timing_insn instruction(uint32_t a)
{
    bool left_over = false;
    return timing_count(a, &left_over);
}

/* What the hybrid wrote: each block that C charged, which goes up to a branch, a call or a return,
   and where Musashi first ran an instruction. In a test, that's in the test's own program. */
static void read_ran(const char *path)
{
    FILE *f = open_file(path, "r");
    char line[64], who[16];
    unsigned a;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%15s %x", who, &a) != 2 || a >= RAM_SIZE)
            die("not what the hybrid writes", path);
        if (!strcmp(who, "original")) {
            Original[a / 2] = true;
            continue;
        }
        for (timing_insn in = {0}; !in.ends && a < End; a += in.len) {
            Ran[a / 2] = true;
            in = instruction(a);
        }
    }
    fclose(f);
}

/* The name that's at a or before it. */
static void print_name(uint32_t a)
{
    uint32_t s = a;
    while (s && !Names[s / 2][0])
        s -= 2;
    printf("%s", Names[s / 2]);
    if (a != s)
        printf("+$%X", (unsigned)(a - s));
}

/* --- Untranslated --- */

/* Prints the calls to the original's code that isn't in C, and returns how many there are. */
static int list_calls(const char *path)
{
    FILE *f = open_file(path, "r");
    char line[512];
    int found = 0;
    for (int n = 1; fgets(line, sizeof line, f); n++) {
        const char *call = strstr(line, "_original(0x");
        unsigned a;
        if (call && sscanf(call, "_original(%x", &a) == 1 && !InC[a % RAM_SIZE / 2]) {
            printf("  %s:%d: %s", path, n, line + strspn(line, " "));
            found++;
        }
    }
    fclose(f);
    return found;
}

/* The address that a jump or a call has in it, or the target of a branch. Or 0. */
static uint32_t target(uint32_t a, const timing_insn *in)
{
    switch (rd16(a)) {
    case 0x4EB9:
    case 0x4EF9:
        return rd32(a + 2);
    case 0x4EB8:
    case 0x4EF8:
        return rd16(a + 2);
    case 0x4EBA:
    case 0x4EFA:
        return a + 2 + (uint32_t)(int16_t)rd16(a + 2);
    default:
        return in->target;
    }
}

/* Code that should have been in C, and why. Each place only comes once. What's in C can only be
   here if Musashi took over in the middle of it: a trap is at its first instruction. */
static int untranslated(uint32_t a, const char *why, uint32_t from)
{
    if (a < Start || a >= End || (InC[a / 2] && !Original[a / 2]) ||
        (a >= DISK_IO && a < DISK_IO_END) || Listed[a / 2])
        return 0;
    Listed[a / 2] = true;
    printf("  %04X ", (unsigned)a);
    print_name(a);
    printf(", %s", why);
    if (from)
        printf(" $%04X", (unsigned)from);
    putchar('\n');
    return 1;
}

static int list_untranslated(void)
{
    int found = 0;
    for (uint32_t a = Start; a < End; a += 2)
        if (Original[a / 2])
            found += untranslated(a, "where Musashi took over", 0);
    for (uint32_t a = Start; a < End; a += 2) {
        if (IsCode[a / 2])
            found += untranslated(a, "which has no reason", 0);
        if (!Ran[a / 2])
            continue;
        timing_insn in = instruction(a);
        unsigned op = rd16(a);
        bool call = (op & 0xFF00) == 0x6100 || (op & 0xFFC0) == 0x4E80;
        found += untranslated(target(a, &in), "from", a);
        if (!in.ends || in.cond || call)
            found += untranslated(a + in.len, "from", a);
    }
    return found;
}

/* --- Unverified, and dead --- */

/* Prints each piece of code in C that never ran. */
static int list_unverified(void)
{
    int found = 0;
    uint32_t piece = 0;
    for (uint32_t a = Start, next; a <= End; a = next) {
        bool gap = a < End && InC[a / 2] && !Ran[a / 2] && !Listed[a / 2];
        if (gap && !piece)
            piece = a, found++;
        if (!gap && piece) {
            printf("  %04X %04X ", (unsigned)piece, (unsigned)a);
            print_name(piece);
            putchar('\n');
            piece = 0;
        }
        /* Over an instruction, but not over another one that ran, and not out of or into what's
           dead: a may be in a table. */
        next = a + 2;
        for (uint32_t end = a + (a < End && InC[a / 2] ? instruction(a).len : 2);
             next < end && !Ran[next / 2] && InC[next / 2] && Listed[next / 2] == Listed[a / 2];)
            next += 2;
    }
    return found;
}

/* Prints what's dead. Returns how much of it did run. */
static int list_dead(void)
{
    int wrong = 0;
    for (const dead_code *d = Dead; d < Dead + DeadCount; d++) {
        printf("  %04X %04X ", d->start, d->end);
        print_name(d->start);
        printf(": %s\n", d->reason);
        for (uint32_t a = d->start; a < d->end; a += 2)
            if (Ran[a / 2] || Original[a / 2]) {
                printf("    but $%04X ran\n", (unsigned)a);
                wrong++;
                break;
            }
    }
    return wrong;
}

static bool is_source(const char *path)
{
    size_t n = strlen(path);
    return n > 2 && !strcmp(path + n - 2, ".c");
}

int main(int argc, char **argv)
{
    if (argc < 5) {
        fputs("usage: coverage IMAGE SYMBOLS DEAD FILE...\n", stderr);
        return 2;
    }
    timing_init();
    read_traps();
    read_image(argv[1]);
    read_symbols(argv[2]);
    read_dead(argv[3]);
    for (int i = 4; i < argc; i++)
        if (!is_source(argv[i]))
            read_ran(argv[i]);

    int missing = 0;
    puts("untranslated:");
    for (int i = 4; i < argc; i++)
        if (is_source(argv[i]))
            missing += list_calls(argv[i]);
    missing += list_untranslated();
    puts("unverified:");
    int unverified = list_unverified();
    puts("dead:");
    int wrong = list_dead();
    printf("coverage: %d untranslated, %d unverified, %d dead\n", missing, unverified, DeadCount);
    return missing || unverified || wrong;
}
