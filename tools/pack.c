/* pack <frame size> <out>: packs the frames on stdin into out as a reference
   stream (tools/ref.h). `mise run capture` pipes Hatari's dumps through it, so
   the raw stream never lands on disk. Never shipped.

   Exits 0, 1 on a read or write error or when stdin ends inside a frame, or
   2 on bad arguments. */
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "ref.h"

int main(int argc, char **argv)
{
    char *end = NULL;
    unsigned long size = argc == 3 ? strtoul(argv[1], &end, 0) : 0;
    if (!size || *end) {
        fputs("usage: pack <frame size> <out>\n", stderr);
        return 2;
    }
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
#endif
    FILE *out = fopen(argv[2], "wb");
    if (!out) {
        fprintf(stderr, "pack: can't write %s\n", argv[2]);
        return 1;
    }
    bool ok = ref_pack(stdin, out, size);
    if (fclose(out) != 0 || !ok) {
        fprintf(stderr, "pack: %s: a read or write failed, or the input ended inside a frame\n",
                argv[2]);
        return 1;
    }
    return 0;
}
