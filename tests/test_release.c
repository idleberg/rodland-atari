/* The release build's host against the hybrid: with a run's inputs, they have the same memory,
   clock, hardware, sound and picture at the start of every frame. The hybrid is checked against
   Hatari (tools/parity.c).

   Both are on the port's own clock here, so a play may leave the recorded one. The two still have
   to agree. Only the loads last as long as in the reference, because with another time the inputs
   would come at the wrong moments. Built on both hosts, since a program has only one:

     frames_hybrid [LOG REF]                           prints the hybrid's frames
     test_release --against FRAMES_HYBRID [LOG REF]    compares its own with them

   Without a log, the game starts in an empty memory, which needs no disk image. It doesn't get far,
   but it goes on loading, and there each load ends right when a VBL comes.

   Exits with 0 if they're the same, 1 if not, and 77 (skip) with a log but without RODLAND_DISK or
   the trace in the folder REF. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "disk.h"
#include "machine.h"
#include "mem.h"

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#define COMMAND(args) "\"\"%s\"" args "\"" /* cmd takes the outer quotes off */
#else
#define COMMAND(args) "\"%s\"" args
#endif

#define EMPTY_FRAMES 400 /* without a log */

typedef struct {
    long frame;
    unsigned a, b;
} input;

static input *Joys, *KeyCodes;
static size_t JoyCount, KeyCount;
static long Last;
static int64_t LoadEnds[4096]; /* the reference's */
static size_t LoadCount;
static uint64_t Sound = 1; /* a hash of all that the sound chip has got so far, and when */
static FILE *Hybrid;       /* its frames, or NULL to print this host's */

static void die(const char *what, const char *which)
{
    fprintf(stderr, "release: %s%s\n", what, which);
    exit(1);
}

static input *add(input *list, size_t *count, input in)
{
    if (!(list = realloc(list, (*count + 1) * sizeof *list)))
        die("out of memory", "");
    list[(*count)++] = in;
    return list;
}

static void read_log(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[256];
    input in;
    if (!f)
        die("can't read ", path);
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "JOY %ld %x %x", &in.frame, &in.a, &in.b) == 3)
            Joys = add(Joys, &JoyCount, in);
        else if (sscanf(line, "KEY %ld %x", &in.frame, &in.a) == 2)
            KeyCodes = add(KeyCodes, &KeyCount, in);
        else
            sscanf(line, "END %ld", &Last);
    fclose(f);
    if (!Last)
        die("no END in ", path);
}

/* When each load ended, in the trace of tools/capture.c. False if there's none. */
static bool read_loads(const char *ref)
{
    char path[4096], line[4096], what[8];
    snprintf(path, sizeof path, "%s/trace.txt", ref);
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    while (fgets(line, sizeof line, f)) {
        long n;
        unsigned cycle;
        if (sscanf(line, "%ld %*x %*x %u", &n, &cycle) != 2)
            continue;
        int64_t last = frame_start(n) + cycle;
        for (const char *p = line; (p = strchr(p, '|')); p++) {
            if (sscanf(p, "| %7s %*x %*x %u", what, &cycle) != 2)
                die("can't read ", path);
            /* one that's earlier than the last is in the next frame already (tools/parity.c) */
            last = frame_start(n) + cycle + (frame_start(n) + cycle < last ? FRAME_CYCLES : 0);
            if (!strcmp(what, "DISK") && LoadCount < sizeof LoadEnds / sizeof *LoadEnds)
                LoadEnds[LoadCount++] = last;
        }
    }
    fclose(f);
    return true;
}

/* For LoadEndHook. */
static int64_t load_end_at_vbl(void) { return own_vbl_cycle(Frame + 8); }
static int64_t load_end(void)
{
    static size_t next;
    return next < LoadCount ? LoadEnds[next++] : Clock + 10 * FRAME_CYCLES;
}

/* FNV-1a, a long at a time. All sizes here are a multiple of that. */
static uint64_t hash(uint64_t h, const void *data, size_t size)
{
    const uint8_t *p = data;
    for (uint64_t v; size >= sizeof v; size -= sizeof v, p += sizeof v) {
        memcpy(&v, p, sizeof v);
        h = (h ^ v) * 0x100000001B3u;
        h ^= h >> 32;
    }
    return h;
}

/* For PsgHook. */
static void note_sound(unsigned reg, uint8_t value)
{
    const int64_t write[] = {Clock, reg, value};
    Sound = hash(Sound, write, sizeof write);
}

/* The log's inputs for frame n: of its keys, one in each frame. */
static void play(long n)
{
    static size_t joy, key;
    for (; joy < JoyCount && Joys[joy].frame <= n; joy++)
        Joystick[0] = (uint8_t)Joys[joy].a, Joystick[1] = (uint8_t)Joys[joy].b;
    if (!Key && key < KeyCount && KeyCodes[key].frame <= n)
        Key = (uint8_t)KeyCodes[key++].a;
}

/* For VblHook. */
static void start_frame(void)
{
    char line[200], want[200];
    uint64_t hardware = hash(hash(1, Io, IO_SIZE), Psg, sizeof Psg);
    snprintf(line, sizeof line,
             "%ld clock %lld memory %016llx hardware %016llx sound %016llx picture %016llx\n",
             Frame, (long long)Clock, (unsigned long long)hash(1, ram, RAM_SIZE),
             (unsigned long long)hardware, (unsigned long long)Sound,
             (unsigned long long)hash(1, Picture, sizeof Picture));
    if (!Hybrid)
        fputs(line, stdout);
    else if (!fgets(want, sizeof want, Hybrid))
        die("the hybrid stopped before frame ", line);
    else if (strcmp(line, want)) {
        fprintf(stderr, "release: they differ at a frame:\nhybrid  %srelease %s", want, line);
        exit(1);
    }
    play(Frame);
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
        die("can't read ", path);
    size_t size = fread(file, 1, sizeof file, f);
    fclose(f);
    if (!disk_load(file, size, err, sizeof err))
        die("the disk image: ", err);
    return true;
}

int main(int argc, char **argv)
{
    char command[8192], err[256];
    const char *hybrid = NULL, *log = NULL, *ref = NULL;
    int at = 1;
    if (argc > 2 && !strcmp(argv[1], "--against"))
        hybrid = argv[2], at = 3;
    if (argc == at + 2)
        log = argv[at], ref = argv[at + 1];
    else if (argc != at) {
        fputs("usage: test_release [--against FRAMES_HYBRID] [LOG REF]\n", stderr);
        return 2;
    }
    Last = EMPTY_FRAMES;
    LoadEndHook = load_end_at_vbl;
    if (log) {
        read_log(log);
        LoadEndHook = load_end;
        if (!read_disk() || !read_loads(ref)) {
            puts("release: skipped, no disk image (RODLAND_DISK) or no reference (mise run "
                 "capture)");
            return 77;
        }
    }
    if (hybrid) {
        if (log)
            snprintf(command, sizeof command, COMMAND(" \"%s\" \"%s\""), hybrid, log, ref);
        else
            snprintf(command, sizeof command, COMMAND(""), hybrid);
        if (!(Hybrid = popen(command, "r")))
            die("can't run ", command);
    }
    PsgHook = note_sound;
    VblHook = start_frame;
    host_init();
    if (!host_run(Last, err, sizeof err))
        die("", err);
    if (Hybrid && pclose(Hybrid))
        die("the hybrid failed: ", command);
    if (Hybrid)
        printf("release: %ld frames are the hybrid's\n", Last);
    return 0;
}
