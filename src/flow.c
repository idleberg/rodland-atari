/* Game flow, from the Amiga port's src/flow.c. */
#include "game.h"

#define TASK_PLAYER 0xBD4Eu
#define TASK_PLAYER_RECORD 0x116 /* the player, in its block */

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
