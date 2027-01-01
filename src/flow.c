/* Game flow, from the Amiga port's src/flow.c. */
#include <string.h>

#include "disk.h"
#include "game.h"

#define TASK_PLAYER 0xBD4Eu
#define TASK_PLAYER_RECORD 0x116 /* the player, in its block */

/* A high score. The list is a ring: the next one is at +0, and the one before at +4. */
#define HISCORE_SIZE 0x18
#define HISCORE_NAME 0x8
#define HISCORE_SCORE 0x12
#define HISCORE_LEVEL 0x16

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

/* $BE56 */
static void PlayerStreamsOff(uint32_t player)
{
    charge(0xBE56, 48);
    wr8(player + P_PLAYBACK, 0);
    wr8(player + P_RECORDING, 0);
}

/* $BE60: in a demo, the player's input comes from there. With the joystick down, it goes there. */
static void DemoStreamStart(uint32_t player)
{
    charge(0xBE60, 20);
    PlayerStreamsOff(player);
    charge(0xBE62, 24);
    if (rd8(DemoMode)) {
        charge(0xBE68, -4 + 116 + mulu_cycles(0x100, 4));
        wr32(player + P_STREAM_AT,
             rd32(player + P_STREAMS) - 2 + (uint32_t)(int16_t)(rd16(DemoIndex) * 0x100));
        wr16(player + P_STREAM_LEFT - 1, 1);
        wr8(player + P_INPUT, 0xFF);
        uint8_t joystick = (uint8_t)rd16(rd32(player + P_JOY)); /* KeyboardInt writes it */
        charge(0xBE8C, 20);
        if (joystick == 4) {
            charge(0xBE98, 32);
            wr8(player + P_RECORDING, 0xFF);
            return;
        }
        charge(0xBE92, -4 + 16);
        wr8(player + P_PLAYBACK, 0xFF);
    }
    charge(0xBE96, 16);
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

/* $DB84 */
static void HiScoreWrite(uint32_t buf)
{
    charge(0xDB84, 60);
    DiskIo(HISCORE_SECTOR, 1, DISK_MOTOR_OFF | 1, buf);
    charge(0xDB98, 20);
}

/* $DB2A: the same 16 bytes of each entry, to the disk. If that fails, the original formats the
   track and tries once more ($DB5E to $DB74), and then it goes on in any case. DiskIo never fails
   here, so that isn't translated. */
void HiScoreSave(void)
{
    if (ORIGINAL(0xDB2A))
        return;
    charge(0xDB2A, 32);
    uint32_t buf = AllocMemWait(SECTOR_SIZE);
    charge(0xDB34, 28);
    wr32(HiScoreBuf, buf);
    charge(0xDB3A, -4 + 40);
    for (uint32_t entry = HiScoreList, to = buf;; to += 16) {
        charge(0xDB54, 28);
        entry = rd32(entry);
        if (entry == HiScoreList)
            break;
        charge(0xDB46, 96);
        memcpy(ram + to, ram + entry + HISCORE_NAME, 16);
    }
    charge(0xDB5A, 20);
    HiScoreWrite(buf);
    charge(0xDB5C, 12);
    charge(0xDB76, 40);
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

/* $DE04 */
static void HiScoreLine(uint32_t rank, uint32_t entry)
{
    charge(0xDE04, 32);
    if (rank == 1) {
        charge(0xDE0C, -4 + 44);
        wr16(PrintCol, (uint16_t)(rd16(PrintCol) - 1));
        PrintString(0xDE60); /* Top */
        charge(0xDE18, 12);
    } else {
        charge(0xDE1A, 24);
        PrintNumber(rank, 2);
    }
    charge(0xDE20, 20);
    PrintSpace();
    charge(0xDE24, 20);
    PrintSpace();
    charge(0xDE28, 52);
    PrintNumber(rd32(entry + HISCORE_SCORE), 6);
    charge(0xDE34, 20);
    PrintSpace();
    charge(0xDE38, 20);
    PrintSpace();
    charge(0xDE3C, 40);
    PrintString(entry + HISCORE_NAME);
    charge(0xDE46, 20);
    PrintSpace();
    charge(0xDE4A, 20);
    PrintSpace();
    charge(0xDE4E, 56);
    PrintNumber((uint16_t)(rd16(entry + HISCORE_LEVEL) + 1), 2);
    charge(0xDE5E, 16);
}

/* $DD9A */
static void HiScoreText(void)
{
    charge(0xDD9A, 68);
    wr16(PrintDelay, 0);
    wr32(PrintColours, 0xE156);
    PrintString(0xDDE6);
    charge(0xDDAE, 52);
    wr32(PrintColours, 0xE176);
    uint32_t rank = 1;
    for (uint32_t entry = HiScoreList;; rank++) {
        charge(0xDDDE, 28);
        entry = rd32(entry);
        if (entry == HiScoreList)
            break;
        charge(0xDDC0, 68);
        wr16(PrintCol, 4);
        HiScoreLine(rank, entry);
        charge(0xDDCC, 84);
        wr32(PrintColours, 0xE196);
        wr16(PrintRow, (uint16_t)(rd16(PrintRow) + 2));
    }
    charge(0xDDE4, 16);
}

/* $DD46: the table comes in from the top, a row in each frame, unless it's cut short. Then all of
   it is there at once, but not if the attract mode goes on. */
void TaskHiScoreReveal(void)
{
    charge(0xDD46, 32);
    uint32_t row = rd32(Screen) + 200 * 160;
    charge(0xDD50, 16);
    wr8(AttractAbort, 0); /* a VBL can set it: a charge of its own */
    charge(0xDD54, 20);
    int before = 4;
    for (int left = 200;; left--) {
        charge(0xDD72, 24);
        row -= 160;
        if (!left)
            break;
        charge(0xDD5A, 20);
        bool cut = AttractAbortCheck();
        charge(0xDD5E, 12);
        if (cut) {
            before = 0;
            break;
        }
        charge(0xDD60, -4 + 48);
        ScrollDownFrom(1, row);
        charge(0xDD6A, 20);
        WaitFrame();
        charge(0xDD6E, 28);
    }
    charge(0xDD7A, before + 24);
    bool entry = rd8(EntryRunning), all = entry;
    if (!entry) {
        charge(0xDD80, -4 + 12);
        all = !rd8(AttractAbort);
        charge(0xDD84, 12);
    }
    if (all) {
        charge(0xDD86, (entry ? 0 : -4) + 20);
        PlayAreaRestore();
        charge(0xDD8A, 20);
        WaitFrame();
        charge(0xDD8E, 20);
        PlayAreaRestore();
    }
    charge(0xDD92, 28);
    wr8(TableShown, 0xFF);
    TaskExit();
}

/* $DD1C: from Screen, where it's written first */
void HiScoreTable(void)
{
    if (ORIGINAL(0xDD1C))
        return;
    charge(0xDD1C, 20);
    TextToScreen();
    charge(0xDD20, 20);
    HiScoreText();
    charge(0xDD24, 20);
    TextToLists();
    charge(0xDD28, 56);
    wr8(TableShown, 0);
    SpawnTaskVblRetry(0, 0x116, 0xDD46); /* TaskHiScoreReveal */
    bool shown;
    do {
        charge(0xDD3A, 20);
        Yield();
        charge(0xDD3E, 12);
        shown = rd8(TableShown);
        charge(0xDD42, 12);
    } while (!shown);
    charge(0xDD44, -4 + 16);
}

/* $DAD8: the table, and three that walk around it, unless somebody plays */
void HiScoreShow(void)
{
    if (ORIGINAL(0xDAD8))
        return;
    charge(0xDAD8, 20);
    bool active = AnyPlayerActive();
    charge(0xDADC, 12);
    if (!active) {
        charge(0xDADE, -4 + 20);
        ScreenClear();
        charge(0xDAE2, 20);
        WaitFrame();
        charge(0xDAE6, 20);
        WaitFrame();
        charge(0xDAEA, 28);
        PaletteSet(0x55B6);
        charge(0xDAF2, 20);
        ScreenFill();
        charge(0xDAF6, 20);
        HiScoreTable();
        charge(0xDAFA, 12);
        bool cut = rd8(AttractAbort);
        charge(0xDAFE, 12);
        if (!cut) {
            charge(0xDB00, -4 + 28);
            ObjectSpawn(0xE060); /* TaskWalker0 */
            charge(0xDB08, 28);
            ObjectSpawn(0xE08A); /* TaskWalker1 */
            charge(0xDB10, 28);
            ObjectSpawn(0xE032); /* TaskWalker2 */
            charge(0xDB18, 28);
            WaitTicksAbortable(650);
            charge(0xDB20, 16);
            wr16(ObjectEpoch, (uint16_t)(rd16(ObjectEpoch) + 1));
            charge(0xDB24, 20);
            WaitFrame();
        }
    }
    charge(0xDB28, 16);
}

/* --- The names --- */

/* The letters that a name can have. The first one takes the last letter back, and the one at
   LETTER_END ends the name. Both are a space in it. */
#define NAME_LETTERS 0xDF34u
#define LETTER_END 0x3A
#define NAME_LENGTH 8

/* How many ticks a direction is held until it counts again, and then every so many */
#define REPEAT_FIRST 25
#define REPEAT_NEXT 5

/* What the original has in registers while a player types */
typedef struct {
    uint32_t player, entry, joy;
    uint16_t at;     /* which letter of the name */
    int16_t letter;  /* and what's there, in NAME_LETTERS */
    uint16_t repeat; /* ticks until a direction that's held counts again */
    uint16_t again;  /* its bit, once it does */
} typing;

/* $DCD4: its place is before the first one that hasn't more. */
static void HiScoreSort(uint32_t entry)
{
    uint32_t next = rd32(entry), prev = rd32(entry + 4), at = HiScoreList;
    charge(0xDCD4, 152);
    wr32(prev, next);
    wr32(next + 4, prev);
    for (;;) {
        charge(0xDCFE, 28);
        at = rd32(at);
        if (at == HiScoreList)
            break;
        charge(0xDCF6, 28);
        if (rd32(entry + HISCORE_SCORE) >= rd32(at + HISCORE_SCORE))
            break;
        charge(0xDCFC, 4);
    }
    charge(0xDD04, 124);
    prev = rd32(at + 4);
    wr32(entry + 4, prev);
    wr32(at + 4, entry);
    wr32(entry, at);
    wr32(prev, entry);
}

/* $DC84: a player with as much as the last entry or more gets that one, without a name yet. */
static void HiScoreEnter(uint32_t player)
{
    charge(0xDC84, 44);
    wr32(player + P_ENTRY, 0);
    charge(0xDCBA, 68);
    uint32_t entry = rd32(HiScoreList + 4), score = rd32(player + P_HISCORE);
    bool in = score >= rd32(entry + HISCORE_SCORE);
    charge(in ? 0xDCCC : 0xDCD0, in ? 24 : 20);
    charge(0xDC8A, 12);
    if (in) {
        charge(0xDC8C, -4 + 148);
        wr32(player + P_ENTRY, entry);
        memset(ram + entry + HISCORE_NAME, ' ', NAME_LENGTH);
        wr32(entry + HISCORE_SCORE, score);
        wr16(entry + HISCORE_LEVEL, rd16(LevelIndex));
        HiScoreSort(entry);
        charge(0xDCB2, 36);
        wr32(player + P_HISCORE, 0);
    }
    charge(0xDCB8, 16);
}

/* $DC64 */
static void HiScoreRank(uint32_t player)
{
    uint16_t rank = 0;
    charge(0xDC64, 28);
    for (uint32_t entry = HiScoreList;; rank++) {
        charge(0xDC76, 28);
        entry = rd32(entry);
        if (entry == HiScoreList) {
            charge(0xDC7C, 4);
            rank = 0xFFFF;
            break;
        }
        charge(0xDC6E, 28);
        if (entry == rd32(player + P_ENTRY))
            break;
        charge(0xDC74, 4);
    }
    charge(0xDC7E, 28);
    wr16(player + P_RANK, rank);
}

/* $DF70: the next letter goes where this one is in the table. */
static void EntryCursor(const typing *t)
{
    charge(0xDF70, 68);
    wr16(PrintCol, (uint16_t)(t->at + 16));
    wr16(PrintRow, (uint16_t)(2 * rd16(t->player + P_RANK) + 7));
}

/* $DEFA: the letter, in the table and in the name. Past the last one comes the first, and the other
   way around. */
static void EntryShow(typing *t)
{
    charge(0xDEFA, 16);
    if (t->letter < 0) {
        charge(0xDEFE, -4 + 4);
        t->letter = LETTER_END;
    }
    charge(0xDF00, 20);
    if (t->letter > LETTER_END) {
        charge(0xDF06, -4 + 4);
        t->letter = 0;
    }
    charge(0xDF08, 100);
    EntryCursor(t);
    uint8_t letter = rd8(NAME_LETTERS + (uint32_t)t->letter), in_name = letter;
    bool end = t->letter == LETTER_END;
    charge(0xDF0E, 20);
    if (!end)
        charge(0xDF14, -4 + 16);
    if (end || !t->letter) {
        charge(0xDF18, (end ? 0 : -4) + 28);
        in_name = ' ';
    } else {
        charge(0xDF20, 24);
    }
    wr8(t->entry + HISCORE_NAME + t->at, in_name);
    charge(0xDF26, 36);
    PrintChar(letter);
    charge(0xDF2E, 100);
}

/* $DFDE */
static void EntryYield(void)
{
    charge(0xDFDE, 100);
    Yield();
    charge(0xDFE6, 100);
}

/* $DFCC: until fire is up. It only looks every fourth time. */
static void EntryFireRelease(const typing *t)
{
    uint16_t in;
    do {
        for (uint32_t at = 0xDFCC; at < 0xDFD4; at += 2) {
            charge(at, 20);
            EntryYield();
        }
        charge(0xDFD4, 8); /* an interrupt writes that: the end of a charge */
        in = rd16(t->joy);
        charge(0xDFD6, 20);
    } while (in & 0x80);
    charge(0xDFDC, 16);
}

/* $DF86: until up, down or fire, or until AttractAbort is set. True if it's fire. */
static bool EntryWait(typing *t, uint16_t *in)
{
    for (;;) {
        charge(0xDF86, 8); /* interrupts write this and AttractAbort: ends of charges */
        *in = rd16(t->joy) | t->again;
        t->again = 0;
        charge(0xDF88, 20);
        bool over = rd8(AttractAbort);
        charge(0xDF90, 12);
        if (!over) {
            charge(0xDF92, -4 + 20);
            over = *in & 1;
        }
        if (!over) {
            charge(0xDF98, 20);
            over = *in & 4;
        }
        if (over)
            break;
        charge(0xDF9E, 20);
        if (*in & 0x80) {
            charge(0xDFAA, 4);
            charge(0xDFAC, 16);
            return true;
        }
        charge(0xDFA4, 20);
        EntryYield();
        charge(0xDFA8, 12);
    }
    charge(0xDFAC, 16);
    return false;
}

/* $DFAE and $DFB2: until up or down is let go, or counts again */
static void EntryRepeat(typing *t, bool up)
{
    uint16_t bit = up ? 1 : 4, in;
    charge(up ? 0xDFAE : 0xDFB2, up ? 16 : 4);
    do {
        charge(0xDFB4, 16);
        if (!--t->repeat) {
            charge(0xDFC6, 12);
            t->again |= bit;
            t->repeat = REPEAT_NEXT;
            charge(0xDFCA, 16);
            return;
        }
        charge(0xDFB8, -4 + 20);
        EntryYield();
        charge(0xDFBC, 8); /* as in EntryFireRelease */
        in = rd16(t->joy);
        charge(0xDFBE, 16);
    } while (in & bit);
    charge(0xDFC2, 16);
    t->repeat = REPEAT_FIRST;
    charge(0xDFCA, 16);
}

/* $DEA2: one letter. Up and down change it, and fire takes it. AttractAbort takes the last one
   back. It returns how far it goes on: 1 or -1. */
static int16_t EntryChar(typing *t)
{
    uint16_t in;
    charge(0xDEA2, 36);
    EntryShow(t);
    charge(0xDEA8, 20);
    EntryFireRelease(t);
    charge(0xDEAC, 8);
    t->repeat = REPEAT_FIRST;
    t->again = 0;
    for (;;) {
        charge(0xDEB0, 20);
        bool fire = EntryWait(t, &in);
        charge(0xDEB4, 12);
        if (fire)
            break;
        charge(0xDEB6, -4 + 12);
        bool abort = rd8(AttractAbort); /* an interrupt writes that: the end of a charge */
        charge(0xDEBA, 12);
        if (abort) {
            charge(0xDED6, 4);
            t->letter = 0;
            break;
        }
        charge(0xDEBC, -4 + 20);
        bool up = in & 1;
        charge(up ? 0xDEC2 : 0xDECC, 24);
        t->letter += up ? 1 : -1;
        EntryShow(t);
        charge(up ? 0xDEC6 : 0xDED0, 20);
        EntryRepeat(t, up);
        charge(up ? 0xDECA : 0xDED4, 12);
    }
    charge(0xDED8, 100);
    EntryCursor(t);
    charge(0xDEE0, 120);
    PrintChar(rd8(t->entry + HISCORE_NAME + t->at));
    charge(0xDEEC, 104);
    if (!t->letter)
        charge(0xDEF6, -4 + 4);
    charge(0xDEF8, 16);
    return t->letter ? 1 : -1;
}

/* $DE6E: a player's name, if there's an entry for it */
static void name_entry(uint32_t player)
{
    charge(0xDE6E, 16);
    wr8(AttractAbort, 0); /* a VBL can set it: a charge of its own */
    charge(0xDE72, 24);
    int before = 0;
    if (!(rd16(player + P_RANK) & 0x8000)) {
        typing t = {player, rd32(player + P_ENTRY), rd32(player + P_JOY), 0, 1, 0, 0};
        charge(0xDE78, -4 + 24);
        for (;;) {
            charge(0xDE80, 20);
            int16_t step = EntryChar(&t);
            charge(0xDE82, 16);
            t.at = (uint16_t)(t.at + step);
            if (t.at & 0x8000) {
                charge(0xDE86, -4 + 4);
                t.at = 0;
            }
            charge(0xDE88, 20);
            if (t.letter == LETTER_END)
                break;
            charge(0xDE8E, -4 + 12);
            bool abort = rd8(AttractAbort);
            charge(0xDE92, 12);
            if (abort)
                break;
            charge(0xDE94, -4 + 20);
            if (t.at >= NAME_LENGTH) {
                before = -4;
                break;
            }
        }
    }
    charge(0xDE9A, before + 28);
    wr8(EntryRunning, (uint8_t)(rd8(EntryRunning) - 1));
    TaskExit();
}

/* $DE64 and $DE6A */
void TaskNameEntry1(void)
{
    charge(0xDE64, 20);
    name_entry(Player1);
}
void TaskNameEntry2(void)
{
    charge(0xDE6A, 8);
    name_entry(Player2);
}

/* $DBEE: if a player gets into the table, it's shown, and they type their names, both at once if
   it's two. Then it's saved. */
void GameOver(void)
{
    if (ORIGINAL(0xDBEE))
        return;
    charge(0xDBEE, 28);
    HiScoreEnter(Player1);
    charge(0xDBF6, 28);
    HiScoreEnter(Player2);
    charge(0xDBFE, 28);
    HiScoreRank(Player1);
    charge(0xDC04, 28);
    HiScoreRank(Player2);
    charge(0xDC0A, 36);
    if (!(rd16(Player1 + P_RANK) & rd16(Player2 + P_RANK) & 0x8000)) {
        bool running;
        charge(0xDC14, -4 + 28);
        PaletteSet(0x55B6);
        charge(0xDC1C, 20);
        ScreenFill();
        charge(0xDC20, 32);
        wr8(EntryRunning, 2);
        wr16(SongRequest, 6); /* a VBL reads that: the end of a charge */
        charge(0xDC2C, 20);
        HiScoreTable();
        charge(0xDC30, 40);
        SpawnTaskVblRetry(0, 0x116, 0xDE64); /* TaskNameEntry1 */
        charge(0xDC3E, 40);
        SpawnTaskVblRetry(0, 0x116, 0xDE6A); /* TaskNameEntry2 */
        do {
            charge(0xDC4C, 20);
            Yield();
            charge(0xDC50, 12);
            running = rd8(EntryRunning);
            charge(0xDC54, 12);
        } while (running);
        charge(0xDC56, -4 + 16);
        wr16(SongRequest, 0);
        charge(0xDC5A, 20);
        HiScoreSave();
        charge(0xDC5E, 20);
        WaitFireUp();
    }
    charge(0xDC62, 16);
}

/* A walker's, past an object's */
#define WALK_DX 0x16C     /* 16.16 */
#define WALK_TARGET 0x170 /* where it stops at the top */
#define WALK_DELAY 0x172  /* until it goes there */

typedef struct {
    int16_t x, target, y;
    int32_t dx;
    uint16_t delay;
    uint8_t bank;
} walk;

static void walk_set(const walk *w)
{
    uint32_t object = CurrentTask;
    wr16(object + OBJ_X, (uint16_t)w->x);
    wr16(object + WALK_TARGET, (uint16_t)w->target);
    wr16(object + OBJ_Y, (uint16_t)w->y);
    wr32(object + WALK_DX, (uint32_t)w->dx);
    wr16(object + WALK_DELAY, w->delay);
    wr8(object + OBJ_FRAME, w->bank);
}

static bool walk_step(uint32_t at, int before)
{
    uint32_t object = CurrentTask;
    charge(at, before + 60);
    wr32(object + OBJ_X, rd32(object + OBJ_X) + rd32(object + WALK_DX));
    bool expired = ObjectStep();
    charge(at + 12, 12);
    return expired;
}

/* $E0B6: once across the screen, then again at its top until where it stops. If Space was the last
   key, the third one drops something there. */
static void Walk(void)
{
    uint32_t object = CurrentTask;
    int before = 0;
    int16_t x;
    charge(0xE0B6, 32);
    ObjectAnim(0xE146, 6);
    charge(0xE0C0, 16);
    uint16_t start = rd16(object + OBJ_X);
    for (;;) {
        if (walk_step(0xE0C4, 0))
            break;
        charge(0xE0D2, -4 + 32);
        x = (int16_t)rd16(object + OBJ_X);
        if (x < -16)
            break;
        charge(0xE0DC, -4 + 20);
        if (x >= 0x150) {
            before = -4;
            break;
        }
    }
    charge(0xE0E2, before + 56);
    wr16(object + OBJ_X, start);
    wr16(object + OBJ_Y, 0x24);
    uint16_t delay = rd16(object + WALK_DELAY);
    if (delay) {
        charge(0xE0F2, -4 + 20);
        YieldN(delay);
    }
    for (;;) {
        charge(0xE0F6, 36);
        x = (int16_t)(rd16(object + OBJ_X) - rd16(object + WALK_TARGET));
        if (x < 0) {
            charge(0xE100, -4 + 4);
            x = (int16_t)-x;
        }
        charge(0xE102, 16);
        before = 0;
        if (x <= 1)
            break;
        before = -4;
        if (walk_step(0xE106, -4))
            break;
    }
    charge(0xE114, before + 28);
    if (rd8(object + OBJ_FRAME) == 2) {
        charge(0xE11C, -4 + 16);
        uint16_t key = rd16(LastKeyCode);
        charge(0xE122, 12);
        if (key == 0x39) {
            charge(0xE124, -4 + 28);
            charge(0x5E4A, 4);
            ObjectAlloc(0, 0xDFEC); /* TaskWalkDrop */
            charge(0xE12C, 20);
            ObjectStep();
            charge(0xE130, 20);
            ObjectExpire();
        }
    }
    charge(0xE134, 32);
    ObjectAnim(0xE14B, 10);
    charge(0xE13E, 20);
    ObjectStepUntil();
    charge(0xE142, 12);
    ObjectExit();
}

#define DROP_DY WALK_DX /* its own: 16.16 */

/* $DFEC: what it drops falls to the floor, and stays there. */
void TaskWalkDrop(void)
{
    uint32_t object = CurrentTask;
    int before = 0;
    charge(0xDFEC, 56);
    wr16(object + OBJ_FRAME, 0x201);
    wr32(object + DROP_DY, 0);
    for (;;) {
        charge(0xDFFC, 100);
        uint32_t dy = rd32(object + DROP_DY) + 0x4000;
        wr32(object + DROP_DY, dy);
        wr32(object + OBJ_Y, rd32(object + OBJ_Y) + dy);
        if (obj_y() >= 200)
            break;
        charge(0xE014, -4 + 20);
        bool expired = ObjectStep();
        charge(0xE018, 12);
        if (expired) {
            before = -4;
            break;
        }
    }
    charge(0xE01A, before + 36);
    wr16(object + OBJ_Y, 200);
    ObjectAnimStop();
    charge(0xE024, 36);
    wr8(object + OBJ_FRAME + 1, 12);
    ObjectStepUntil();
    charge(0xE02E, 12);
    ObjectExit();
}

/* $E060, $E08A, $E032 */
void TaskWalker0(void)
{
    charge(0xE060, 136);
    walk_set(&(walk){-16, 0x80, 0x58, 0x10000, 0, 0});
    wr8(CurrentTask + OBJ_FLAGS, rd8(CurrentTask + OBJ_FLAGS) | 1);
    Walk();
}
void TaskWalker1(void)
{
    charge(0xE08A, 24);
    YieldN(20);
    charge(0xE090, 104);
    walk_set(&(walk){0x150, 0xC0, 0x88, -0x10000, 30, 1});
    Walk();
}
void TaskWalker2(void)
{
    charge(0xE032, 28);
    YieldN(150);
    charge(0xE03A, 116);
    walk_set(&(walk){0x14C, 0xA0, 0x88, -0x18000, 0, 2});
    Walk();
}

/* $E522 and $E4A0: a pack goes into a block of its own. Its size goes to size, and the block after
   that. */
static uint32_t picture_read(uint32_t at, uint16_t pack, uint32_t size)
{
    charge(at, 24);
    pack_place place = PackLookup(pack);
    charge(at + 0x6, 84);
    wr32(size, place.size + PACK_SPACE);
    uint32_t block = AllocMemWait(place.size + PACK_SPACE);
    charge(at + 0x18, 76);
    wr32(size + 4, block);
    DiskReadRetry(place.sector, place.count, 0, block);
    return block;
}

/* $E522 */
void TitlePictureLoad(void)
{
    if (ORIGINAL(0xE522))
        return;
    uint32_t block = picture_read(0xE522, 0x25, TitlePictureSize);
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

/* $52CA: the two banks that a level's record has */
void LevelBanksRef(uint32_t record)
{
    if (ORIGINAL(0x52CA, A0, record))
        return;
    charge(0x52CA, 60);
    BankRef(rd8(record + 0x10));
    charge(0x52DC, 20);
    BankRef(rd8(record + 0x11));
}

/* $52E2 */
void LevelBanksUnref(void)
{
    if (ORIGINAL(0x52E2))
        return;
    uint32_t record = rd32(LevelRecord);
    charge(0x52E2, 76);
    BankUnref(rd8(record + 0x10));
    charge(0x52F8, 20);
    BankUnref(rd8(record + 0x11));
}

static void epoch_ends(uint32_t at, uint32_t epoch)
{
    charge(at, 16);
    wr16(epoch, (uint16_t)(rd16(epoch) + 1));
}

/* $5488: which one of the songs the level has, by tens of levels */
static void LevelSong(void)
{
    charge(0x5488, 200);
    wr16(SongLevel, rd16(0x549A + 2u * (rd16(LevelIndex) / 10)));
}

/* A row of calls, from at */
static void call_each(uint32_t at, void (*const *routines)(void), uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        charge(at + 4 * i, 20);
        routines[i]();
    }
}
static void level_load(uint32_t at)
{
    static void (*const load[])(void) = {BankFreeUnused, MapPackFreeStale, BankLoadPending,
                                         MapPackLoadPending, DiskMotorOff};
    call_each(at, load, 5);
}
static void level_set_up(uint32_t at)
{
    static void (*const set_up[])(void) = {MapDraw,        LevelFloors, LevelFlowers, LevelLadders,
                                           LevelCellPairs, LevelLifts,  LevelBobbers, EnemiesSpawn};
    call_each(at, set_up, 8);
}

/* $52FE: a level, from its load until it's over or nobody plays any more. What tasks of the VBL
   look at has its own charges. */
void LevelPlay(void)
{
    static const uint8_t banks[] = {0x14, 0xF, 0x15, 0x13, 0x10}; /* that every level has */
    uint16_t first;
    if (ORIGINAL(0x52FE))
        return;
    charge(0x52FE, 20);
    bool active = AnyPlayerActive();
    charge(0x5302, 12);
    if (!active) {
        charge(0x5486, 16);
        return;
    }
    charge(0x5306, 20);
    LoadingScreen();
    charge(0x530A, 20);
    uint32_t record = LevelRecordSet();
    charge(0x530E, 20);
    LevelBanksRef(record);
    charge(0x5310, 32);
    uint16_t pack = LevelMapPack(rd16(LevelIndex), &first);
    charge(0x5318, 32);
    wr16(MapFirstLevel, first);
    MapPackRequest(pack);
    for (uint32_t i = 0; i < sizeof banks; i++) {
        charge(0x5320 + 6 * i, 24);
        BankRef(banks[i]);
    }
    level_load(0x533E);
    charge(0x5354, 24);
    BankMirror(0x14);
    charge(0x535A, 24);
    BankMirror(0xF);
    uint16_t map = (uint16_t)(rd16(LevelIndex) - rd16(MapFirstLevel));
    charge(0x5360, 80 + mulu_cycles(MAP_SIZE, 4));
    wr32(LevelMap, rd32(MapMaps) + map * MAP_SIZE);
    wr16(LevelCount, (uint16_t)(rd16(LevelCount) + 1));
    charge(0x537A, 20);
    WaitFrame();
    charge(0x537E, 20);
    WaitFrame();
    charge(0x5382, 16);
    wr8(LevelOver, 0);
    charge(0x5386, 16);
    wr8(GameQuit, 0);
    level_set_up(0x538A);
    charge(0x53AA, 16);
    wr16(HurryOn, 0); /* and HurryPaused */
    charge(0x53AE, 64);
    wr32(Shot, 0);
    SpawnTaskVbl(0, 0x116, 0xA552); /* TaskLevelEnd */
    charge(0x53C0, 40);
    SpawnTaskVbl(0, 0x116, 0xA50C); /* TaskHurry */
    charge(0x53CE, 24);
    if (rd8(ScreenCleared)) {
        charge(0x53D4, -4 + 20);
        FadeOut();
        charge(0x53D8, 36);
        PaletteSet(rd32(MapPalette));
        charge(0x53E0, 20);
        HudPanelDraw();
        charge(0x53E6, 20);
        QueueClearBoth();
        charge(0x53EA, 20);
        FadeIn();
        charge(0x53EE, 12);
    } else { /* the last level is still there */
        charge(0x53F0, 36);
        PaletteSet(rd32(MapPalette));
        charge(0x53F8, 28);
        if (rd16(LevelIndex) >= 2) {
            charge(0x5400, -4 + 20);
            LevelSlideIn();
            charge(0x5404, 12);
        } else {
            charge(0x5406, 20);
            LevelSlideIn();
        }
    }
    charge(0x540A, 16);
    wr16(0x1366E, 0); /* meaning unknown */
    charge(0x540E, 16);
    wr8(InGame, 0xFF);
    charge(0x5412, 16);
    wr8(RenderInGame, 0xFF);
    charge(0x5416, 24);
    if (!rd8(DemoMode)) {
        charge(0x541C, -4 + 20);
        LevelSong();
        charge(0x5420, 20);
        wr16(SongRequest, rd16(SongLevel));
    }
    int before = 0;
    for (bool over = false; !over;) {
        charge(0x5426, 20);
        Yield();
        charge(0x542A, 20);
        active = AnyPlayerActive();
        charge(0x542E, 12);
        if (!active)
            break;
        charge(0x5430, -4 + 12);
        over = rd8(LevelOver);
        charge(0x5434, 12);
        before = over ? -4 : 0;
    }
    charge(0x5436, before + 24);
    WaitTicks(30);
    charge(0x543C, 16);
    wr8(InGame, 0);
    epoch_ends(0x5440, ObjectEpoch);
    epoch_ends(0x5444, ShotEpoch);
    epoch_ends(0x5448, EnemyEpoch);
    charge(0x544C, 16);
    wr8(RenderInGame, 0);
    charge(0x5450, 20);
    BlitQueueWait();
    epoch_ends(0x5454, PlayerEpoch);
    charge(0x5458, 32);
    MapPackUnref();
    charge(0x5460, 20);
    LevelBanksUnref();
    for (uint32_t i = 0; i < sizeof banks; i++) {
        charge(0x5464 + 6 * i, 24);
        BankUnref(banks[i]);
    }
    charge(0x5482, 16);
    wr8(ScreenCleared, 0);
    charge(0x5486, 16);
}

/* The fields of what circles in ExtraBonus, past an object's */
#define C_ANGLE 0x16C
#define C_RADIUS 0x16E
#define C_SPIN 0x170 /* how fast it goes around, 16 for a step in each tick */
/* and what it circles around */
#define MIDDLE_X 0xA2
#define MIDDLE_Y 0x52

/* $E434: a tick at an angle, so many pixels from the middle. True once it's over. */
static bool ExtraOrbit(uint16_t angle, uint16_t radius)
{
    uint32_t object = CurrentTask;
    charge(0xE434, 40);
    circle_point at = CirclePoint(angle, (uint16_t)(radius << 8));
    charge(0xE43A, 76);
    wr32(object + OBJ_X, at.x + (MIDDLE_X << 16) + 0x8000);
    wr32(object + OBJ_Y, at.y + (MIDDLE_Y << 16) + 0x8000);
    return ObjectStep();
}

/* $E3A0: a letter stands at its place in the word, and after some ticks it circles out from there,
   faster and faster, until ExtraOut has it circle into the middle. */
static void extra_letter(int16_t dx, uint16_t wait, uint8_t frame)
{
    uint32_t object = CurrentTask;
    charge(0xE3A0, 152);
    wr16(object + C_ANGLE, 0x80);
    wr16(object + C_RADIUS, (uint16_t)-dx);
    wr16(object + C_SPIN, 0);
    wr16(object + OBJ_X, (uint16_t)(dx + MIDDLE_X));
    wr16(object + OBJ_Y, MIDDLE_Y);
    wr8(object + OBJ_FRAME + 1, frame);
    wr8(object + OBJ_FRAME, 0x10);
    ObjectSteps((uint16_t)(50 + wait));
    bool expired;
    do {
        int16_t spin = (int16_t)(rd16(object + C_SPIN) + 1);
        charge(0xE3D2, 36);
        if (spin >= 0x40) {
            charge(0xE3DE, -4 + 4);
            spin = 0x40;
        }
        uint16_t angle = (uint16_t)(rd16(object + C_ANGLE) - (spin >> 4));
        int16_t radius = (int16_t)(rd16(object + C_RADIUS) + 1);
        charge(0xE3E0, 92);
        wr16(object + C_SPIN, (uint16_t)spin);
        wr16(object + C_ANGLE, angle);
        if (radius > 100) {
            charge(0xE3FC, -4 + 4);
            radius = 100;
        }
        charge(0xE3FE, 32);
        wr16(object + C_RADIUS, (uint16_t)radius);
        expired = ExtraOrbit(angle, (uint16_t)radius);
        charge(0xE404, 12);
        if (expired)
            break;
        charge(0xE406, -4 + 24);
    } while (!rd8(ExtraOut));
    int before = expired ? 0 : -4;
    while (!expired) {
        int16_t spin = (int16_t)(rd16(object + C_SPIN) + 4);
        uint16_t angle = (uint16_t)(rd16(object + C_ANGLE) - (spin >> 4));
        uint16_t radius = (uint16_t)(rd16(object + C_RADIUS) - 1);
        charge(0xE40C, before + 112);
        before = 0;
        wr16(object + C_SPIN, (uint16_t)spin);
        wr16(object + C_ANGLE, angle);
        wr16(object + C_RADIUS, radius);
        if (!radius)
            break;
        charge(0xE42C, -4 + 20);
        expired = ExtraOrbit(angle, radius);
        charge(0xE42E, 12);
        before = expired ? -4 : 0;
    }
    charge(0xE430, before + 12);
    ObjectExit();
}

/* $E370 to $E398 */
void ExtraLetterE(void)
{
    charge(0xE370, 28);
    extra_letter(-36, 40, 0);
}
void ExtraLetterX(void)
{
    charge(0xE37A, 28);
    extra_letter(-18, 30, 1);
}
void ExtraLetterT(void)
{
    charge(0xE384, 28);
    extra_letter(0, 20, 2);
}
void ExtraLetterR(void)
{
    charge(0xE38E, 28);
    extra_letter(18, 10, 3);
}
void ExtraLetterA(void)
{
    charge(0xE398, 16);
    extra_letter(36, 0, 4);
}

/* $E452: the badge goes around in a small circle. The original never sets its first angle, so it's
   what an earlier object has left in the block (ADR 0006). */
void ExtraBadge(void)
{
    uint32_t object = CurrentTask;
    bool expired;
    charge(0xE452, 64);
    wr8(object + OBJ_FRAME, 0x10);
    wr8(object + OBJ_FRAME + 1, 5);
    wr16(object + OBJ_X, MIDDLE_X);
    wr16(object + OBJ_Y, MIDDLE_Y);
    do {
        uint16_t angle = (uint16_t)(rd16(object + C_ANGLE) - 2);
        charge(0xE46A, 52);
        wr16(object + C_ANGLE, angle);
        expired = ExtraOrbit(angle, 5);
        charge(0xE478, 12);
    } while (!expired);
    charge(0xE47A, -4 + 12);
    ObjectExit();
}

/* $E1DC */
static void flash_frame(void)
{
    charge(0xE1DC, 36);
    PaletteSet(rd32(PaletteCurrent));
    charge(0xE1E4, 12);
    WaitFrame();
}

/* $E1B6: the picture flashes white three times, and comes back from it. */
void TaskExtraFlash(void)
{
    int16_t tint;
    for (uint32_t at = 0xE1B6; at < 0xE1BC; at += 2) {
        charge(at, 20);
        charge(0xE1D0, 36);
        wr16(FadeTint, 0);
        flash_frame();
        charge(0xE1D6, 16);
        wr16(FadeTint, 0x100);
        flash_frame();
    }
    do {
        charge(0xE1BC, 20);
        flash_frame();
        charge(0xE1BE, 32);
        tint = (int16_t)(rd16(FadeTint) - 6);
        wr16(FadeTint, (uint16_t)tint);
    } while (tint >= 0);
    charge(0xE1C6, -4 + 36);
    wr16(FadeTint, 0);
    flash_frame();
    charge(0xE1CC, 12);
    TaskExit();
}

/* $E34C: one more letter, and the HUD has one less. */
static void ExtraLetterIn(uint32_t letter)
{
    charge(0xE34C, 32);
    ObjectSpawn(letter);
    charge(0xE352, 96);
    wr16(TextCol, 0);
    uint32_t player = rd32(ExtraPlayer);
    wr8(player + P_EXTRA, (uint8_t)(rd8(player + P_EXTRA) << 1 & 0x1F));
    WaitTicks(20);
}

/* $E4A0 */
static void ExtraPictureLoad(void)
{
    uint32_t block = picture_read(0xE4A0, 0x2C, ExtraPictureSize);
    charge(0xE4C6, 36);
    Unpack(block);
    charge(0xE4CE, 16);
}

/* $E4D0 */
static void ExtraPictureShow(void)
{
    charge(0xE4D0, 28);
    PaletteSet(0xE4F4);
    charge(0xE4D8, 20);
    ScreenFill();
    charge(0xE4DC, 64);
    PictureBlit(0x10, 256, 200, 0x1C00, rd32(ExtraPicture), false);
}

/* $E514 */
static void ExtraPictureFree(void)
{
    charge(0xE514, 52);
    FreeMem(rd32(ExtraPicture), rd32(ExtraPictureSize));
    charge(0xE520, 16);
}

#define EXTRA_COLOURS 0xE32Cu
#define EXTRA_TEXT 0xED32u
#define EXTRA_TEXT_POINTS 0xED92u

/* $E1E8: the scene for all five letters. They come in one by one, circle, and go. Then there's a
   picture with a badge, 10,000 points and a life. What tasks of the VBL look at has its own
   charges. */
void ExtraBonus(uint32_t player)
{
    static const uint32_t letters[] = {0xE370, 0xE37A, 0xE384, 0xE38E, 0xE398};
    static void (*const calls[])(void) = {BankFreeUnused, MapPackFreeStale, BankLoadPending,
                                          FadeOut,        ScreenClear,      BlitQueueWait};
    if (ORIGINAL(0xE1E8, A4, player))
        return;
    charge(0xE1E8, 104);
    wr32(ExtraPlayer, player);
    wr8(player + P_EXTRA, 0x1F);
    wr8(ExtraOut, 0);
    wr8(0x136E7, 0); /* nothing reads these two */
    wr8(0x136E8, 0);
    BankRef(0x10);
    call_each(0xE204, calls, 6);
    charge(0xE21C, 36);
    wr16(FadeDark, 0);
    PaletteRefresh();
    charge(0xE224, 28);
    PaletteSet(0x55B6);
    for (uint32_t i = 0; i < 5; i++) {
        charge(0xE22C + 8 * i, 28);
        ExtraLetterIn(letters[i]);
    }
    charge(0xE254, 20);
    ExtraPictureLoad();
    charge(0xE258, 28);
    WaitTicksAbortable(150);
    charge(0xE260, 16);
    wr8(ExtraOut, 0xFF);
    charge(0xE264, 24);
    WaitTicks(100);
    charge(0xE26A, 40);
    SpawnTaskVbl(-100, 0x116, 0xE1B6); /* TaskExtraFlash */
    epoch_ends(0xE278, ObjectEpoch);
    charge(0xE27C, 20);
    ExtraPictureShow();
    charge(0xE280, 20);
    ExtraPictureFree();
    charge(0xE284, 40);
    ObjectSpawn(0xE452); /* ExtraBadge */
    charge(0xE28E, 36);
    WaitTicksAbortable(50);
    charge(0xE296, 20);
    TextToLists();
    charge(0xE29A, 84);
    wr32(PrintColours, EXTRA_COLOURS);
    wr16(PrintDelay, 4);
    wr8(PrintFireCuts, 0xFF);
    PrintString(EXTRA_TEXT);
    charge(0xE2B4, 24);
    WaitTicksAbortable(50);
    charge(0xE2BA, 20);
    TextErase();
    charge(0xE2BE, 24);
    WaitTicksAbortable(30);
    charge(0xE2C4, 68);
    wr16(PrintDelay, 0);
    PrintString(rd32(rd32(ExtraPlayer) + P_NAME));
    charge(0xE2D4, 28);
    PrintString(EXTRA_TEXT_POINTS);
    charge(0xE2DC, 76);
    player = rd32(ExtraPlayer);
    wr32(player + P_SCORE, rd32(player + P_SCORE) + 10000);
    WaitTicksAbortable(100);
    epoch_ends(0xE2F0, ObjectEpoch);
    charge(0xE2F4, 52);
    player = rd32(ExtraPlayer);
    wr16(player + P_LIVES, (uint16_t)(rd16(player + P_LIVES) + 1));
    FadeOut();
    charge(0xE300, 20);
    ScreenClear();
    charge(0xE304, 36);
    wr16(FadeDark, 0);
    PaletteRefresh();
    charge(0xE30C, 24);
    BankUnref(0x10);
    charge(0xE312, 16);
}

/* $54BC */
static void PlayerExtraCheck(uint32_t player)
{
    cpu_set_a4(player);
    charge(0x54BC, 20);
    if (rd8(player)) {
        charge(0x54C0, -4 + 28);
        if (rd8(player + P_EXTRA) == 0x1F) {
            charge(0x54C8, -4 + 16);
            wr16(SongRequest, 9);
            charge(0x54CE, 20);
            ExtraBonus(player);
        }
    }
    charge(0x54D4, 16);
}

/* $54A2: whoever has all of EXTRA gets the bonus. */
void ExtraCheck(void)
{
    if (ORIGINAL(0x54A2))
        return;
    charge(0x54A2, 24);
    if (!rd8(DemoMode)) {
        charge(0x54A8, -4 + 20);
        bool active = AnyPlayerActive();
        charge(0x54AC, 12);
        if (active) {
            charge(0x54AE, -4 + 28);
            PlayerExtraCheck(Player1);
            charge(0x54B4, 28);
            PlayerExtraCheck(Player2);
        }
    }
    charge(0x54BA, 16);
}

/* $5132: the story goes on before three of the levels, and at its end. */
void LevelPictures(void)
{
    static const uint8_t levels[] = {2, 14, LEVELS};
    if (ORIGINAL(0x5132))
        return;
    charge(0x5132, 24);
    if (!rd8(DemoMode)) {
        charge(0x5138, -4 + 20);
        bool active = AnyPlayerActive();
        charge(0x513A, 12);
        if (active) {
            uint32_t next = rd16(LevelIndex) + 1u, i = 0;
            charge(0x513C, -4 + 40);
            for (; i < 3 && next != levels[i]; i++)
                charge(0x514A + 8 * i, -4 + (i < 2 ? 24 : 12));
            if (i < 3) {
                charge(0x515C, 16);
                wr16(SongRequest, 7);
                charge(0x5162, 20);
                PictureScreen((uint16_t)(i + 2));
            }
        }
    }
    charge(0x5164, 16);
}

/* $A310: it flies up and to a side, and falls */
void TaskSpark(void)
{
    uint32_t object = CurrentTask, anim = 0xA382;
    charge(0xA310, 52);
    wr8(object + OBJ_FRAME, 0x1A);
    if (rd8(FrameCount + 3) & 0x10) {
        charge(0xA322, -4 + 8);
        anim = 0xA39D;
    }
    charge(0xA326, 20);
    uint32_t random = RandomNext();
    charge(0xA32A, 40);
    ObjectAnim(anim + (random & 7), 2);
    charge(0xA336, 20);
    random = RandomNext();
    charge(0xA33A, 116);
    wr32(object + OBJ_DY, ((0xFFFF0000 | (random & 0xFFFF)) << 3) + 0x10000);
    wr32(object + OBJ_DX, (uint32_t)(int32_t)(int16_t)(random >> 16) << 3);
    random = RandomNext();
    charge(0xA356, 24);
    for (uint32_t left = (random & 15) + 0x28; left; left--) {
        charge(0xA360, 132);
        wr32(object + OBJ_DY, rd32(object + OBJ_DY) + 0x2000);
        wr32(object + OBJ_X, rd32(object + OBJ_X) + rd32(object + OBJ_DX));
        wr32(object + OBJ_Y, rd32(object + OBJ_Y) + rd32(object + OBJ_DY));
        ObjectStep(); /* also once it has expired */
        charge(0xA37A, 24);
    }
    charge(0xA37E, -4 + 12);
    ObjectExit();
}

/* $A2F8: eight sparks */
static void burst(void)
{
    charge(0xA2F8, 8);
    for (int i = 0; i < 8; i++) {
        charge(0xA2FA, 28);
        ObjectSpawnChild(0xA310); /* TaskSpark */
        charge(0xA302, 24);
    }
    charge(0xA306, -4 + 32);
    WaitTicks(10);
    charge(0xA30E, 16);
}

/* $A2EC */
void TaskBurst(void)
{
    charge(0xA2EC, 24);
    burst();
    charge(0xA2F0, 24);
    burst();
    charge(0xA2F4, 12);
    ObjectExit();
}

/* $A2B2: six of them, somewhere on the screen */
void TaskFireworks(void)
{
    charge(0xA2B2, 12);
    for (int i = 0; i < 6; i++) {
        charge(0xA2B6, 28);
        uint32_t object = ObjectSpawn(0xA2EC); /* TaskBurst */
        charge(0xA2BE, 20);
        uint32_t random = RandomNext();
        charge(0xA2C2, 84);
        wr16(object + OBJ_X, (uint16_t)((random & 0x7F) + 0x40));
        wr16(object + OBJ_Y, (uint16_t)((random >> 16 & 0x7F) + 0x20));
        WaitTicks(0x28);
        charge(0xA2E2, 24);
    }
    charge(0xA2E6, -4 + 20);
    TaskExit();
}

/* $5688 */
static void boss_points(uint32_t player)
{
    cpu_set_a4(player);
    charge(0x5688, 20);
    if (rd8(player)) {
        charge(0x568C, -4 + 32);
        wr32(player + P_SCORE, rd32(player + P_SCORE) + 10000);
    }
    charge(0x5694, 16);
}

#define CLEAR_COLOURS 0x5696u /* two times $20 bytes */
#define CLEAR_TEXT 0x56F6u    /* and its second line: */
#define CLEAR_TEXT_POINTS 0x5703u

/* $55EE: the boss is beaten. The text's second line comes in slowly. Then both are on Screen, too,
   or the fireworks would take them away. */
void BossClear(void)
{
    if (ORIGINAL(0x55EE))
        return;
    charge(0x55EE, 36);
    wr16(SongRequest, 0);
    TextToLists();
    charge(0x55F8, 28);
    PaletteSet(0x56D6);
    charge(0x5600, 20);
    ScreenClear();
    charge(0x5604, 68);
    wr16(PrintDelay, 0);
    wr32(PrintColours, CLEAR_COLOURS);
    PrintString(CLEAR_TEXT);
    charge(0x561A, 20);
    FadeIn();
    charge(0x561E, 68);
    wr16(PrintDelay, 3);
    wr32(PrintColours, CLEAR_COLOURS + 0x20);
    PrintString(CLEAR_TEXT_POINTS);
    charge(0x5636, 20);
    TextToScreen();
    charge(0x563C, 68);
    wr16(PrintDelay, 0);
    wr32(PrintColours, CLEAR_COLOURS);
    PrintString(CLEAR_TEXT);
    charge(0x5652, 52);
    wr32(PrintColours, CLEAR_COLOURS + 0x20);
    PrintString(CLEAR_TEXT_POINTS);
    charge(0x5664, 40);
    SpawnTaskMain(0, 0x116, 0xA2B2); /* TaskFireworks */
    charge(0x5672, 28);
    boss_points(Player1);
    charge(0x5678, 28);
    boss_points(Player2);
    charge(0x567E, 28);
    WaitTicks(290);
    charge(0x5686, 16);
}

/* $51AC: much like LevelPlay, with a map pack of its own, and without flowers */
static void BossStage(void)
{
    uint16_t first;
    charge(0x51AC, 20);
    FadeOut();
    charge(0x51B0, 20);
    ScreenClear();
    charge(0x51B4, 20);
    LoadingScreen();
    charge(0x51B8, 20);
    uint32_t record = BossRecordSet();
    charge(0x51BC, 20);
    LevelBanksRef(record);
    charge(0x51C0, 32);
    uint16_t pack = ExtraStageMapPack(rd16(LevelIndex), &first);
    charge(0x51C8, 32);
    wr16(MapFirstLevel, first);
    MapPackRequest(pack);
    level_load(0x51D0);
    charge(0x51E6, 48);
    wr32(LevelMap, rd32(MapMaps));
    BossScreenAlloc();
    charge(0x51F0, 36);
    wr16(LevelCount, (uint16_t)(rd16(LevelCount) + 1));
    WaitFrame();
    charge(0x51F8, 20);
    WaitFrame();
    charge(0x51FC, 20);
    FadeOut();
    charge(0x5200, 16);
    wr8(LevelOver, 0);
    charge(0x5204, 16);
    wr8(GameQuit, 0);
    level_set_up(0x5208);
    charge(0x5228, 16);
    wr16(HurryOn, 0); /* and HurryPaused */
    charge(0x522C, 16);
    wr8(RenderInGame, 0);
    charge(0x5230, 56);
    wr8(BossBusy, 0);
    SpawnTaskVbl(0, 0x116, 0xA552); /* TaskLevelEnd */
    charge(0x5242, 36);
    PaletteSet(rd32(MapPalette));
    charge(0x524A, 20);
    HudPanelDraw();
    charge(0x5250, 20);
    QueueClearBoth();
    charge(0x5254, 20);
    FadeIn();
    charge(0x5258, 32);
    wr8(BossSlots, 0x77);
    wr16(BossMinions, 0);
    charge(0x5262, 16);
    wr8(InGame, 0xFF);
    charge(0x5266, 16);
    wr8(BossStageOn, 0xFF);
    charge(0x526A, 16);
    wr16(SongRequest, 8);
    int before = 0;
    for (;;) {
        charge(0x5270, 20);
        Yield();
        charge(0x5274, 20);
        bool active = AnyPlayerActive();
        charge(0x5278, 12);
        if (!active)
            break;
        charge(0x527A, -4 + 12);
        bool over = rd8(LevelOver);
        charge(0x527E, 12);
        if (over) {
            before = -4;
            break;
        }
    }
    charge(0x5280, before + 24);
    WaitTicks(30);
    charge(0x5286, 16);
    wr8(InGame, 0);
    charge(0x528A, 16);
    wr8(BossStageOn, 0);
    epoch_ends(0x528E, ObjectEpoch);
    epoch_ends(0x5292, ShotEpoch);
    epoch_ends(0x5296, EnemyEpoch);
    charge(0x529A, 16);
    wr8(RenderInGame, 0);
    charge(0x529E, 20);
    BlitQueueWait();
    epoch_ends(0x52A2, PlayerEpoch);
    charge(0x52A6, 32);
    MapPackUnref();
    charge(0x52AE, 20);
    LevelBanksUnref();
    charge(0x52B2, 20);
    FadeOut();
    charge(0x52B6, 20);
    ScreenClear();
    charge(0x52BA, 24);
    if (rd8(LevelOver)) {
        charge(0x52C0, -4 + 20);
        BossClear();
    }
    charge(0x52C4, 20);
    BossScreenFree();
}

/* $518A: every tenth level has a boss after it. */
void LevelAfter(void)
{
    if (ORIGINAL(0x518A))
        return;
    charge(0x518A, 24);
    if (!rd8(DemoMode)) {
        charge(0x5192, 20);
        bool active = AnyPlayerActive();
        charge(0x5194, 12);
        if (active) {
            charge(0x5198, 184);
            if ((rd16(LevelIndex) + 1) % 10 == 0)
                BossStage();
        }
    }
    charge(0x52C8, 16);
}

/* $57C2: and to try again, if the game isn't won */
void GameOverScreen(void)
{
    if (ORIGINAL(0x57C2))
        return;
    charge(0x57C2, 24);
    if (!rd8(DemoMode)) {
        charge(0x57C8, -4 + 20);
        TextToLists();
        charge(0x57CE, 28);
        PaletteSet(0x5858);
        charge(0x57D6, 20);
        ScreenFill();
        charge(0x57DA, 68);
        wr16(PrintDelay, 6);
        wr32(PrintColours, 0x5818);
        PrintString(0x5878);
        charge(0x57F2, 24);
        if (!rd8(GameWon)) {
            charge(0x57F8, -4 + 68);
            wr16(PrintDelay, 2);
            wr32(PrintColours, 0x5838);
            PrintString(0x588B);
        }
        charge(0x5810, 24);
        WaitTicks(50);
    }
    charge(0x5816, 16);
}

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
