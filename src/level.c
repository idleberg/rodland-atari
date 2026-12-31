/* Levels and maps, from the Amiga port's src/level.c. */
#include "game.h"

#define LEVEL_RECORDS 0x31D2u
#define LEVEL_RECORD_SIZE 0x74
#define BOSS_RECORDS 0x43F2u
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

/* $6758 */
uint32_t BossRecordSet(void)
{
    uint32_t record = BOSS_RECORDS + rd16(LevelIndex) / 10u * LEVEL_RECORD_SIZE;
    charge(0x6758, 208 + mulu_cycles(LEVEL_RECORD_SIZE, 4));
    wr32(LevelRecord, record);
    return record;
}

/* $69C8. first is below 0, and nothing uses it. */
uint16_t ExtraStageMapPack(uint16_t level, uint16_t *first)
{
    charge(0x69C8, 180);
    *first = (uint16_t)-level;
    return (uint16_t)(level / 10 + 0x21);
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

/* $6A0E: the next MapPackFreeStale frees it, if nobody asks for it again. */
void MapPackUnref(void)
{
    if (ORIGINAL(0x6A0E))
        return;
    charge(0x6A0E, 32);
    wr16(MapPackWanted, 0);
}

/* $6A36 */
static void MapPackFree(void)
{
    uint32_t at = rd32(MapPackPtr);
    uint16_t pack = rd16(MapPackLoaded);
    charge(0x6A36, 76);
    wr16(MapPackLoaded, 0);
    pack_place place = PackLookup(pack);
    charge(0x6A4A, 48);
    FreeMem(at, place.size + PACK_SPACE);
    charge(0x6A56, 16);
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

/* $693E: a pack with maps has how many there are, the palette at +$C, the maps from +$2C on, and
   then their tiles. The load never fails here, so the way out for that, at $69B8, isn't here. */
static void MapPackLoad(void)
{
    uint16_t pack = rd16(MapPackWanted);
    charge(0x693E, 44);
    wr16(MapPackLoaded, pack);
    pack_place place = PackLookup(pack);
    charge(0x694C, 68);
    uint32_t at = AllocMemWait(place.size + PACK_SPACE);
    charge(0x695A, 48);
    charge(0x6960, -4 + 68);
    wr32(MapPackPtr, at);
    DiskReadRetry(place.sector, place.count, 0, at);
    charge(0x6972, 44);
    charge(0x697A, -4 + 44);
    Unpack(at);
    charge(0x6984, 172 + mulu_cycles(MAP_SIZE, 4));
    uint32_t palette = at + 0xC, maps = at + 0x2C;
    wr32(MapPalette, palette);
    wr16(palette + 8, 0x57D); /* in place of two of the pack's */
    wr16(palette + 10, 0x24A);
    wr32(MapMaps, maps);
    wr32(MapTiles, maps + rd16(at) * (uint32_t)MAP_SIZE);
}

/* $6A24 */
void MapPackLoadPending(void)
{
    if (ORIGINAL(0x6A24))
        return;
    charge(0x6A24, 24);
    uint16_t pack = rd16(MapPackWanted);
    if (pack) {
        charge(0x6A2A, -4 + 24);
        if (pack != rd16(MapPackLoaded)) {
            charge(0x6A30, -4 + 20);
            MapPackLoad();
        }
    }
    charge(0x6A34, 16);
}

/* --- The map's picture --- */

#define MAP_WIDTH 16
#define TILE_SIZE 0x80 /* 16 rows of a word in each of the four planes: */
#define TILE_PLANE 0x20
#define TILE_ROWS 16

/* $C9E2 */
static void TileCopy(uint32_t tile, uint32_t to, int rows)
{
    charge(0xC9E2, 44);
    for (; rows; rows--, tile += 2, to += SCREEN_BYTES) {
        charge(0xC9FE, 12);
        charge(0xC9F4, 56);
        for (uint32_t plane = 0; plane < 4; plane++)
            wr16(to + 2 * plane, rd16(tile + TILE_PLANE * plane));
    }
    charge(0xC9FE, 16);
    charge(0xCA02, 16);
    cpu_set_a3(tile + 2 * TILE_PLANE), cpu_set_a4(tile + 3 * TILE_PLANE);
}

/* $C9A6: the map into a screen, but for its first row. Of its last one, only the upper half is on
   the screen. */
static void MapDrawList(uint32_t list)
{
    charge(0xC9A6, 44);
    uint32_t to = rd32(list + SCREEN_AT), cell = rd32(LevelMap) + MAP_WIDTH;
    for (int row = 12; row >= 0; row--, to += TILE_ROWS * SCREEN_BYTES - 8 * MAP_WIDTH) {
        charge(0xC9B2, 4);
        for (int col = MAP_WIDTH - 1; col >= 0; col--, to += 8) {
            charge(0xC9B4, 116);
            uint32_t tile = rd32(MapTiles) + rd8(cell++) * TILE_SIZE;
            if (!row)
                charge(0xC9CA, -4 + 4);
            charge(0xC9CC, 20);
            TileCopy(tile, to, row ? TILE_ROWS : TILE_ROWS / 2);
            charge(0xC9CE, col ? 64 : 68);
        }
        charge(0xC9D8, row ? 20 : 24);
    }
    charge(0xC9E0, 16);
}

/* $C996: into both of the screens that others are copied from, if there are two */
void MapDraw(void)
{
    if (ORIGINAL(0xC996))
        return;
    charge(0xC996, 36);
    MapDrawList(rd32(BlitSource));
    charge(0xC99C, 44);
    uint32_t second = rd32(BlitSource2);
    if (second != rd32(BlitSource))
        MapDrawList(second);
    else
        charge(0xC9E0, 16);
}

/* $CAE4: a tile through its mask, on top of the map's */
static void TileBlit(uint32_t to, uint32_t map, uint32_t tile, uint32_t mask)
{
    charge(0xCAE4, 12);
    for (int row = TILE_ROWS - 1; row >= 0; row--, to += SCREEN_BYTES, map += 2, tile += 2) {
        charge(0xCAEA, row ? 204 : 208);
        uint16_t drawn = rd16(mask);
        mask += 2;
        for (uint32_t plane = 0; plane < 4; plane++) {
            uint16_t under = rd16(map + TILE_PLANE * plane), v = rd16(tile + TILE_PLANE * plane);
            wr16(to + 2 * plane, (uint16_t)(under ^ ((under ^ v) & drawn)));
        }
    }
    charge(0xCB2E, 16);
    cpu_set_a3(mask);
}

/* $CAAE: the place of a tile into a screen's queue */
static void tile_queue(uint32_t list, uint16_t at)
{
    uint32_t entry = rd32(list + SCREEN_QUEUE_END);
    charge(0xCAAE, 100);
    wr16(entry, TILE_ROWS << 6 | 1);
    wr16(entry + 2, SCREEN_BYTES - 8);
    wr16(entry + 4, at);
    wr16(entry + 6, 0);
    wr32(list + SCREEN_QUEUE_END, entry + 6);
}

#define NO_TILE 0xCAC4u /* nothing but 0, also for its mask */

/* $CA3E */
void TileDraw(uint16_t col, uint16_t row, int16_t tile, bool queue)
{
    if (ORIGINAL(0xCA3E, D0, col, D1, row, D2, (uint16_t)tile, D7, queue))
        return;
    charge(0xCA3E, 216);
    uint32_t map = rd32(MapTiles) + rd8(rd32(LevelMap) + MAP_WIDTH * row + col) * TILE_SIZE;
    /* the map's first row isn't on the screen */
    uint32_t line = LINE_OFFSETS + (uint32_t)(2 * (row - 1));
    uint16_t at = (uint16_t)(rd16(line) * TILE_ROWS + 8 * col);
    IntsOff();
    if (queue) {
        charge(0xCA74, -4 + 28);
        tile_queue(CopperListA, at);
        charge(0xCA7A, 28);
        tile_queue(CopperListB, at);
    }
    charge(0xCA80, 52);
    uint32_t from = NO_TILE, mask = NO_TILE;
    if (tile >= 0) {
        charge(0xCA8A, -4 + 64);
        from = TILE_GFX + (uint32_t)tile * TILE_SIZE;
        mask = rd32(TileMasks) + (uint32_t)tile * TILE_PLANE;
    } else {
        charge(0xCA9A, 12);
    }
    charge(0xCAA0, 20);
    TileBlit(rd32(Screen + SCREEN_AT) + (uint32_t)(int16_t)at, map, from, mask);
    IntsOn(0xCAA2);
    charge(0xCAAC, 16);
}

/* $CA04: a flower's next tile, and another one's with each picture */
void FlowersAnimate(void)
{
    if (ORIGINAL(0xCA04))
        return;
    charge(0xCA04, 64);
    uint16_t n = rd16(PictureCount + 2), i = n & 15;
    int16_t tile = (int16_t)((((n >> 4) + i) & 3) - 1);
    if (tile < 0) {
        charge(0xCA18, -4 + 4);
        tile = 1;
    }
    charge(0xCA1A, 92);
    uint32_t cell = FlowerCells + 4u * i;
    cpu_set_a4(cell + 2);
    uint16_t col = rd16(cell), row = rd16(cell + 2);
    if (rd16(FlowerMap + 2u * row) >> col & 1) {
        charge(0xCA38, 24);
        TileDraw(col, row, (int16_t)(tile + rd16(FlowerKind)), true);
    }
    charge(0xCA3C, 16);
}

/* --- What's in a level --- */

/* A level's record. */
#define L_LIFTS 0x2      /* the columns of two, or negative */
#define L_BOBBERS 0x4    /* a column and a row for each of two, or negative */
#define L_CELL_PAIRS 0x8 /* two for each of two pairs, or negative */
#define L_ENEMIES 0x12   /* six of 4 bytes: a column, or negative, a row, the bank and the path */
#define L_FLOORS 0x2A    /* a word for each row: */
#define L_FLOWERS 0x44
#define L_LADDERS 0x5E /* their tops. Each is three rows high */
#define MAP_ROWS 13
#define LADDER_ROWS 11

/* The words for all rows, and one more after them. at is where the original does it. */
static void rows_copy(uint32_t at, uint32_t from, uint32_t to, uint16_t last)
{
    for (int left = MAP_ROWS; left; left--, from += 2, to += 2) {
        charge(at, left > 1 ? 24 : 28);
        wr16(to, rd16(from));
    }
    charge(at + 6, 28);
    wr16(to, last);
}

/* $6A58 */
void LevelFloors(void)
{
    if (ORIGINAL(0x6A58))
        return;
    charge(0x6A58, 40);
    rows_copy(0x6A68, rd32(LevelRecord) + L_FLOORS, FloorMap, 0xFFFF);
}

/* $6A74. The original divides all of D0, and counts on the upper half being 0. */
void LevelFlowers(void)
{
    if (ORIGINAL(0x6A74, D0, 0))
        return;
    charge(0x6A74, 232 + mulu_cycles(3, 4));
    uint32_t rows = rd32(LevelRecord) + L_FLOWERS, to = FlowerCells;
    wr16(FlowerCount, 16);
    wr16(FlowerKind, rd16(LevelIndex) % 6 * 3);
    rows_copy(0x6A9E, rows, FlowerMap, 0);
    for (uint16_t row = 0; row < MAP_ROWS; row++) {
        charge(0x6AAE, 12);
        uint16_t cells = rd16(rows + 2u * row);
        for (uint16_t col = MAP_WIDTH; col-- > 0; cells = (uint16_t)(cells << 1)) {
            charge(0x6AB2, 16);
            if (cells & 0x8000) {
                charge(0x6AB6, -4 + 24);
                wr16(to, col);
                wr16(to + 2, row);
                to += 4;
            }
            charge(0x6ABE, col ? 12 : 16);
        }
        charge(0x6AC2, row < MAP_ROWS - 1 ? 12 : 16);
    }
    charge(0x6AC6, 12);
    for (uint32_t i = 0; i < 16; i++) { /* each changes places with any of them */
        charge(0x6ACC, 20);
        uint32_t other = FlowerCells + (RandomNext() & 0x3C), cell = FlowerCells + 4 * i;
        charge(0x6AD0, i < 15 ? 80 : 84);
        uint32_t was = rd32(cell);
        wr32(cell, rd32(other));
        wr32(other, was);
    }
    charge(0x6AE4, 16);
}

/* $6B36: row counts from the bottom */
static void LadderDraw(uint16_t col, uint16_t row)
{
    static const struct {
        uint32_t at;
        int cycles;
    } parts[] = {{0x6B36, 52}, {0x6B44, 48}, {0x6B4E, 28}};
    for (uint16_t i = 0; i < 3; i++) {
        charge(parts[i].at, parts[i].cycles);
        charge(0x6B56, 16);
        TileDraw(col, (uint16_t)(LADDER_ROWS - 1 - row + i), (int16_t)(0x12 + i), false);
    }
}

/* $6AE6: draws them, and then LadderMap has all of their cells */
void LevelLadders(void)
{
    if (ORIGINAL(0x6AE6))
        return;
    charge(0x6AE6, 44);
    uint32_t tops = rd32(LevelRecord) + L_LADDERS, to = LadderMap;
    for (uint16_t row = LADDER_ROWS; row-- > 0;) {
        charge(0x6AF4, 12);
        uint16_t cells = rd16(tops + 2u * (LADDER_ROWS - 1 - row));
        for (uint16_t col = MAP_WIDTH; col-- > 0; cells = (uint16_t)(cells << 1)) {
            charge(0x6AF8, 16);
            if (cells & 0x8000) {
                charge(0x6AFC, -4 + 60);
                LadderDraw(col, row);
                charge(0x6B02, 44);
            }
            charge(0x6B06, col ? 12 : 16);
        }
        charge(0x6B0A, row ? 12 : 16);
    }
    charge(0x6B0E, 32);
    uint16_t above = 0, above2 = 0;
    for (int left = LADDER_ROWS; left; left--, tops += 2, to += 2) {
        charge(0x6B1A, left > 1 ? 48 : 52);
        uint16_t cells = rd16(tops);
        wr16(to, cells | above | above2);
        above2 = above;
        above = cells;
    }
    charge(0x6B2C, 48);
    wr16(to, above | above2);
    wr16(to + 2, above);
    wr16(to + 4, 0);
}

#define CELL_PAIR_TILE 0x15 /* the first of its four */

/* $682C: a tile of one */
static void cell_pair_tile(uint16_t col, uint16_t row, int16_t tile)
{
    charge(0x682C, 16);
    TileDraw(col, row, tile, false);
}

/* $67E2: draws one end of a pair, 2 by 2 cells from a column and a row on, and writes the X and Y
   of the middle of its bottom. */
static void CellPairEnd(uint16_t cell, uint32_t to)
{
    uint16_t col = (uint16_t)(int8_t)(cell >> 8), row = (uint16_t)(int8_t)cell;
    charge(0x67E2, 152);
    wr16(to, (uint16_t)((col + 1) << 4));
    wr16(to + 2, (uint16_t)((row + 1) << 4));
    charge(0x6806, 40);
    cell_pair_tile(col, row, CELL_PAIR_TILE);
    charge(0x680E, 48);
    cell_pair_tile(col, (uint16_t)(row + 1), CELL_PAIR_TILE + 2);
    charge(0x6818, 48);
    cell_pair_tile((uint16_t)(col + 1), row, CELL_PAIR_TILE + 1);
    charge(0x6822, 32);
    cell_pair_tile((uint16_t)(col + 1), (uint16_t)(row + 1), CELL_PAIR_TILE + 3);
    charge(0x6800, 52);
}

/* $67D4 */
static void LevelCellPair(uint32_t pair, uint32_t to)
{
    charge(0x67D4, 12);
    if (pair & 0x80000000) {
        charge(0x67DC, 56);
        wr32(to, 0);
        wr32(to + 4, 0);
        return;
    }
    charge(0x67D6, -4 + 20);
    CellPairEnd((uint16_t)pair, to);
    charge(0x67D8, 16);
    CellPairEnd((uint16_t)(pair >> 16), to + 4);
}

/* $67BE */
void LevelCellPairs(void)
{
    if (ORIGINAL(0x67BE))
        return;
    uint32_t pairs = rd32(LevelRecord) + L_CELL_PAIRS;
    charge(0x67BE, 60);
    LevelCellPair(rd32(pairs), CellPairs);
    charge(0x67CC, 24);
    LevelCellPair(rd32(pairs + 4), CellPairs + 8);
}

#define LIFT_SLOT 0x16C /* its record in Lifts */

/* $679C */
static void LiftSpawn(int8_t col, uint32_t lift)
{
    charge(0x679C, 12);
    if (col >= 0) {
        charge(0x679E, -4 + 64);
        uint32_t object = ObjectSpawn(0xA6AE); /* TaskLift */
        charge(0x67AC, 84);
        wr32(object + LIFT_SLOT, lift);
        wr16(object + OBJ_X, (uint16_t)(col * 16));
    }
    charge(0x67BC, 16);
}

/* $6786 */
void LevelLifts(void)
{
    if (ORIGINAL(0x6786))
        return;
    uint32_t cols = rd32(LevelRecord) + L_LIFTS;
    charge(0x6786, 56);
    LiftSpawn((int8_t)rd8(cols), Lifts);
    charge(0x6794, 20);
    LiftSpawn((int8_t)rd8(cols + 1), Lifts + 6);
}

/* A lift's record */
#define LIFT_X 0x2
#define LIFT_Y 0x4 /* where it is in the next frame */

/* $A736: the end of a rod gets it. That's 50 points, and it leaves its pieces. */
static bool LiftShot(void)
{
    charge(0xA736, 28);
    uint32_t player = PlayerHolding(20, 16);
    charge(0xA73E, 12);
    if (player) {
        charge(0xA740, -4 + 44);
        wr32(CurrentTask + OBJ_RECORD, player);
        ObjectSpawnChild(0xA636); /* TaskLiftPieces */
        charge(0xA74C, 24);
        ScorePopup(50);
        charge(0xA752, 24);
        PlaySfx(11);
        charge(0xA758, 4);
    }
    charge(0xA75A, 16);
    return player != 0;
}

/* $A6AE: comes from below again and again, each time another one and at another speed. */
void TaskLift(void)
{
    uint32_t object = CurrentTask;
    int before = -4;
    do {
        charge(0xA6AE, 20);
        Yield();
        charge(0xA6B2, 24);
    } while (!rd8(InGame));
    uint32_t lift = rd32(object + LIFT_SLOT); /* LiftSpawn has set it by now */
    for (;; before = 0) {
        charge(0xA6B8, before + 88);
        set_flags(2);
        wr16(object + TASK_PRIO, 0xFF);
        wr16(object + OBJ_Y, 0xF0);
        wr8(object + OBJ_FRAME, 0x10);
        uint32_t random = RandomNext();
        charge(0xA6D4, 48);
        wr8(object + OBJ_FRAME + 1, (uint8_t)((random & 3) + 12));
        random = RandomNext();
        charge(0xA6E4, 72);
        uint32_t dy = -((random & 0x3FFF) + 0x4001);
        wr32(object + OBJ_DY, dy);
        wr8(object + LIFT_SLOT, 0); /* the address there, and not the record */
        bool shot;
        do {
            charge(0xA6FA, 144);
            uint32_t y = rd32(object + OBJ_Y) + dy;
            cpu_set_a3(lift);
            wr8(lift, 0xFF);
            wr32(object + OBJ_Y, y);
            wr16(lift + LIFT_Y, (uint16_t)((y + dy) >> 16));
            wr16(lift + LIFT_X, (uint16_t)obj_x());
            bool expired = ObjectStep();
            charge(0xA71C, 12);
            if (expired) {
                charge(0xA72C, 40);
                cpu_set_a3(lift);
                wr8(lift, 0);
                ObjectExit();
            }
            charge(0xA71E, -4 + 20);
            shot = LiftShot();
            charge(0xA720, 12);
            if (shot)
                break;
            charge(0xA722, -4 + 28);
        } while (obj_y() >= -16);
        if (!shot)
            charge(0xA72A, -4 + 12);
    }
}

/* A bobber's fields, past an object's */
#define BOB_LEFT 0x136 /* ticks until it turns around. In the last 11 of them it rests */
#define BOB_SPAN 0x16C /* and how many that is for a whole way */

/* $A7E0: what a bobber goes up and down over */
void TaskBobberMount(void)
{
    charge(0xA7E0, 88);
    set_flags(2);
    wr16(CurrentTask + TASK_PRIO, 0xFE);
    wr16(CurrentTask + OBJ_FRAME, 0x101C);
    ObjectStepUntil();
    charge(0xA7FC, 12);
    ObjectExit();
}

/* $A75C: goes down and up again, farther if it's more to the right. A player who touches it dies.
 */
void TaskBobber(void)
{
    uint32_t object = CurrentTask;
    bool expired;
    do {
        charge(0xA75C, 20);
        Yield();
        charge(0xA760, 24);
    } while (!rd8(InGame));
    charge(0xA766, -4 + 28);
    ObjectSpawnChild(0xA7E0); /* TaskBobberMount */
    charge(0xA76E, 172);
    set_flags(2);
    wr16(object + TASK_PRIO, 0xFF);
    wr16(object + OBJ_FRAME, 0x1010);
    wr16(object + OBJ_Y + 2, 0x8000); /* half a pixel */
    wr32(object + OBJ_DY, 0x4000);
    uint16_t span = (uint16_t)((rd16(object + OBJ_X) >> 5) + 80);
    wr16(object + BOB_LEFT, span); /* it starts in the middle */
    wr16(object + BOB_SPAN, (uint16_t)(span * 2));
    do {
        uint16_t left = rd16(object + BOB_LEFT);
        charge(0xA7A8, 28);
        if (left >= 12) {
            charge(0xA7B0, -4 + 40);
            wr32(object + OBJ_Y, rd32(object + OBJ_Y) + rd32(object + OBJ_DY));
        }
        charge(0xA7B8, 28);
        wr16(object + BOB_LEFT, --left);
        if (!left) {
            charge(0xA7BE, -4 + 44);
            wr16(object + BOB_LEFT, rd16(object + BOB_SPAN));
            wr32(object + OBJ_DY, -rd32(object + OBJ_DY));
        }
        charge(0xA7C8, 28);
        uint32_t player = PlayerTouching(12, 24);
        charge(0xA7D0, 12);
        if (player) {
            charge(0xA7D2, -4 + 16);
            wr8(player + P_DYING, 0xFF);
        }
        charge(0xA7D6, 20);
        expired = ObjectStep();
        charge(0xA7DA, 12);
    } while (!expired);
    charge(0xA7DC, -4 + 12);
    ObjectExit();
}

/* $6840 */
static void BobberSpawn(uint16_t cell)
{
    charge(0x6840, 12);
    if (!(cell & 0x8000)) {
        charge(0x6842, -4 + 52);
        uint32_t object = ObjectSpawn(0xA75C); /* TaskBobber */
        charge(0x684E, 128);
        wr16(object + OBJ_X, (uint16_t)((cell >> 8) * 16));
        wr16(object + OBJ_Y, (uint16_t)((int8_t)cell * 16 + 8));
    }
    charge(0x686A, 16);
}

/* $6832 */
void LevelBobbers(void)
{
    if (ORIGINAL(0x6832))
        return;
    uint32_t cells = rd32(LevelRecord) + L_BOBBERS;
    charge(0x6832, 48);
    BobberSpawn(rd16(cells));
    charge(0x683C, 12);
    BobberSpawn(rd16(cells + 2));
}

/* $688E */
static void EnemySpawn(uint32_t enemy)
{
    charge(0x688E, 20);
    if (!(rd8(enemy) & 0x80)) {
        charge(0x6892, -4 + 100);
        IntsOff();
        uint32_t object = ObjectSpawn(0x8D2A); /* TaskEnemy */
        charge(0x68AC, 44);
        charge(0x68B4, -4 + 148);
        uint16_t x = (uint16_t)(rd8(enemy) * 16), y = (uint16_t)((int8_t)rd8(enemy + 1) * 16);
        wr8(object + OBJ_FRAME, rd8(enemy + 2));
        wr32(object + OBJ_PATH,
             BonusPaths + (uint32_t)(int16_t)rd16(BonusPaths + 2u * rd8(enemy + 3)));
        wr16(object + OBJ_X, x);
        wr16(object + OBJ_HOME_X, x);
        if (x <= 128) { /* it looks to the middle */
            charge(0x68E0, -4 + 20);
            wr8(object + OBJ_FLAGS, rd8(object + OBJ_FLAGS) | 1);
        }
        charge(0x68E6, 72);
        wr16(object + OBJ_Y, y);
        wr16(object + OBJ_HOME_Y, y);
        wr16(EnemiesLeft, (uint16_t)(rd16(EnemiesLeft) + 1));
        IntsOn(0x68FA);
    }
    charge(0x6904, 16);
}

/* $686C */
void EnemiesSpawn(void)
{
    if (ORIGINAL(0x686C))
        return;
    uint32_t enemy = rd32(LevelRecord) + L_ENEMIES;
    charge(0x686C, 68);
    wr16(EnemiesLeft, 0);
    wr16(BonusesOut, 0);
    for (int left = 6; left; left--, enemy += 4) {
        charge(0x6880, 20);
        EnemySpawn(enemy);
        charge(0x6882, 32);
    }
    charge(0x688A, -4 + 24);
}
