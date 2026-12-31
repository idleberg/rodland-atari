/* Levels and maps, from the Amiga port's src/level.c. */
#include "game.h"

#define LEVEL_RECORDS 0x31D2u
#define LEVEL_RECORD_SIZE 0x74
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

/* $58A8: if the screen is clear */
void LoadingScreen(void)
{
    if (ORIGINAL(0x58A8))
        return;
    charge(0x58A8, 24);
    if (rd8(ScreenCleared)) {
        charge(0x58AE, -4 + 20);
        TextToLists();
        charge(0x58B4, 28);
        PaletteSet(0x58E8);
        charge(0x58BC, 20);
        ScreenClear();
        charge(0x58C0, 36);
        wr16(FadeDark, 0);
        PaletteRefresh();
        charge(0x58C8, 68);
        wr16(PrintDelay, 0);
        wr32(PrintColours, 0xE176);
        PrintString(0x5908); /* Loading */
        charge(0x58DE, 28);
        ObjectSpawn(0x5914); /* TaskLoading */
    }
    charge(0x58E6, 16);
}

/* $6772 */
uint32_t LevelRecordSet(void)
{
    uint32_t record = LEVEL_RECORDS + (uint32_t)(int16_t)(rd16(LevelIndex) * LEVEL_RECORD_SIZE);
    charge(0x6772, 60 + mulu_cycles(LEVEL_RECORD_SIZE, 4));
    wr32(LevelRecord, record);
    return record;
}

/* $69D8: the pack that has the level's map, and which level is the first one in there */
uint16_t LevelMapPack(uint16_t level, uint16_t *first)
{
    static const uint16_t firsts[] = {0, 2, 10, 20, 30};
    uint16_t i = 0;
    charge(0x69D8, 32);
    while (i < 4 && level >= firsts[i + 1]) {
        charge(0x69E4 + 10u * i, -4 + (i < 3 ? 28 : 8));
        i++;
    }
    charge(0x6A06, 16);
    *first = firsts[i];
    return (uint16_t)(0x1C + i);
}

/* $6A08 */
void MapPackRequest(uint16_t pack)
{
    if (ORIGINAL(0x6A08, D0, pack))
        return;
    charge(0x6A08, 28);
    wr16(MapPackWanted, pack);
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
