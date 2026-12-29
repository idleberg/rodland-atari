/* The packed reference (tools/ref.h): what's packed reads back frame for
   frame, in the layout ref.h documents, and a stream or a frame cut
   short is refused. Also the pack tool. No disk image needed.
   Usage: test_ref <pack tool>; writes its files in the working directory. */
#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <sys/wait.h>
#endif

#include "miniz.h"
#include "ref.h"

#define SIZE 0x1000 /* a frame */
#define FRAMES 3

static uint8_t Raw[FRAMES][SIZE];

/* Frame 1 is noise; each later one changes a few bytes of the one before. */
static void make_frames(void)
{
    uint32_t x = 12345;
    for (int i = 0; i < SIZE; i++)
        Raw[0][i] = (uint8_t)((x = x * 1103515245u + 12345u) >> 16);
    for (int n = 1; n < FRAMES; n++) {
        memcpy(Raw[n], Raw[n - 1], SIZE);
        for (int i = 0; i < 50; i++)
            Raw[n][(x = x * 1103515245u + 12345u) >> 20] ^= (uint8_t)n;
    }
}

static void write_file(const char *path, const void *data, size_t n)
{
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(data, 1, n, f) == n && fclose(f) == 0);
}

/* Packs n bytes of raw frames into path. */
static bool pack(const char *path, const void *raw, size_t n)
{
    write_file("test_ref.raw", raw, n);
    FILE *in = fopen("test_ref.raw", "rb"), *out = fopen(path, "wb");
    assert(in && out);
    bool ok = ref_pack(in, out, SIZE);
    fclose(in);
    assert(fclose(out) == 0);
    return ok;
}

/* Runs the pack tool with args, n bytes of data on its stdin; its exit code. */
static int run_pack(const char *exe, const char *args, const void *data, size_t n)
{
    char cmd[4096];
    snprintf(cmd, sizeof cmd, "%s %s", exe, args);
#ifdef _WIN32
    for (char *c = cmd; *c != ' '; c++) /* cmd.exe would take / for a switch */
        if (*c == '/')
            *c = '\\';
    FILE *p = _popen(cmd, "wb");
    assert(p && fwrite(data, 1, n, p) == n);
    return _pclose(p);
#else
    FILE *p = popen(cmd, "w");
    assert(p && fwrite(data, 1, n, p) == n);
    int st = pclose(p);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
#endif
}

/* How many of Raw's frames path gives back, in order, before it ends. */
static int frames_read(const char *path)
{
    ref_reader *r = ref_open(path, SIZE);
    assert(r);
    int n = 0;
    for (const uint8_t *f; (f = ref_next(r)); n++)
        assert(n < FRAMES && !memcmp(f, Raw[n], SIZE));
    ref_close(r);
    return n;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fputs("usage: test_ref <pack tool>\n", stderr);
        return 2;
    }
    make_frames();

    assert(pack("test_ref.bin", Raw, sizeof Raw));
    assert(frames_read("test_ref.bin") == FRAMES);

    /* the layout ref.h documents: plain zlib, of each frame XORed with
       the one before */
    static uint8_t packed[2 * sizeof Raw], delta[FRAMES][SIZE];
    FILE *f = fopen("test_ref.bin", "rb");
    assert(f);
    size_t len = fread(packed, 1, sizeof packed, f);
    fclose(f);
    mz_ulong dlen = sizeof delta;
    assert(mz_uncompress((unsigned char *)delta, &dlen, packed, (mz_ulong)len) == MZ_OK &&
           dlen == sizeof delta);
    for (int n = 0; n < FRAMES; n++)
        for (int i = 0; i < SIZE; i++)
            assert(delta[n][i] == (Raw[n][i] ^ (n ? Raw[n - 1][i] : 0)));

    /* a stream cut short gives back only what it holds */
    write_file("test_ref_cut.bin", packed, len - 8);
    assert(frames_read("test_ref_cut.bin") < FRAMES);

    /* input that ends inside a frame */
    assert(!pack("test_ref_part.bin", Raw, sizeof Raw - SIZE / 2));

    /* the pack tool: frames on stdin */
    assert(run_pack(argv[1], "0x1000 test_ref_cli.bin", Raw, sizeof Raw) == 0);
    assert(frames_read("test_ref_cli.bin") == FRAMES);
    assert(run_pack(argv[1], "0x1000 test_ref_cli.bin", Raw, sizeof Raw - SIZE / 2) == 1);
    assert(run_pack(argv[1], "0 test_ref_cli.bin", NULL, 0) == 2);
    assert(run_pack(argv[1], "", NULL, 0) == 2);
    return 0;
}
