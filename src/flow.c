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
