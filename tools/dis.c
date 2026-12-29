/* dis IMAGE SYMBOLS START END: disassembles [START, END), in hex, of the entry image that extract
   wrote, or of any other 512 KB of memory. Never shipped. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m68k.h"
#include "mem.h"

static char Names[RAM_SIZE][64];

/* Musashi's disassembler reads through these. */
unsigned int m68k_read_disassembler_16(unsigned int a) { return rd16(a); }
unsigned int m68k_read_disassembler_32(unsigned int a) { return rd32(a); }

static bool load_image(const char *path)
{
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(ram, 1, RAM_SIZE, f) : 0;
    if (f)
        fclose(f);
    if (n != RAM_SIZE)
        fprintf(stderr, "dis: %s isn't 512 KB of memory, such as `mise run extract` writes\n",
                path);
    return n == RAM_SIZE;
}

static bool load_names(const char *path)
{
    char line[256], name[sizeof Names[0]];
    unsigned a;
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "dis: can't read %s\n", path);
        return false;
    }
    memset(Names, 0, sizeof Names);
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "%x %63s", &a, name) == 2 && a < RAM_SIZE)
            strcpy(Names[a], name);
    fclose(f);
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 5) {
        fprintf(stderr, "usage: dis IMAGE SYMBOLS START END\n");
        return 2;
    }
    char *stop[2];
    unsigned long start = strtoul(argv[3], &stop[0], 16), end = strtoul(argv[4], &stop[1], 16);
    if (*stop[0] || *stop[1] || start % 2 || start >= end || end > RAM_SIZE) {
        fprintf(stderr, "dis: START and END are 0 to 80000, in hex, and START is even\n");
        return 2;
    }
    if (!load_image(argv[1]) || !load_names(argv[2]))
        return 1;
    for (unsigned a = (unsigned)start; a < end;) {
        char text[200];
        unsigned len = m68k_disassemble(text, a, M68K_CPU_TYPE_68000);
        if (Names[a][0])
            printf("%s:\n", Names[a]);
        printf("%06X  ", a);
        for (unsigned i = 0; i < 10; i += 2)
            if (i < len)
                printf("%04X", rd16(a + i));
            else
                printf("    ");
        printf("  %s\n", text);
        a += len;
    }
    return 0;
}
