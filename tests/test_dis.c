#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>

/* The command line itself is under test, run in this process: a shell's quoting differs between
   systems. */
#define main dis_main
#include "../tools/dis.c"
#undef main

static char Out[4096];

static void save(const char *path, const void *data, size_t n)
{
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(data, 1, n, f) == n);
    fclose(f);
}

/* A made-up entry image, all zeros but for the code at an address. */
static void image(uint32_t a, const char *code, size_t n)
{
    static uint8_t b[RAM_SIZE];
    memset(b, 0, sizeof b);
    memcpy(b + a, code, n);
    save("entry.bin", b, sizeof b);
}
#define IMAGE(a, code) image(a, code, sizeof code - 1)

static void symbols(const char *lines) { save("symbols.txt", lines, strlen(lines)); }

/* What dis prints, or NULL if it fails. */
static const char *dis(char *start, char *end)
{
    char *argv[] = {"dis", "entry.bin", "symbols.txt", start, end, NULL};
    assert(freopen("dis.txt", "w", stdout));
    int status = dis_main(5, argv);
    fflush(stdout);
    FILE *f = fopen("dis.txt", "r");
    assert(f);
    Out[fread(Out, 1, sizeof Out - 1, f)] = 0;
    fclose(f);
    return status ? NULL : Out;
}

static void prints(const char *got, const char *want)
{
    if (!got || strcmp(got, want) != 0) {
        fprintf(stderr, "--- want\n%s--- got\n%s", want, got ? got : "(it failed)\n");
        assert(!"the listing differs");
    }
}

static void test_a_line_has_the_address_the_words_and_the_instruction(void)
{
    symbols("");
    IMAGE(0x4EB4, "\x70\x12\x4E\x75");
    prints(dis("4EB4", "4EB8"), "004EB4  7012                  moveq   #$12, D0\n"
                                "004EB6  4E75                  rts\n");
    /* the longest there is, up to the end of memory */
    IMAGE(0x7FFF6, "\x23\xFC\x12\x34\x56\x78\x00\x01\x24\x70");
    prints(dis("7FFF6", "80000"), "07FFF6  23FC1234567800012470  move.l  #$12345678, $12470.l\n");
}

static void test_names_are_shown_above_their_line(void)
{
    symbols("# a comment\n"
            "00001000 Routine code\n"
            "00001002 Second code\n"
            "00FFFC02 KBD_DATA reg\n");
    IMAGE(0x1000, "\x70\x12\x4E\x75");
    prints(dis("1000", "1004"), "Routine:\n"
                                "001000  7012                  moveq   #$12, D0\n"
                                "Second:\n"
                                "001002  4E75                  rts\n");
}

static void test_what_it_cant_show_is_refused(void)
{
    symbols("");
    IMAGE(0x1000, "");
    assert(!dis("1001", "1004")); /* no instruction starts at an odd address */
    assert(!dis("1000", "1000"));
    assert(!dis("7FFFE", "80002")); /* past the end of memory */
    assert(!dis("$1000", "1004"));
    save("entry.bin", "", 0);
    assert(!dis("1000", "1004"));
}

int main(void)
{
    test_a_line_has_the_address_the_words_and_the_instruction();
    test_names_are_shown_above_their_line();
    test_what_it_cant_show_is_refused();
    return 0;
}
