#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>
#include <setjmp.h>
#include <stdlib.h>

/* The command line itself is under test, as in test_dis.c. */
static jmp_buf Exit;
#define exit(status) longjmp(Exit, status)
#define main coverage_main
#include "../tools/coverage.c"
#undef main
#undef exit

/* A made-up program, with what's in C of it in place of src/traps.c's table. */
static const uint16_t Program[] = {
    0x6704,         /* 5000 First: beq $5006 */
    0x7001, 0x4E75, /* 5002 */
    0x7002, 0x4E75, /* 5006 */
    0x7003, 0x4E75, /* 500A Uncalled */
    0x4EB8, 0x5014, /* 500E Second: jsr $5014.w */
    0x4E75,         /* 5012 */
    0x4E75,         /* 5014 */
    0x4E75,         /* 5016 Third */
};
const trap Traps[] = {
    {0x500E, 0x5014, TRAP_ROUTINE, NULL, NULL},
    {0x5000, 0x500A, TRAP_ROUTINE, NULL, NULL},
    {0x5016, 0x5018, TRAP_ROUTINE, NULL, NULL},
};
const int TrapCount = 3;

#define ALL_BUT_5006 "c 5000\nc 5002\nc 500E\nc 5012\nc 5016\n"
#define ALL ALL_BUT_5006 "c 5006\n"
#define REASONS "500A 500E nothing calls it\n5014 5016 its caller is made up\n"

unsigned int m68k_read_memory_8(unsigned int a) { return rd8(a); }
unsigned int m68k_read_memory_16(unsigned int a) { return rd16(a); }
unsigned int m68k_read_memory_32(unsigned int a) { return rd32(a); }
unsigned int m68k_read_disassembler_16(unsigned int a) { return rd16(a); }
unsigned int m68k_read_disassembler_32(unsigned int a) { return rd32(a); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { (void)a, (void)v; }
void m68k_write_memory_16(unsigned int a, unsigned int v) { (void)a, (void)v; }
void m68k_write_memory_32(unsigned int a, unsigned int v) { (void)a, (void)v; }

static void save(const char *path, const void *data, size_t n)
{
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(data, 1, n, f) == n);
    fclose(f);
}
static void text(const char *path, const char *lines) { save(path, lines, strlen(lines)); }

/* What coverage exits with, after it has printed exactly want. */
static int coverage(const char *dead, const char *ran, const char *source, const char *want)
{
    static char out[4096];
    char *argv[] = {"coverage", "entry.bin", "symbols.txt", "dead.txt", "ran", "source.c", NULL};
    DeadCount = 0; /* it only runs once otherwise */
    memset(Ran, 0, sizeof Ran);
    memset(Original, 0, sizeof Original);
    memset(Listed, 0, sizeof Listed);
    text("dead.txt", dead);
    text("ran", ran);
    text("source.c", source);
    assert(freopen("coverage.txt", "w", stdout));
    volatile int status = 2;
    if (!setjmp(Exit))
        status = coverage_main(6, argv);
    fflush(stdout);
    FILE *f = fopen("coverage.txt", "r");
    assert(f);
    out[fread(out, 1, sizeof out - 1, f)] = 0;
    fclose(f);
    if (want && strcmp(out, want) != 0) {
        fprintf(stderr, "--- want\n%s--- got\n%s", want, out);
        assert(!"the lists differ");
    }
    return status;
}

static void test_nothing_is_missing_if_all_has_run_or_has_a_reason(void)
{
    assert(coverage("# a comment\n\n" REASONS, ALL, "",
                    "untranslated:\n"
                    "unverified:\n"
                    "dead:\n"
                    "  500A 500E Uncalled: nothing calls it\n"
                    "  5014 5016 Second+$6: its caller is made up\n"
                    "coverage: 0 untranslated, 0 unverified, 2 dead\n") == 0);
}

static void test_code_in_C_that_never_ran_is_unverified(void)
{
    assert(coverage(REASONS, ALL_BUT_5006, "",
                    "untranslated:\n"
                    "unverified:\n"
                    "  5006 500A First+$6\n"
                    "dead:\n"
                    "  500A 500E Uncalled: nothing calls it\n"
                    "  5014 5016 Second+$6: its caller is made up\n"
                    "coverage: 0 untranslated, 1 unverified, 2 dead\n") == 1);
    assert(coverage(REASONS "5006 500A never equal\n", ALL_BUT_5006, "", NULL) == 0);
    /* and a reason for some of it isn't one for the rest */
    assert(coverage(REASONS "5006 5008 never equal\n", ALL_BUT_5006, "", NULL) == 1);
    /* not even if it looks like an instruction that goes on into it */
    assert(coverage(REASONS "500E 5010 a table\n", "c 5000\nc 5002\nc 5006\nc 5012\nc 5016\n", "",
                    "untranslated:\n"
                    "unverified:\n"
                    "  5010 5012 Second+$2\n"
                    "dead:\n"
                    "  500A 500E Uncalled: nothing calls it\n"
                    "  5014 5016 Second+$6: its caller is made up\n"
                    "  500E 5010 Second: a table\n"
                    "coverage: 0 untranslated, 1 unverified, 3 dead\n") == 1);
}

static void test_code_thats_not_in_C_is_untranslated(void)
{
    /* it has a name, code in C goes on to it, or it's the C frontier */
    assert(coverage("", ALL, "",
                    "untranslated:\n"
                    "  500A Uncalled, which has no reason\n"
                    "  5014 Second+$6, from $500E\n"
                    "unverified:\n"
                    "dead:\n"
                    "coverage: 2 untranslated, 0 unverified, 0 dead\n") == 1);
    assert(coverage("500A 500E nothing calls it\n",
                    "c 5000\nc 5002\nc 5006\nc 5016\noriginal 5014\n", "",
                    "untranslated:\n"
                    "  5014 Second+$6, where Musashi took over\n"
                    "unverified:\n"
                    "  500E 5014 Second\n"
                    "dead:\n"
                    "  500A 500E Uncalled: nothing calls it\n"
                    "coverage: 1 untranslated, 1 unverified, 1 dead\n") == 1);
    /* also in the middle of code in C, which a trap only has from its start */
    assert(coverage(REASONS, ALL "original 5002\n", "",
                    "untranslated:\n"
                    "  5002 First+$2, where Musashi took over\n"
                    "unverified:\n"
                    "dead:\n"
                    "  500A 500E Uncalled: nothing calls it\n"
                    "  5014 5016 Second+$6: its caller is made up\n"
                    "coverage: 1 untranslated, 0 unverified, 2 dead\n") == 1);
}

static void test_a_call_to_the_original_in_a_source_is_untranslated(void)
{
    assert(coverage(REASONS, ALL,
                    "void First(void);\n"
                    "void Called(void) { call_original(0x5014); }\n"
                    "    jump_original(0x5000, sp); /* in C, but left out */\n",
                    "untranslated:\n"
                    "  source.c:2: void Called(void) { call_original(0x5014); }\n"
                    "unverified:\n"
                    "dead:\n"
                    "  500A 500E Uncalled: nothing calls it\n"
                    "  5014 5016 Second+$6: its caller is made up\n"
                    "coverage: 1 untranslated, 0 unverified, 2 dead\n") == 1);
}

static void test_what_ran_isnt_dead(void)
{
    assert(coverage(REASONS "5006 500A never equal\n", ALL, "", NULL) == 1);
    assert(coverage(REASONS, ALL "original 5014\n", "", NULL) == 1);
}

static void test_a_dead_entry_needs_a_range_and_a_reason(void)
{
    assert(coverage(REASONS "5006 500A\n", ALL_BUT_5006, "", NULL) == 2);
    assert(coverage(REASONS "5006 never equal\n", ALL_BUT_5006, "", NULL) == 2);
    assert(coverage(REASONS "500A 5006 never equal\n", ALL_BUT_5006, "", NULL) == 2);
    assert(coverage(REASONS "5007 500A never equal\n", ALL_BUT_5006, "", NULL) == 2);
}

int main(void)
{
    static uint8_t image[RAM_SIZE];
    for (size_t i = 0; i < sizeof Program / sizeof *Program; i++)
        image[0x5000 + 2 * i] = (uint8_t)(Program[i] >> 8),
                           image[0x5001 + 2 * i] = (uint8_t)Program[i];
    save("entry.bin", image, sizeof image);
    text("symbols.txt", "# a comment\n"
                        "00001000 Before code\n"
                        "00005000 First code\n"
                        "0000500A Uncalled code\n"
                        "0000500E Second code\n"
                        "00005016 Third code\n"
                        "00005018 Table data\n"
                        "FFFF8240 PALETTE reg\n");
    test_nothing_is_missing_if_all_has_run_or_has_a_reason();
    test_code_in_C_that_never_ran_is_unverified();
    test_code_thats_not_in_C_is_untranslated();
    test_a_call_to_the_original_in_a_source_is_untranslated();
    test_what_ran_isnt_dead();
    test_a_dead_entry_needs_a_range_and_a_reason();
    return 0;
}
