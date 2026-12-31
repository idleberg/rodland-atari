/* Game flow, from the Amiga port's src/flow.c. */
#include <string.h>

#include "disk.h"
#include "game.h"

#define TASK_PLAYER 0xBD4Eu
#define TASK_PLAYER_RECORD 0x116 /* the player, in its block */

/* A high score. The list is a ring: the next one is at +0, and the one before at +4. */
#define HISCORE_SIZE 0x18
#define HISCORE_SCORE 0x12

typedef struct {
    uint32_t player;
    uint16_t hud_row;
    uint8_t bank, ladder_frame;
    uint16_t start_x;
    uint8_t start_flags;
    uint16_t w3e; /* +$3E: meaning unknown */
    uint16_t life_char;
    uint32_t joy, name, streams, life_colours;
} setup;

/* $BCFA */
static void PlayerInit(const setup *s)
{
    uint32_t player = s->player;
    cpu_set_a3(s->life_colours), cpu_set_a4(player);
    charge(0xBCFA, 284);
    wr16(player + P_HUD_ROW, s->hud_row);
    wr8(player + P_BANK, s->bank);
    wr8(player + P_LADDER_FRAME, s->ladder_frame);
    wr16(player + P_START_X, s->start_x);
    wr8(player + P_START_FLAGS, s->start_flags);
    wr16(player + 0x3E, s->w3e);
    wr16(player + P_LIFE_CHAR, s->life_char);
    wr32(player + P_JOY, s->joy);
    wr32(player + P_NAME, s->name);
    wr32(player + P_STREAMS, s->streams);
    wr32(player + P_LIFE_COLOURS, s->life_colours);
    wr32(player + P_SCORE, 0);
    wr32(player + P_HISCORE, 0);
    wr8(player, 0);
    wr8(player + P_SMASH, 0);
    uint32_t task = SpawnTaskVblRetry(-1, 0x11A, TASK_PLAYER);
    charge(0xBD48, 40);
    wr32(task + TASK_PLAYER_RECORD, player);
}

/* $BCAE */
void PlayersInit(void)
{
    static const setup one = {Player1, 6,    0,        0,      0x60,    1,
                              0,       0x5B, JoyPort1, 0xED66, 0x13C26, 0xD89C},
                       two = {Player2, 0x11, 1,        1,      0xA0,    0,
                              0x20,    0x5D, JoyPort0, 0xED7C, 0x14026, 0xD8BC};
    if (ORIGINAL(0xBCAE))
        return;
    charge(0xBCAE, 92);
    PlayerInit(&one);
    charge(0xBCD4, 76);
    PlayerInit(&two);
}

/* $BE9E: the joystick, also into a demo, or what a demo has instead */
uint16_t PlayerReadInput(uint32_t player)
{
    if (ORIGINAL(0xBE9E, A4, player))
        return (uint16_t)cpu_reg(D0);
    charge(0xBE9E, 24);
    uint16_t in = rd16(rd32(player + P_JOY)); /* KeyboardInt writes it: the end of a charge */
    charge(0xBEA4, 24);
    uint32_t at = rd32(player + P_STREAM_AT);
    if (rd8(player + P_PLAYBACK)) {
        charge(0xBEB2, 44);
        uint8_t left = (uint8_t)(rd8(player + P_STREAM_LEFT) - 1);
        wr8(player + P_STREAM_LEFT, left);
        if (!left) {
            charge(0xBEBC, -4 + 28);
            at += 2;
            wr8(player + P_STREAM_LEFT, rd8(at + 1));
        }
        charge(0xBEC4, 44);
        wr32(player + P_STREAM_AT, at);
        return rd8(at);
    }
    charge(0xBEAA, -4 + 24);
    if (rd8(player + P_RECORDING)) {
        charge(0xBECE, 40);
        if ((uint8_t)in != rd8(player + P_INPUT_PREV)) {
            charge(0xBED8, -4 + 32);
            at += 2;
            wr8(at, (uint8_t)in);
            wr8(at + 1, 0);
        }
        charge(0xBEE0, 48);
        wr8(at + 1, (uint8_t)(rd8(at + 1) + 1));
        wr32(player + P_STREAM_AT, at);
        return in;
    }
    charge(0xBEB0, -4 + 16);
    return in;
}

/* $BDCE: a life, from the start of a level until the player's object ends it. Or none, once the
   game is over. */
static void PlayerLife(uint32_t player)
{
    int before = 0;
    for (;;) {
        charge(0xBDCE, before + 20);
        before = 0;
        WaitFrame();
        charge(0xBDD2, 24);
        if (!rd8(AbortOnFire)) {
            charge(0xBE4C, 48);
            cpu_set_a4(player);
            wr16(player + P_LIVES, 0);
            return;
        }
        charge(0xBDDA, 24);
        if (!rd8(InGame))
            continue;
        charge(0xBDE0, -4 + 24);
        if (!rd8(LevelOver))
            break;
    }
    charge(0xBDE6, -4 + 76);
    cpu_set_a4(player);
    wr8(player + P_DEAD, 0);
    wr16(player + P_COMBO, 0);
    uint32_t object = ObjectSpawn(0xB27A); /* TaskPlayerObject */
    charge(0xBDFA, 112);
    cpu_set_a4(player);
    wr32(object + OBJ_RECORD, player);
    wr16(object + OBJ_X, rd16(player + P_START_X));
    wr8(object + OBJ_FLAGS, rd8(player + P_START_FLAGS));
    wr8(object + OBJ_FRAME, rd8(player + P_BANK));
    DemoStreamStart(player);
    do {
        charge(0xBE18, 40);
        wr8(player + P_INPUT_PREV, rd8(player + P_INPUT));
        uint16_t in = PlayerReadInput(player);
        charge(0xBE22, 32);
        wr8(player + P_INPUT, (uint8_t)in);
        WaitFrame();
        charge(0xBE2A, 40);
        cpu_set_a4(player);
    } while (!rd8(player + P_DEAD));
    charge(0xBE34, -4 + 44);
    uint32_t score = rd32(player + P_SCORE);
    if (score > rd32(player + P_HISCORE)) {
        charge(0xBE3E, 16);
        wr32(player + P_HISCORE, score);
    }
    charge(0xBE42, 36);
    wr8(player + P_HIT, 0);
    PlayerStreamsOff(player);
    charge(0xBE4A, 16);
}

/* $BD76: a player's three lives. What a key can change in a VBL has its own charges. */
void PlayerGame(void)
{
    uint32_t player = rd32(CurrentTask + TASK_PLAYER_RECORD);
    if (ORIGINAL(0xBD76))
        return;
    charge(0xBD76, 112);
    cpu_set_a4(player);
    wr8(player + P_OUT, 0xFF);
    wr16(player + P_LIVES, 3);
    wr32(player + P_SCORE, 0);
    wr32(player + P_HISCORE, 0);
    wr8(player + P_EXTRA, 0);
    do {
        charge(0xBD90, 20);
        WaitFrame();
        charge(0xBD94, 24);
    } while (!rd8(AbortOnFire));
    charge(0xBD9A, -4 + 16);
    cpu_set_a4(player);
    for (;;) {
        charge(0xBD9E, 16);
        uint16_t lives = (uint16_t)(rd16(player + P_LIVES) - 1);
        wr16(player + P_LIVES, lives);
        charge(0xBDA2, 12);
        if (lives & 0x8000) {
            charge(0xBDA4, -4 + 16);
            wr16(player + P_LIVES, 0);
        }
        charge(0xBDA8, 36);
        wr8(player + P_OUT, 0);
        PlayerLife(player);
        charge(0xBDAE, 40);
        cpu_set_a4(player);
        bool over = rd8(DemoMode) | rd8(AttractAbort);
        charge(0xBDBA, 24);
        if (over || rd8(GameWon))
            break;
        charge(0xBDC0, -4 + 12);
        bool cheat = rd8(CheatOn);
        charge(0xBDC4, 12);
        if (cheat)
            continue;
        charge(0xBDC6, -4 + 12);
        lives = rd16(player + P_LIVES);
        charge(0xBDCA, 12);
        if (!lives) {
            charge(0xBDCC, -4 + 16);
            return;
        }
    }
    charge(0xBDCC, 16);
}

/* $BD4E: a player joins with fire, or for a demo */
void TaskPlayer(void)
{
    uint32_t player = rd32(CurrentTask + TASK_PLAYER_RECORD);
    for (;;) {
        int before = 0;
        charge(0xBD4E, 28);
        cpu_set_a4(player);
        wr8(player, 0);
        for (;;) {
            charge(0xBD54, 20);
            WaitFrame();
            charge(0xBD58, 24);
            if (rd8(JoinBlocked))
                continue;
            charge(0xBD5E, -4 + 40);
            cpu_set_a4(player);
            if (rd8(DemoMode))
                break;
            charge(0xBD68, -4 + 20);
            uint16_t in = PlayerReadInput(player);
            charge(0xBD6C, 16);
            if (in & 0x80) {
                before = -4;
                break;
            }
        }
        charge(0xBD70, before + 32);
        wr8(player, 0xFF);
        PlayerGame();
        charge(0xBD74, 12);
    }
}

/* $5718: the version and the keys, in the colours of the text at $5786 */
void TitleScreen(void)
{
    if (ORIGINAL(0x5718))
        return;
    charge(0x5718, 20);
    TextToLists();
    charge(0x571E, 28);
    PaletteSet(0x5766);
    charge(0x5726, 20);
    ScreenClear();
    charge(0x572A, 68);
    wr16(PrintDelay, 0);
    wr32(PrintColours, 0x5746);
    PrintString(0x5786);
    charge(0x5740, 20);
    FadeIn();
    charge(0x5744, 16);
}

/* $5122 */
bool AnyPlayerActive(void)
{
    if (ORIGINAL(0x5122))
        return !(cpu_reg(SR) & Z);
    charge(0x5122, 20);
    uint8_t active = rd8(Player1); /* a VBL's task writes these: the end of a charge */
    charge(0x5128, 12);
    active |= rd8(Player2);
    charge(0x512C, 32);
    return active;
}

/* $511A */
bool AttractAbortCheck(void)
{
    if (ORIGINAL(0x511A))
        return !(cpu_reg(SR) & Z);
    charge(0x511A, 12);
    bool abort = rd8(AttractAbort); /* a VBL can set it: the end of a charge */
    charge(0x511E, 12);
    if (!abort)
        return AnyPlayerActive();
    charge(0x5120, -4 + 16);
    return true;
}

/* $5592. What the interrupts write is read at the end of a charge. */
bool FireEdge(void)
{
    if (ORIGINAL(0x5592))
        return !(cpu_reg(SR) & Z);
    charge(0x5592, 20);
    uint16_t joy = rd16(JoyPort1);
    charge(0x5598, 12);
    joy |= rd16(JoyPort0);
    charge(0x559C, 20);
    if (!(joy & 0x80)) {
        charge(0x55A2, 20);
        wr8(FireReleased, rd8(FireReleased) | 0x80);
    }
    charge(0x55A8, 56);
    return joy & rd8(FireReleased) & 0x80;
}

/* $5586 */
void WaitFireUp(void)
{
    if (ORIGINAL(0x5586))
        return;
    charge(0x5586, 12);
    for (;;) {
        charge(0x558C, 20);
        bool fire = FireEdge();
        charge(0x558E, 12);
        if (!fire)
            break;
        charge(0x5588, 20);
        WaitFrame();
    }
    charge(0x5590, -4 + 16);
}

/* $54D8 */
void WaitTicksAbortable(int16_t ticks)
{
    if (ORIGINAL(0x54D8, D0, (uint16_t)ticks))
        return;
    charge(0x54D8, 16);
    wr8(AttractAbort, 0); /* a VBL can set it: a charge of its own */
    charge(0x54DC, 24);
    uint32_t until = rd32(FrameCount) + (uint32_t)ticks;
    charge(0x54E2, 24);
    for (;;) {
        charge(0x54EA, 16);
        uint32_t now = rd32(FrameCount);
        charge(0x54EE, 24);
        if ((int32_t)now >= (int32_t)until)
            break;
        charge(0x54F2, 28);
        bool fire = rd8(AbortOnFire), abort;
        charge(0x54FA, 12);
        if (fire) {
            abort = FireEdge();
        } else {
            charge(0x54FE, 12);
            abort = AttractAbortCheck();
        }
        charge(0x5502, 12);
        if (abort) {
            charge(0x5504, -4 + 24);
            return;
        }
        charge(0x54E6, 20);
        WaitFrame();
    }
    charge(0x5504, 24);
}

/* $DA98: a new entry at the end of the list */
static uint32_t HiScoreNew(void)
{
    charge(0xDA98, 24);
    uint32_t entry = AllocMemClear(HISCORE_SIZE);
    charge(0xDA9E, 220);
    wr32(entry + 4, rd32(HiScoreList + 4));
    wr32(HiScoreList + 4, entry);
    wr32(entry, HiScoreList);
    wr32(rd32(entry + 4), entry);
    wr32(entry + 8, 0x416D616E); /* Amanda */
    wr32(entry + 0xC, 0x64612020);
    wr32(entry + HISCORE_SCORE, 10000);
    wr16(entry + 0x16, 2);
    return entry;
}

/* $DB9C: what the disk has of each entry, 16 bytes from its name on */
static void HiScoreLoad(void)
{
    charge(0xDB9C, 32);
    uint32_t buf = AllocMemWait(SECTOR_SIZE);
    charge(0xDBA6, 28);
    wr32(HiScoreBuf, buf);
    charge(0xDBAC, -4 + 60);
    bool failed = DiskIo(HISCORE_SECTOR, 1, DISK_MOTOR_OFF, buf);
    charge(0xDBC0, 16);
    if (!failed) {
        charge(0xDBC4, -4 + 40);
        for (uint32_t entry = HiScoreList, from = buf;; from += 16) {
            charge(0xDBDA, 28);
            entry = rd32(entry);
            if (entry == HiScoreList)
                break;
            charge(0xDBD0, 88);
            memcpy(ram + entry + 8, ram + from, 16);
        }
    }
    charge(0xDBE0, 40);
    FreeMem(buf, SECTOR_SIZE);
}

/* $DA6C: ten entries, from 100,000 down to 10,000, and then the disk's, unless Del was pressed: it
   makes these the disk's */
void HiScoreInit(void)
{
    if (ORIGINAL(0xDA6C))
        return;
    charge(0xDA6C, 48);
    wr32(HiScoreList, HiScoreList);
    wr32(HiScoreList + 4, HiScoreList);
    for (uint16_t n = 10; n; n--) {
        charge(0xDA7A, 20);
        uint32_t entry = HiScoreNew();
        charge(0xDA7C, 48 + mulu_cycles(10000, 4));
        wr32(entry + HISCORE_SCORE, n * 10000u);
    }
    charge(0xDA8A, -4 + 32);
    if (rd8(HiScoreReset)) {
        HiScoreSave();
        return;
    }
    charge(0xDA94, 12);
    HiScoreLoad();
}

/* $E522 */
void TitlePictureLoad(void)
{
    if (ORIGINAL(0xE522))
        return;
    charge(0xE522, 24);
    pack_place place = PackLookup(0x25);
    charge(0xE528, 84);
    wr32(TitlePictureSize, place.size + PACK_SPACE);
    uint32_t block = AllocMemWait(place.size + PACK_SPACE);
    charge(0xE53A, 76);
    wr32(TitlePicture, block);
    DiskReadRetry(place.sector, place.count, 0, block);
    charge(0xE548, 20);
    DiskMotorOff();
    charge(0xE54C, 28);
    Unpack(block);
}

/* $E554 */
void TitlePictureFree(void)
{
    if (ORIGINAL(0xE554))
        return;
    charge(0xE554, 44);
    FreeMem(rd32(TitlePicture), rd32(TitlePictureSize));
}

/* The colours that change on the way down the title, and a picture of the story */
#define TITLE_SPLITS 0xEE4Cu
#define STORY_SPLITS 0xEE96u

/* $E5BC: on top of the title */
void TitleText(void)
{
    if (ORIGINAL(0xE5BC))
        return;
    charge(0xE5BC, 36);
    wr16(PrintDelay, 0);
    TextToScreen();
    charge(0xE5C4, 44);
    wr32(PrintColours, 0xE5D4);
    PrintString(0xE5F4);
}

/* $E560: the title, for ten seconds */
void AttractTitle(void)
{
    if (ORIGINAL(0xE560))
        return;
    charge(0xE560, 20);
    bool active = AnyPlayerActive();
    charge(0xE564, 12);
    if (!active) {
        charge(0xE566, -4 + 36);
        wr16(PrintDelay, 0);
        TextToLists();
        charge(0xE56E, 20);
        ScreenClear();
        charge(0xE572, 20);
        BlitQueueWait();
        charge(0xE576, 28);
        PaletteSet(0xE67E);
        charge(0xE57E, 20);
        charge(0xE69E, 20);
        PaletteSplitsSet(TITLE_SPLITS);
        charge(0xE582, 20);
        charge(0xE5A0, 68);
        PictureBlit(0xA00, 320, 200, 0x2800, rd32(TitlePicture), true);
        charge(0xE586, 16);
        wr16(ColorCycleCount, 0); /* a VBL's task reads it: a charge of its own */
        charge(0xE58A, 28);
        WaitTicksAbortable(500);
        charge(0xE592, 16);
        wr8(ColorCycleCount, 0xFF);
        charge(0xE596, 20);
        ScreenClear();
        charge(0xE59A, 20);
        charge(0xE6A6, 20);
        PaletteSplitsClear();
    }
    charge(0xE59E, 16);
}

/* A picture of the story is a pack, and it has pages: each a text, a palette, and maybe an image
   of its own. */
#define PICTURES 0xE83Cu
#define PICTURE_SIZE 0x10
#define PICTURE_PACK 0x0
#define PICTURE_PAGES 0x2
#define PICTURE_IMAGES 0x4   /* bit 0: the first page has one */
#define PICTURE_RELEASED 0x6 /* FireReleased at the start of a page */
#define PICTURE_TEXTS 0x8
#define PICTURE_PALETTES 0xC
#define IMAGE_SIZE 0x2400 /* 192 by 96 pixels */

/* $E6BE: unless it's cut short already */
void PictureLoad(uint16_t picture)
{
    bool cut;
    if (ORIGINAL(0xE6BE, D0, picture))
        return;
    charge(0xE6BE, 28);
    BankFreeUnused();
    charge(0xE6C4, 20);
    MapPackFreeStale();
    charge(0xE6C8, 148);
    uint32_t entry = PICTURES + PICTURE_SIZE * (uint32_t)picture;
    wr32(PictureBlock, 0);
    wr32(PictureEntry, entry);
    if (rd8(AbortOnFire)) {
        charge(0xE736, 12);
        cut = FireEdge();
    } else {
        charge(0xE6E6, -4 + 12);
        cut = AnyPlayerActive();
    }
    charge(0xE6EA, 12);
    if (!cut) {
        charge(0xE6EC, -4 + 44);
        pack_place place = PackLookup(rd16(entry + PICTURE_PACK));
        charge(0xE6F6, 104);
        wr32(PictureSize, place.size + PACK_SPACE);
        uint32_t block = AllocMemWait(place.size + PACK_SPACE);
        charge(0xE70A, 96);
        wr32(PictureBlock, block);
        DiskReadRetry(place.sector, place.count, 0, block);
        charge(0xE71A, 20);
        DiskMotorOff();
        charge(0xE71E, 36);
        Unpack(block);
        charge(0xE726, 12);
    }
    charge(0xE728, 16);
}

/* $E72A */
void PictureFree(void)
{
    if (ORIGINAL(0xE72A))
        return;
    charge(0xE72A, 44);
    FreeMem(rd32(PictureBlock), rd32(PictureSize));
}

/* $E7E2: the next image */
static void PictureShowImage(void)
{
    charge(0xE7E2, 68);
    PictureBlit(0xA20, 192, 96, 0x900, rd32(PictureStrip), false);
}

/* $E7FC */
static void PictureShowText(uint16_t page, uint32_t texts)
{
    charge(0xE7FC, 104);
    wr32(PrintColours, 0xE81C);
    wr8(PrintFireCuts, 0xFF);
    wr8(FontAlt, 0);
    PrintString(rd32(texts + 4u * page));
    charge(0xE816, 32);
    wr8(FontAlt, 0xFF);
}

/* $E73A: all its pages, a second after another, until it's cut short */
void PictureShow(void)
{
    if (ORIGINAL(0xE73A))
        return;
    charge(0xE73A, 28);
    if (!rd32(PictureBlock)) {
        charge(0xE7E0, 16);
        return;
    }
    charge(0xE742, 16);
    wr8(AttractAbort, 0); /* a key can set it in a VBL: a charge of its own */
    charge(0xE746, 36);
    wr16(PrintDelay, 4);
    TextToLists();
    charge(0xE750, 60);
    uint32_t entry = rd32(PictureEntry);
    uint16_t images = rd16(entry + PICTURE_IMAGES), page = 0;
    int before = 0;
    wr32(PictureStrip, rd32(PictureBlock));
    for (;;) {
        bool cut;
        charge(0xE760, 60);
        wr8(FireReleased, rd8(entry + PICTURE_RELEASED));
        if (rd8(AbortOnFire)) {
            charge(0xE736, 12);
            cut = FireEdge();
        } else {
            charge(0xE770, -4 + 12);
            cut = AttractAbortCheck();
        }
        charge(0xE774, 12);
        if (cut)
            break;
        charge(0xE776, -4 + 52);
        ScreenClear();
        charge(0xE77E, 132);
        PaletteSet(rd32(rd32(entry + PICTURE_PALETTES) + 4u * page));
        charge(0xE794, 20);
        charge(0xE6AE, 20);
        PaletteSplitsSet(STORY_SPLITS);
        charge(0xE798, 56);
        if (images & 1) {
            charge(0xE7A0, -4 + 52);
            PictureShowImage();
            charge(0xE7A6, 80);
            wr32(PictureStrip, rd32(PictureStrip) + IMAGE_SIZE);
        }
        images >>= 1;
        charge(0xE7B6, 72);
        PictureShowText(page, rd32(entry + PICTURE_TEXTS));
        charge(0xE7C2, 12);
        bool abort = rd8(AttractAbort);
        charge(0xE7C6, 12);
        if (!abort) {
            charge(0xE7C8, -4 + 20);
            charge(0x54D6, 4);
            WaitTicksAbortable(50);
        }
        charge(0xE7CC, 64);
        if (++page >= rd16(entry + PICTURE_PAGES)) {
            before = -4;
            break;
        }
    }
    charge(0xE7D8, before + 20);
    ScreenClear();
    charge(0xE7DC, 20);
    charge(0xE6B6, 20);
    PaletteSplitsClear();
    charge(0xE7E0, 16);
}

/* $5166 */
void PictureScreen(uint16_t picture)
{
    if (ORIGINAL(0x5166, D0, picture))
        return;
    charge(0x5166, 20);
    PictureLoad(picture);
    charge(0x516C, 20);
    FadeOut();
    charge(0x5170, 20);
    ScreenClear();
    charge(0x5174, 36);
    wr16(FadeDark, 0);
    PaletteRefresh();
    charge(0x517C, 20);
    PictureShow();
    charge(0x5182, 20);
    PictureFree();
    charge(0x5188, 16);
}

#define LEVELS 40

/* $508A: from the first level on, or a demo's one, until nobody plays any more. What tasks of the
   VBL look at has its own charges, here and in RunDemo. */
void PlayGame(void)
{
    int before = 0;
    if (ORIGINAL(0x508A))
        return;
    charge(0x508A, 40);
    wr16(LevelIndex, 0);
    if (rd8(DemoMode)) {
        charge(0x5094, -4 + 40);
        wr16(LevelIndex, rd16(DemoLevels + 2u * rd16(DemoIndex)));
    }
    charge(0x50A0, 48);
    wr16(0x1371A, 0); /* nothing reads it */
    wr8(GameWon, 0);
    wr8(AbortOnFire, 0xFF);
    charge(0x50AC, 20);
    WaitFireUp();
    charge(0x50B0, 24);
    if (!rd8(DemoMode)) {
        charge(0x50B6, -4 + 24);
        PictureScreen(1);
    }
    for (;;) {
        charge(0x50BC, 20);
        LevelPlay();
        charge(0x50C0, 20);
        ExtraCheck();
        charge(0x50C4, 20);
        LevelPictures();
        charge(0x50C8, 16);
        wr8(JoinBlocked, 0xFF);
        charge(0x50CC, 20);
        LevelAfter();
        charge(0x50D0, 24);
        if (rd8(DemoMode))
            break;
        charge(0x50D6, -4 + 20);
        bool active = AnyPlayerActive();
        charge(0x50DA, 12);
        if (!active)
            break;
        charge(0x50DC, -4 + 44);
        uint16_t level = (uint16_t)(rd16(LevelIndex) + 1);
        wr16(LevelIndex, level);
        if ((int16_t)level >= LEVELS) {
            before = -4;
            break;
        }
    }
    charge(0x50E8, before + 16);
    wr8(AbortOnFire, 0);
    charge(0x50EC, 16);
    wr16(SongRequest, 0);
    charge(0x50F0, 20);
    BankFreeUnused();
    charge(0x50F4, 20);
    MapPackFreeStale();
    charge(0x50F8, 20);
    FadeOut();
    charge(0x50FC, 20);
    ScreenClear();
    charge(0x5100, 36);
    wr16(FadeDark, 0);
    PaletteRefresh();
    charge(0x5108, 24);
    if (rd8(GameWon)) {
        charge(0x510E, -4 + 24);
        PictureScreen(5);
    }
    charge(0x5114, 20);
    GameOverScreen();
    charge(0x5118, 16);
}

/* $501A: both players play the next demo. What they had goes back after it. */
void RunDemo(void)
{
    if (ORIGINAL(0x501A))
        return;
    charge(0x501A, 20);
    bool active = AnyPlayerActive();
    charge(0x501E, 12);
    if (active) {
        charge(0x5080, 16);
        return;
    }
    charge(0x5020, -4 + 36);
    wr32(RandomSeed, 0);
    for (uint32_t i = 0; i < 56; i++) {
        charge(0x502A, i < 55 ? 32 : 36);
        wr32(Trails + 4 * i, 0);
    }
    charge(0x5030, 96);
    uint8_t extra1 = rd8(Player1 + P_EXTRA), extra2 = rd8(Player2 + P_EXTRA);
    uint32_t score1 = rd32(Player1 + P_SCORE), score2 = rd32(Player2 + P_SCORE);
    uint16_t level = rd16(LevelIndex);
    charge(0x5044, 16);
    wr8(DemoMode, 0xFF);
    do {
        charge(0x5048, 20);
        WaitFrame();
        charge(0x504C, 20);
        active = AnyPlayerActive();
        charge(0x5050, 12);
    } while (!active);
    charge(0x5052, -4 + 16);
    wr8(JoinBlocked, 0xFF);
    charge(0x5056, 20);
    PlayGame();
    charge(0x505A, 52);
    wr16(DemoIndex, (rd16(DemoIndex) + 1) & 3);
    wr8(JoinBlocked, 0);
    charge(0x5068, 16);
    wr8(DemoMode, 0);
    charge(0x506C, 96);
    wr16(LevelIndex, level);
    wr32(Player2 + P_SCORE, score2);
    wr32(Player1 + P_SCORE, score1);
    wr8(Player2 + P_EXTRA, extra2);
    wr8(Player1 + P_EXTRA, extra1);
    charge(0x5080, 16);
}

/* $4FAE: the title, the high scores, a picture and a demo, over and over until a player joins */
void Attract(void)
{
    if (ORIGINAL(0x4FAE))
        return;
    charge(0x4FAE, 20);
    bool active = AnyPlayerActive();
    charge(0x4FB2, 12);
    if (!active) {
        charge(0x4FB4, -4 + 24);
        BankRef(2);
        charge(0x4FBA, 20);
        BankFreeUnused();
        charge(0x4FBE, 20);
        BankLoadPending();
        charge(0x4FC2, 20);
        TitlePictureLoad();
        charge(0x4FC8, 20);
        active = AnyPlayerActive();
        charge(0x4FCC, 12);
        int before = active ? 0 : -4;
        while (!active) {
            charge(0x4FCE, before + 40);
            before = 0;
            wr16(SongRequest, 0);
            if (!rd16(DemoIndex)) {
                charge(0x4FD8, -4 + 16);
                wr16(SongRequest, 4);
            }
            charge(0x4FDE, 20);
            AttractTitle();
            charge(0x4FE4, 24);
            PictureLoad(0);
            charge(0x4FEC, 20);
            HiScoreShow();
            charge(0x4FF2, 20);
            PictureShow();
            charge(0x4FF8, 20);
            PictureFree();
            charge(0x4FFE, 36);
            wr16(SongRequest, 0);
            RunDemo();
            charge(0x5006, 20);
            active = AnyPlayerActive();
            charge(0x500A, 12);
            if (active)
                before = -4;
        }
        charge(0x500C, before + 24);
        BankUnref(2);
        charge(0x5012, 20);
        TitlePictureFree();
    }
    charge(0x5018, 16);
}

/* $4F04, MainInit's one task of the main list: the players, the tasks that are always there, the
   title, and then one game after the other */
void TaskGameFlow(void)
{
    static const uint8_t banks[] = {0x00, 0x01, 0x11, 0x12, 0x1A};
    charge(0x4F04, 20);
    TileMasksBuild();
    charge(0x4F08, 116);
    wr8(AbortOnFire, 0);
    wr8(InGame, 0);
    wr8(LevelOver, 0);
    wr8(GameQuit, 0);
    wr8(FontAlt, 0xFF);
    wr16(FramesPerPicture, 1);
    PlayersInit();
    charge(0x4F26, 44);
    SpawnTaskVbl(-0x7FFF, 0x116, 0x551E); /* TaskRender, before all others */
    charge(0x4F36, 44);
    SpawnTaskVbl(0x7FFF, 0x116, 0x5556); /* TaskCopperSwap, after them */
    charge(0x4F46, 44);
    SpawnTaskFrame(0, 0x116, 0xFD0A); /* TaskMusic */
    charge(0x4F56, 40);
    SpawnTaskMain(0, 0x116, 0xB978); /* TaskHud */
    charge(0x4F64, 20);
    TitleScreen();
    for (uint32_t i = 0; i < sizeof banks; i++) {
        charge(0x4F68 + 6 * i, 24);
        BankRef(banks[i]);
    }
    charge(0x4F86, 20);
    BankFreeUnused();
    charge(0x4F8A, 20);
    BankLoadPending();
    charge(0x4F8E, 20);
    ScreenClear();
    charge(0x4F92, 20);
    HiScoreInit();
    for (;;) {
        charge(0x4F98, 36);
        wr8(JoinBlocked, 0);
        Attract();
        charge(0x4F9E, 20);
        PlayGame();
        charge(0x4FA2, 20);
        GameOver();
        charge(0x4FA8, 20);
        Yield();
        charge(0x4FAC, 12);
    }
}
