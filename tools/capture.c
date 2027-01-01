/* The other end of Hatari's debugger, for `mise run record` and `mise run capture` (ADR 0007).
   Never shipped.

   capture record LOG TRACE [ENTRY]
     writes the input log and the trace of a run while it's played. ENTRY is the @E line of a start
     without any input. If this one's is another, it can't be replayed, and capture stops.
   capture replay LOG REF [LAST]
     plays the log into Hatari up to frame LAST, or the log's END, and writes the reference: the
     frames to stdout, for pack, and REF/trace.txt and REF/shot_<frame>.png

   Hatari's stderr comes in on stdin, with what the command files in tools/hatari/ print. capture
   runs in Hatari's folder, where a replay writes joy0.ini, joy1.ini, shot.ini and Hatari's command
   FIFO, cmd. Exits 0, 1 if the run went wrong, or 2 on bad arguments.

   The input log is text, a line for each thing, in the order of the frames:
     HATARI 2.6.1       the Hatari it was recorded on, and
     ENTRY 950 8788     the VBL and cycle at which that got to the entry point. A log that was
                        written by hand or by the port has neither. A replay that differs in one is
                        refused.
     JOY 850 00 80      from frame 850 on, the joystick reply has $00 for port 0 and $80 for port
                        1, player 1's. Before the first JOY both are $00. $80 is fire, 1 up, 2
                        down, 4 left, 8 right
     KEY 900 19         the key $19 goes down in frame 900, and may reach the game in the next
                        one. $99 is the same key going up
     SHOT 2600          a replay writes the last picture that was whole when frame 2600 started:
                        what frame 2599 showed, each line as it was when the beam got there
     END 5300           the last frame
   Lines that start with # and empty ones are skipped.

   Frame n goes from the start of its VBL handler to the start of the next one's. A replay sets a
   joystick's byte right after the game has read it. A key goes into Hatari's keyboard, and reaches
   the game through its own interrupt, as it does live.

   A frame of the reference, FRAME_SIZE bytes, is taken at the start of its VBL handler:
     $00000  $80000  memory. $0-$7 are the system ROM's
     $80000  $20     the palette, 16 words
     $80020  4       the screen address, a long
     $80024  $10     the sound chip's registers
     $80034  $40     D0-D7 and A0-A7, longs. SR and the PC are on the stack, where A7 is

   trace.txt has a line for each frame: where its VBL found the original, then for each byte from
   the keyboard controller the byte, and where its interrupt found the original:
     frame pc sp cycle | byte pc sp cycle | ...
   A joystick reply is FD, port 0, port 1. Any other byte is a key. The cycle is counted from the
   start of Hatari's own frame, at the handler's first instruction. DISK in place of a byte is the
   end of a load: DiskIo returned to this PC. */
#include <fcntl.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MEMORY_SIZE 0x80000
#define FRAME_SIZE 0x80074
#define NO_SHOT "# no picture\n" /* in shot.ini, most of the time */

/* KeyboardIntNext, which says what KeyboardInt's next byte is. 0: a key, or a reply's first byte */
#define NEXT_PORT0 0xC4D2u
#define NEXT_PORT1 0xC4DEu

typedef struct {
    char what; /* J, K or S */
    int frame;
    unsigned a, b; /* the bytes for port 0 and port 1, or the key */
} event;

static FILE *Log, *Trace; /* Log only for a master run */
static const char *Ref;   /* only for a replay, like the rest up to Last */
static event *Events;
static int Count, Next, Last;
static char Hatari[32];   /* the version it has to be, or empty */
static unsigned Entry[2]; /* the VBL and cycle it has to come at, or 0 */
static int Frame;         /* 0 before the entry point */
/* The frame in which Hatari last got a key, or 0. fixrand lets in one a frame, and its byte is here
   long before the next one. */
static int Pressed;
static int Port[2];     /* the reply's bytes, as last read */
static int Held[2];     /* the same, as the log has them so far */
static uint32_t Int[4]; /* the numbers of the last @I */
static uint8_t Dump[FRAME_SIZE];
static int DumpSize; /* what Dump has so far, memory included */

static bool fail(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    fputs("capture: ", stderr);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
    return false;
}

/* Reads the log at path into Events. Last is its END, or 0 if it has none. */
static bool read_log(FILE *f, const char *path)
{
    static const struct {
        const char *word;
        int numbers; /* how many follow the word */
    } known[] = {{"JOY", 3}, {"KEY", 2}, {"SHOT", 1}, {"END", 1}};
    char line[256], word[8], rest;
    for (int at = 1, frame = 1; fgets(line, sizeof line, f); at++) {
        event e = {0};
        int k = 0, n = sscanf(line, "%7s %d %x %x %c", word, &e.frame, &e.a, &e.b, &rest);
        if (n < 1 || word[0] == '#')
            continue;
        if (sscanf(line, "HATARI %31s", Hatari) == 1 ||
            sscanf(line, "ENTRY %u %u", &Entry[0], &Entry[1]) == 2)
            continue;
        while (k < 4 && strcmp(word, known[k].word) != 0)
            k++;
        if (k == 4 || n - 1 != known[k].numbers || e.frame < frame || e.a > 0xFF || e.b > 0xFF ||
            Last)
            return fail("%s:%d: this line can't be played", path, at);
        frame = e.frame;
        e.what = word[0];
        if (e.what == 'E') {
            Last = frame;
            continue;
        }
        Events = realloc(Events, (size_t)(Count + 1) * sizeof *Events);
        if (!Events)
            return fail("out of memory");
        Events[Count++] = e;
    }
    return !ferror(f) || fail("can't read %s", path);
}

/* The numbers in a line such as @F$80$5bc8$13814. */
static int numbers(const char *line, uint32_t *v, int n)
{
    int i = 0;
    memset(v, 0, (size_t)n * sizeof *v);
    while (i < n && (line = strchr(line, '$')))
        v[i++] = (uint32_t)strtoul(++line, NULL, 16);
    return i;
}

/* Sends Hatari a command. It does it within the frame, always at the same point. */
static bool tell(const char *format, ...)
{
    char command[512];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(command, sizeof command, format, args);
    va_end(args);
    /* never waits for a Hatari that's gone. Closed again at once: Hatari takes an open FIFO with
       nothing in it for an error */
    int fifo = open("cmd", O_WRONLY | O_NONBLOCK);
    bool ok = fifo >= 0 && write(fifo, command, (size_t)n) == n;
    if (fifo >= 0)
        close(fifo);
    return ok || fail("can't write to Hatari's command FIFO");
}

/* Replaces a command file that tools/hatari/'s parse on the way. */
static bool put_commands(const char *path, const char *format, ...)
{
    va_list args;
    FILE *f = fopen(path, "w");
    va_start(args, format);
    bool ok = f && vfprintf(f, format, args) > 0;
    va_end(args);
    if (f && fclose(f) != 0)
        ok = false;
    return ok || fail("can't write %s", path);
}

/* What the game reads as a port's byte, from now on. */
static bool set_port(int port, unsigned byte)
{
    return put_commands(port ? "joy1.ini" : "joy0.ini", "r d0=$%02X\nparse byte.ini\n", byte);
}

/* At the start of a frame's VBL handler, gives Hatari what the log has for the frame. This is in
   time because a pipe holds less than a dump of memory: Hatari can't go on with the frame before
   all of its dump is read. */
static bool play(void)
{
    static bool pictured; /* in the frame before */
    if (pictured && !put_commands("shot.ini", NO_SHOT))
        return false;
    pictured = false;
    for (; Next < Count && Events[Next].frame <= Frame; Next++) {
        const event *e = &Events[Next];
        bool ok;
        if (e->what == 'J')
            ok = set_port(0, e->a) && set_port(1, e->b);
        else if (e->what == 'K')
            /* in hex, because Hatari takes a single digit for the character */
            ok = tell("hatari-event key%s 0x%02X\n", e->a & 0x80 ? "up" : "down", e->a & 0x7F);
        else /* not through the FIFO, which Hatari may first look at in the next frame */
            ok = pictured = put_commands("shot.ini", "screenshot %s/shot_%d.png\n", Ref, e->frame);
        if (!ok)
            return false;
    }
    return Frame != Last || tell("hatari-shortcut quit\n");
}

/* A place in the original: v is the cycle, the PC, and SP before that many bytes are taken off. */
static void trace_place(const uint32_t *v, unsigned bytes)
{
    fprintf(Trace, " %06X %06X %u", (unsigned)v[1], (unsigned)v[2] + bytes, (unsigned)v[0]);
}

static void frame_end(void)
{
    if (!Frame)
        return;
    fputc('\n', Trace);
    if (Log && (Port[0] != Held[0] || Port[1] != Held[1]))
        fprintf(Log, "JOY %d %02X %02X\n", Frame, Port[0], Port[1]);
    Held[0] = Port[0], Held[1] = Port[1];
}

static bool keyboard_byte(int byte)
{
    fprintf(Trace, " | %02X", byte);
    trace_place(Int, 6);
    if (Int[3] == NEXT_PORT0)
        Port[0] = byte;
    else if (Int[3] == NEXT_PORT1)
        Port[1] = byte;
    else if (Log && byte < 0xF8) { /* from there on, it's a packet's first byte */
        /* its own frame may be the next one: it takes a while to get here */
        if (!Pressed)
            return fail("fixrand didn't see the key $%02X, so a replay can't have it", byte);
        fprintf(Log, "KEY %d %02X\n", Pressed, byte);
    }
    return true;
}

/* What follows memory in a frame, in dump.ini's order. */
static void put_byte(uint8_t v)
{
    if (DumpSize < FRAME_SIZE)
        Dump[DumpSize] = v;
    DumpSize++;
}

static void put_long(uint32_t v)
{
    for (int shift = 24; shift >= 0; shift -= 8)
        put_byte((uint8_t)(v >> shift));
}

/* What the debugger says while it does its commands. The rest is for the user to see: a warning can
   mean that the game has crashed. */
static bool is_noise(const char *line)
{
    static const char *const noise[] = {"- '",       "  value at ",    "> ",
                                        "  Read 0x", "  Wrote 0x",     "Reading debugger commands",
                                        "INFO : ",   "Screen dump to "};
    for (size_t i = 0; i < sizeof noise / sizeof *noise; i++)
        if (!strncmp(line, noise[i], strlen(noise[i])))
            return true;
    return line[0] == '\n';
}

static bool run(void)
{
    char line[1024], version[32];
    uint32_t v[8];
    bool fixed = false;
    while (fgets(line, sizeof line, stdin)) {
        int n = numbers(line, v, 8);
        if (sscanf(line, "INFO : Hatari v%31[^,]", version) == 1) {
            if (Log)
                fprintf(Log, "HATARI %s\n", version);
            if (Hatari[0] && strcmp(version, Hatari) != 0)
                return fail("the log was recorded on Hatari %s, not %s", Hatari, version);
        } else if (!strncmp(line, "@R", 2)) {
            fixed = true;
        } else if (!strncmp(line, "@E", 2)) {
            if (!fixed)
                return fail("Hatari didn't load fixrand, so no two runs would be the same");
            if (Log)
                fprintf(Log, "ENTRY %u %u\n", (unsigned)v[0], (unsigned)v[1]);
            if (Entry[0] && (v[0] != Entry[0] || v[1] != Entry[1]))
                return fail("the entry point came at VBL %u, cycle %u, not VBL %u, cycle %u%s",
                            (unsigned)v[0], (unsigned)v[1], Entry[0], Entry[1],
                            Log ? ". Leave the mouse and the keys alone until the game is there"
                                : " as in the log");
        } else if (!strncmp(line, "@F", 2)) {
            frame_end();
            fprintf(Trace, "%d", ++Frame);
            trace_place(v, 6);
            DumpSize = MEMORY_SIZE;
            if (Ref && !play())
                return false;
        } else if (!strncmp(line, "@I", 2)) {
            memcpy(Int, v, sizeof Int);
        } else if (!strncmp(line, "@B", 2)) {
            if (!keyboard_byte(v[0] & 0xFF))
                return false;
        } else if (!strncmp(line, "@K", 2)) {
            Pressed = Frame;
        } else if (!strncmp(line, "@L", 2)) {
            fputs(" | DISK", Trace);
            trace_place(v, 4);
        } else if (!strncmp(line, "@P", 2) || !strncmp(line, "@D", 2) || !strncmp(line, "@A", 2)) {
            for (int i = 0; i < n; i++)
                put_long(v[i]);
        } else if (!strncmp(line, "@V", 2)) {
            put_long(v[0] << 16 | v[1] << 8 | v[2]);
        } else if (!strncmp(line, "Reg $", 5)) {
            put_byte((uint8_t)v[1]);
        } else if (!strncmp(line, "@M", 2)) {
            if (DumpSize != FRAME_SIZE)
                return fail("frame %d has %d bytes, not %d", Frame, DumpSize, FRAME_SIZE);
            if (fread(Dump, 1, MEMORY_SIZE, stdin) != MEMORY_SIZE)
                return fail("Hatari stopped in frame %d", Frame);
            if (fwrite(Dump, 1, FRAME_SIZE, stdout) != FRAME_SIZE)
                return fail("can't write frame %d", Frame);
        } else if (!is_noise(line)) {
            fputs(line, stderr);
            if (Frame && strstr(line, "Bus Error"))
                return fail("the game crashed in frame %d", Frame);
        }
    }
    frame_end();
    if (!Frame || Frame < Last)
        return fail("Hatari stopped after frame %d", Frame);
    if (Log)
        fprintf(Log, "END %d\n", Frame);
    return true;
}

int main(int argc, char **argv)
{
    bool record = argc > 1 && !strcmp(argv[1], "record");
    int last = 0;
    char path[1024], rest;
    Entry[0] = Entry[1] = 0;
    if (argc < 4 || argc > 5 || (!record && strcmp(argv[1], "replay") != 0) ||
        (argc == 5 && (record ? sscanf(argv[4], "@E$%x$%x", &Entry[0], &Entry[1]) != 2
                              : sscanf(argv[4], "%d%c", &last, &rest) != 1 || last < 1))) {
        fputs("usage: capture record LOG TRACE [ENTRY], or capture replay LOG REF [LAST]\n",
              stderr);
        return 2;
    }
    Frame = Pressed = Port[0] = Port[1] = Held[0] = Held[1] = Count = Next = Last = DumpSize = 0;
    Hatari[0] = 0;
    Ref = record ? NULL : argv[3];
    snprintf(path, sizeof path, record ? "%s" : "%s/trace.txt", argv[3]);
    FILE *log = fopen(argv[2], record ? "w" : "r");
    if (!log)
        return !fail("can't open %s", argv[2]);
    Log = record ? log : NULL;
    bool ok = record || read_log(log, argv[2]);
    if (last)
        Last = last;
    if (ok && !record && !Last)
        ok = fail("%s has no END, so give a last frame", argv[2]);
    if (ok && !(Trace = fopen(path, "w")))
        ok = fail("can't write %s", path);
    if (ok) {
        if (record) {
            setvbuf(log, NULL, _IOLBF, BUFSIZ); /* what's played so far is safe */
            fputs("# The input log of a run (ADR 0007), as in tools/capture.c\n", log);
        }
        fputs("# frame pc sp cycle | byte pc sp cycle | ...\n", Trace);
        ok = run();
        if (fclose(Trace) != 0)
            ok = fail("can't write %s", path);
    }
    if (fclose(log) != 0)
        ok = fail("can't write %s", argv[2]);
    if (record && !Frame) /* nothing was played */
        remove(argv[2]), remove(path);
    return !ok;
}
