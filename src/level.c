/* Levels and maps, from the Amiga port's src/level.c. */
#include "game.h"

#define TILE_GFX 0x117F0u /* 25 tiles, with 16 rows of a word in each of the four planes */

/* $6906: a word for each row of a tile, with 0 where all four planes are set */
void TileMasksBuild(void)
{
    if (ORIGINAL(0x6906))
        return;
    charge(0x6906, 32);
    uint32_t to = AllocMemWait(25 * 32), from = TILE_GFX;
    charge(0x6910, 32);
    wr32(TileMasks, to);
    for (int tile = 0; tile < 25; tile++, from += 0x60) {
        charge(0x691C, 4);
        for (int row = 0; row < 16; row++, from += 2, to += 2) {
            charge(0x691E, 68);
            wr16(to, (uint16_t)~(rd16(from) & rd16(from + 0x20) & rd16(from + 0x40) &
                                 rd16(from + 0x60)));
        }
        charge(0x6934, 4 + 20);
    }
    charge(0x693C, 4 + 16);
}

/* $6A14 */
void MapPackFreeStale(void)
{
    if (ORIGINAL(0x6A14))
        return;
    charge(0x6A14, 24);
    uint16_t loaded = rd16(MapPackLoaded);
    if (loaded) {
        charge(0x6A1A, -4 + 24);
        if (loaded != rd16(MapPackWanted)) {
            charge(0x6A20, -4 + 20);
            MapPackFree();
        }
    }
    charge(0x6A22, 16);
}
