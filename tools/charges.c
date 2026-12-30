/* charges IMAGE START END: the charges for translated code (ADR 0008). For each basic block of
   [START, END), in hex, of the entry image that extract wrote, prints what its C passes to charge()
   at the block's top: its address, and its instructions' cycles in their order, with a conditional
   branch counted as taken. When the branch falls through instead, the next block charges the
   difference too. What depends on data is listed, and the C adds that at run time. A block that's
   too long for one charge is split by giving a START inside it. From the arcade port's
   tools/charges.c. Never shipped. */
#include <stdio.h>
#include <stdlib.h>

#include "m68k.h"
#include "mem.h"
#include "timing.h"

static bool Leader[RAM_SIZE / 2];

/* Musashi reads through these. Nothing runs, so nothing is written. */
unsigned int m68k_read_memory_8(unsigned int a) { return rd8(a); }
unsigned int m68k_read_memory_16(unsigned int a) { return rd16(a); }
unsigned int m68k_read_memory_32(unsigned int a) { return rd32(a); }
unsigned int m68k_read_disassembler_16(unsigned int a) { return rd16(a); }
unsigned int m68k_read_disassembler_32(unsigned int a) { return rd32(a); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { (void)a, (void)v; }
void m68k_write_memory_16(unsigned int a, unsigned int v) { (void)a, (void)v; }
void m68k_write_memory_32(unsigned int a, unsigned int v) { (void)a, (void)v; }

int main(int argc, char **argv)
{
    if (argc != 4) {
        fputs("usage: charges IMAGE START END\n", stderr);
        return 2;
    }
    char *stop[2];
    unsigned long start = strtoul(argv[2], &stop[0], 16), end = strtoul(argv[3], &stop[1], 16);
    if (*stop[0] || *stop[1] || start % 2 || end % 2 || start >= end || end > RAM_SIZE) {
        fputs("charges: START and END are 0 to 80000, in hex, and even\n", stderr);
        return 2;
    }
    FILE *f = fopen(argv[1], "rb");
    size_t n = f ? fread(ram, 1, RAM_SIZE, f) : 0;
    if (f)
        fclose(f);
    if (n != RAM_SIZE) {
        fprintf(stderr, "charges: %s isn't 512 KB of memory, such as `mise run extract` writes\n",
                argv[1]);
        return 1;
    }
    timing_init();
    timing_leaders((uint32_t)start, (uint32_t)end, Leader);
    for (uint32_t a = (uint32_t)start; a < end;) {
        uint32_t block = a;
        int sum = 0;
        bool left_over = false;
        timing_insn in;
        do {
            in = timing_count(a, &left_over);
            sum += in.cycles;
            if (in.dynamic)
                printf("          depends on data: $%06X\n", (unsigned)a);
            a += in.len;
        } while (a < end && !Leader[(a - start) / 2]);
        printf("0x%06X, %4d", (unsigned)block, sum);
        if (in.cond)
            printf("  falling through: %+d", in.not_taken);
        if (left_over) /* the block below can have them, if it starts with 2 idle ones */
            printf("  2 left over");
        putchar('\n');
    }
    return 0;
}
