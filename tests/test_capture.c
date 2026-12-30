/* capture against a made-up Hatari: a second process that prints what the real one's debugger does
   (tools/hatari/) and does as it's told by the files and the FIFO that capture writes. No disk
   image and no Hatari needed. Writes its files in the working directory. */
#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define main capture_main
#include "../tools/capture.c"
#undef main

/* What the made-up Hatari does. The rest of it is the same in every test. */
typedef struct {
    const char *before; /* printed before the entry point */
    const char *warn;   /* printed in frame 2 */
    int frames;         /* it's closed after this many */
    bool dumps;         /* as capture.ini has it, not record.ini */
    /* what the player does in each frame, if it doesn't dump. A late key was pressed at the end of
       the frame before */
    struct {
        int port0, port1, key;
        bool late;
    } live[8];
} fake;

static const fake Quiet = {.before = "INFO : Hatari v2.6.1, compiled on:  now\n@R\n", .frames = 4};

static void save(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    assert(f && fputs(text, f) >= 0 && fclose(f) == 0);
}

static char *load(const char *path)
{
    static char text[4][8192];
    static int at;
    char *t = text[at++ % 4];
    FILE *f = fopen(path, "r");
    assert(f);
    t[fread(t, 1, sizeof text[0] - 1, f)] = 0;
    fclose(f);
    return t;
}

static void same(const char *got, const char *want)
{
    if (strcmp(got, want) != 0) {
        fprintf(stderr, "--- want\n%s--- got\n%s", want, got);
        assert(!"it differs");
    }
}

/* One byte from the keyboard controller, as KeyboardInt gets it. */
static void interrupt(int cycle, int next, int byte)
{
    printf("- 'FrameCycles' -> $%x\n@I$%x$5bc8$2d8c4$%x\n@B$%x\n", cycle, cycle, next, byte);
}

/* D0 as joy0.ini or joy1.ini sets it. */
static int injected(const char *path)
{
    unsigned byte;
    assert(sscanf(load(path), "r d0=$%x\nparse byte.ini\n", &byte) == 1);
    return (int)byte;
}

/* Whether shot.ini takes a picture, as dump.ini has it do once the dump is read. */
static bool pictured(char *path) { return sscanf(load("shot.ini"), "screenshot %99s", path) == 1; }

static void hatari(const fake *f, int fifo)
{
    static char memory[0x80000];
    FILE *told = fopen("told.txt", "w");
    assert(told);
    printf("%s@E$3b6$2254\n", f->before);
    for (int n = 1; n <= f->frames; n++) {
        printf("- 'FrameCycles' -> $80\n@F$%x$%x$13814\n", n == 1 ? 0x3FB0 : 0x80, 0x5BC4 + 2 * n);
        if (n == 2 && f->warn)
            printf("%s\n", f->warn);
        if (f->dumps) {
            printf("@P$12$340056$780123$4560701\n@P$0$110022$3330444$5550066\n@V$7$80$%x\n", n);
            for (int r = 0; r < 16; r++)
                printf("Reg $%02X : $%02X\n", r, 0x30 + r);
            printf("@D$0$1$12$123$1234$12345$80000000$ffffffff\n"
                   "@A$a0$a1$a2$a3$ffffa400$a5$a6$13814\n@M\n");
            memset(memory, '@' + n, sizeof memory);
            fwrite(memory, 1, sizeof memory, stdout);
            printf("  Wrote 0x80000 bytes.\n");
        }
        fflush(stdout);
        char cmd[512];
        ssize_t len = read(fifo, cmd, sizeof cmd - 1);
        cmd[len > 0 ? len : 0] = 0;
        if (cmd[0])
            fprintf(told, "%d %s", n, cmd);
        char picture[100];
        if (f->dumps && pictured(picture))
            fprintf(told, "%d screenshot %s\n", n, picture);
        fflush(told);
        if (f->live[n].late)
            interrupt(0x1540, 0, f->live[n].key);
        interrupt(0x9600, 0, 0xFFFFFFFD);
        interrupt(0xBE00, 0xC4D2, f->dumps ? injected("joy0.ini") : f->live[n].port0);
        interrupt(0xE600, 0xC4DE, f->dumps ? injected("joy1.ini") : f->live[n].port1);
        if (f->live[n].key && !f->live[n].late) {
            printf("@K\n");
            interrupt(0x10E00, 0, f->live[n].key);
        }
        if (n == 2) /* the end of a load */
            printf("@L$1b91c$f4f4$2d8a0\n");
        if (f->live[n + 1].late)
            printf("@K\n");
        fflush(stdout);
        if (strstr(cmd, "quit"))
            break;
    }
    exit(0);
}

/* Runs capture's command line on it. The frames are in frames.bin after that, and what it was told
   in told.txt, each line with the frame before which it was. */
static int capture(const fake *f, char *mode, char *log, char *out, char *last)
{
    int fds[2];
    unlink("cmd");
    save("joy0.ini", "r d0=$0\nparse byte.ini\n");
    save("joy1.ini", "r d0=$0\nparse byte.ini\n");
    save("shot.ini", "");
    assert(mkfifo("cmd", 0600) == 0 && pipe(fds) == 0);
    int fifo = open("cmd", O_RDONLY | O_NONBLOCK);
    assert(fifo >= 0);
    fflush(NULL);
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        dup2(fds[1], 1);
        close(fds[0]), close(fds[1]);
        hatari(f, fifo);
    }
    dup2(fds[0], 0);
    close(fds[0]), close(fds[1]);
    clearerr(stdin);
    assert(freopen("frames.bin", "wb", stdout));
    char *argv[] = {"capture", mode, log, out, last, NULL};
    int status = capture_main(last ? 5 : 4, argv);
    fflush(stdout);
    close(fifo);
    assert(freopen("/dev/null", "r", stdin)); /* a Hatari that isn't done yet ends here */
    waitpid(pid, NULL, 0);
    return status;
}

static void test_a_master_run_gives_the_log_and_the_trace(void)
{
    fake f = Quiet;
    f.live[2].port1 = 0x80;
    f.live[3].port1 = 0x80, f.live[3].key = 0x19;
    f.live[4].port0 = 0x01, f.live[4].key = 0xFFFFFF99;
    assert(capture(&f, "record", "run.log", "trace.txt", NULL) == 0);
    same(load("run.log"), "# The input log of a run (ADR 0007), as in tools/capture.c\n"
                          "HATARI 2.6.1\n"
                          "ENTRY 950 8788\n"
                          "JOY 2 00 80\n"
                          "KEY 3 19\n"
                          "KEY 4 99\n"
                          "JOY 4 01 00\n"
                          "END 4\n");
    same(load("trace.txt"),
         "# frame pc sp cycle | byte pc sp cycle | ...\n"
         "1 005BC6 01381A 16304 | FD 005BC8 02D8CA 38400 | 00 005BC8 02D8CA 48640"
         " | 00 005BC8 02D8CA 58880\n"
         "2 005BC8 01381A 128 | FD 005BC8 02D8CA 38400 | 00 005BC8 02D8CA 48640"
         " | 80 005BC8 02D8CA 58880 | DISK 00F4F4 02D8A4 112924\n"
         "3 005BCA 01381A 128 | FD 005BC8 02D8CA 38400 | 00 005BC8 02D8CA 48640"
         " | 80 005BC8 02D8CA 58880 | 19 005BC8 02D8CA 69120\n"
         "4 005BCC 01381A 128 | FD 005BC8 02D8CA 38400 | 01 005BC8 02D8CA 48640"
         " | 00 005BC8 02D8CA 58880 | 99 005BC8 02D8CA 69120\n");
}

/* A replay sends a key when the frame that the log has it in starts. So that has to be the one in
   which Hatari got it, though the game gets it in the next. */
static void test_a_key_is_in_the_frame_in_which_it_was_pressed(void)
{
    fake f = Quiet;
    f.live[2].key = 0x19;
    f.live[3].key = 0xFFFFFF99, f.live[3].late = true;
    f.live[3].port1 = 0x80;
    assert(capture(&f, "record", "run.log", "trace.txt", NULL) == 0);
    same(load("run.log"), "# The input log of a run (ADR 0007), as in tools/capture.c\n"
                          "HATARI 2.6.1\n"
                          "ENTRY 950 8788\n"
                          "KEY 2 19\n"
                          "KEY 2 99\n"
                          "JOY 3 00 80\n"
                          "JOY 4 00 00\n"
                          "END 4\n");
}

static void test_a_replay_plays_the_log_and_writes_every_frame(void)
{
    fake f = Quiet;
    f.dumps = true, f.frames = 9;
    mkdir("ref", 0700);
    save("run.log",
         "# written by hand\n\n"
         "JOY 2 00 80\nSHOT 2\nKEY 3 19\nJOY 3 01 00\nKEY 4 99\nKEY 4 01\nSHOT 4\nEND 4\n");
    assert(capture(&f, "replay", "run.log", "ref", NULL) == 0);
    /* the bytes are there in the frame that the log has them in, and stay until its next line */
    same(load("ref/trace.txt"),
         "# frame pc sp cycle | byte pc sp cycle | ...\n"
         "1 005BC6 01381A 16304 | FD 005BC8 02D8CA 38400 | 00 005BC8 02D8CA 48640"
         " | 00 005BC8 02D8CA 58880\n"
         "2 005BC8 01381A 128 | FD 005BC8 02D8CA 38400 | 00 005BC8 02D8CA 48640"
         " | 80 005BC8 02D8CA 58880 | DISK 00F4F4 02D8A4 112924\n"
         "3 005BCA 01381A 128 | FD 005BC8 02D8CA 38400 | 01 005BC8 02D8CA 48640"
         " | 00 005BC8 02D8CA 58880\n"
         "4 005BCC 01381A 128 | FD 005BC8 02D8CA 38400 | 01 005BC8 02D8CA 48640"
         " | 00 005BC8 02D8CA 58880\n");
    /* in the frame that each is for */
    same(load("told.txt"), "2 screenshot ref/shot_2.png\n"
                           "3 hatari-event keydown 0x19\n"
                           "4 hatari-event keyup 0x19\n"
                           "hatari-event keydown 0x01\n"
                           "hatari-shortcut quit\n"
                           "4 screenshot ref/shot_4.png\n");

    static uint8_t got[5 * 0x80074];
    static const uint8_t hardware[0x74 + 1] =
        "\x00\x00\x00\x12\x00\x34\x00\x56\x00\x78\x01\x23\x04\x56\x07\x01" /* the palette */
        "\x00\x00\x00\x00\x00\x11\x00\x22\x03\x33\x04\x44\x05\x55\x00\x66"
        "\x00\x07\x80\x03" /* the screen address, in frame 3 */
        "0123456789:;<=>?" /* the sound chip */
        "\x00\x00\x00\x00\x00\x00\x00\x01\x00\x00\x00\x12\x00\x00\x01\x23" /* D0 to D7 */
        "\x00\x00\x12\x34\x00\x01\x23\x45\x80\x00\x00\x00\xFF\xFF\xFF\xFF"
        "\x00\x00\x00\xA0\x00\x00\x00\xA1\x00\x00\x00\xA2\x00\x00\x00\xA3" /* A0 to A7 */
        "\xFF\xFF\xA4\x00\x00\x00\x00\xA5\x00\x00\x00\xA6\x00\x01\x38\x14";
    FILE *frames = fopen("frames.bin", "rb");
    assert(frames && fread(got, 1, sizeof got, frames) == 4 * 0x80074);
    fclose(frames);
    const uint8_t *third = got + 2 * 0x80074;
    assert(third[0] == 'C' && third[0x7FFFF] == 'C');
    assert(!memcmp(third + 0x80000, hardware, 0x74));
}

static int replay(const fake *f, const char *log, char *last)
{
    save("run.log", log);
    return capture(f, "replay", "run.log", "ref", last);
}

static void test_a_log_that_makes_no_sense_is_refused(void)
{
    static const char *const bad[] = {
        "JOY 2 00\nEND 4\n",            /* a port is missing */
        "JOY 2 00 180\nEND 4\n",        /* not a byte */
        "JOY 2 00 80 00\nEND 4\n",      /* one too many */
        "JOY 0 00 80\nEND 4\n",         /* frames start at 1 */
        "SHOT 3\nJOY 2 00 80\nEND 4\n", /* not in order */
        "FIRE 2\nEND 4\n",              /* no such thing */
        "JOY 2 00 80\n",                /* no end */
        "END 0\n",
        "END 4\nJOY 5 00 80\n", /* after the end */
    };
    fake f = Quiet;
    f.dumps = true;
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++)
        if (replay(&f, bad[i], NULL) != 1) {
            fprintf(stderr, "not refused:\n%s", bad[i]);
            assert(!"a bad log was played");
        }
}

static void test_the_last_frame_can_be_given(void)
{
    fake f = Quiet;
    f.dumps = true;
    assert(replay(&f, "JOY 4 00 80\nEND 9\n", "3") == 0);
    same(load("told.txt"), "3 hatari-shortcut quit\n");
    assert(strstr(load("ref/trace.txt"), "\n3 ") && !strstr(load("ref/trace.txt"), "\n4 "));
    assert(replay(&f, "", "3") == 0); /* without an END, too */
    assert(replay(&f, "END 9\n", "three") == 2);
    assert(replay(&f, "END 9\n", "0") == 2);
}

static void test_a_run_that_went_wrong_fails(void)
{
    fake f = Quiet;
    f.dumps = true;
    assert(replay(&f, "HATARI 2.6.1\nENTRY 950 8788\nEND 3\n", NULL) == 0);
    /* not the machine it was recorded on, so its inputs would come at the wrong time */
    assert(replay(&f, "HATARI 2.6.0\nENTRY 950 8788\nEND 3\n", NULL) == 1);
    assert(replay(&f, "HATARI 2.6.1\nENTRY 951 8788\nEND 3\n", NULL) == 1);
    assert(replay(&f, "HATARI 2.6.1\nENTRY 950 8784\nEND 3\n", NULL) == 1);
    /* it ended early */
    assert(replay(&f, "END 5\n", NULL) == 1);
    f.frames = 0;
    assert(capture(&f, "record", "run.log", "trace.txt", NULL) == 1);
    /* the game crashed */
    f.frames = 4;
    f.warn = "WARN : Bus Error reading at address $fffffe, PC=$c99c addr_e3=c99c op_e3=2050";
    assert(replay(&f, "END 3\n", NULL) == 1);
    /* but the system ROM may look for hardware that isn't there */
    f.warn = NULL;
    f.before = "INFO : Hatari v2.6.1, compiled on:  now\n@R\n"
               "WARN : Bus Error reading at address $400000, PC=$e00d98\n";
    assert(replay(&f, "END 3\n", NULL) == 0);
    /* Hatari's random numbers aren't fixed */
    f.before = "INFO : Hatari v2.6.1, compiled on:  now\n";
    assert(replay(&f, "END 3\n", NULL) == 1);
    f.dumps = false;
    assert(capture(&f, "record", "run.log", "trace.txt", NULL) == 1);
}

/* Input while the disk starts can change when the entry point comes, and then no replay would
 * match. */
static void test_a_master_run_that_started_differently_is_refused_at_once(void)
{
    fake f = Quiet;
    unlink("run.log");
    assert(capture(&f, "record", "run.log", "trace.txt", "@E$3b6$2258\n") == 1);
    assert(access("run.log", F_OK) != 0); /* nothing to keep, and the next try needs the name */
    assert(capture(&f, "record", "run.log", "trace.txt", "@E$3b6$2254\n") == 0);
    assert(strstr(load("run.log"), "END 4\n"));
}

int main(void)
{
    test_a_master_run_gives_the_log_and_the_trace();
    test_a_key_is_in_the_frame_in_which_it_was_pressed();
    test_a_replay_plays_the_log_and_writes_every_frame();
    test_a_log_that_makes_no_sense_is_refused();
    test_the_last_frame_can_be_given();
    test_a_run_that_went_wrong_fails();
    test_a_master_run_that_started_differently_is_refused_at_once();
    return 0;
}
