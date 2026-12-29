/* extract DISK OUT: writes the entry image to OUT/entry.bin, and every pack unpacked to
   OUT/<its offset on the disk, in hex>.bin. */
#include <stdio.h>

#include <SDL3/SDL.h>

#include "disk.h"
#include "mem.h"

static bool save(const char *dir, const char *name, const void *data, size_t size)
{
    char *path;
    SDL_asprintf(&path, "%s/%s.bin", dir, name);
    bool ok = SDL_SaveFile(path, data, size);
    if (!ok)
        fprintf(stderr, "extract: %s: %s\n", path, SDL_GetError());
    SDL_free(path);
    return ok;
}

int main(int argc, char **argv)
{
    static uint8_t unpacked[RAM_SIZE];
    char err[256], name[9];
    size_t size;
    int packs = 0;
    if (argc != 3) {
        fprintf(stderr, "usage: extract DISK OUT\n");
        return 2;
    }
    void *file = SDL_LoadFile(argv[1], &size);
    if (!file) {
        fprintf(stderr, "extract: %s\n", SDL_GetError()); /* it names the file */
        return 1;
    }
    bool ok = disk_load(file, size, err, sizeof err);
    SDL_free(file);
    if (!ok) {
        fprintf(stderr, "extract: %s: %s\n", argv[1], err);
        return 1;
    }
    if (!SDL_CreateDirectory(argv[2])) {
        fprintf(stderr, "extract: %s: %s\n", argv[2], SDL_GetError());
        return 1;
    }
    if (!save(argv[2], "entry", ram, sizeof ram))
        return 1;
    for (unsigned at = PACKS_START; at < PACKS_END; at += SECTOR_SIZE) {
        long n = disk_unpack(disk + at, PACKS_END - at, unpacked, sizeof unpacked);
        if (n < 0) /* no pack starts here: disk_load has checked those that do */
            continue;
        snprintf(name, sizeof name, "%05X", at);
        if (!save(argv[2], name, unpacked, (size_t)n))
            return 1;
        packs++;
    }
    printf("extract: %s -> %s/entry.bin and %d packs\n", argv[1], argv[2], packs);
    return 0;
}
