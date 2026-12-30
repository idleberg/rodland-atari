/* Objects' tasks, from the Amiga port's src/object.c. */
#include "game.h"

/* bsr WaitFrame, bsr ObjectExpired and bne TaskExit, from at. */
static void WaitFrameOrExit(uint32_t at)
{
    charge(at, 20);
    WaitFrame();
    charge(at + 4, 20);
    bool expired = ObjectExpired();
    charge(at + 8, 12);
    if (expired)
        TaskExit();
}

/* $A50C: after a minute that isn't paused, the enemies hurry, and half a minute later they're
   gone. */
void TaskHurry(void)
{
    charge(0xA50C, 28);
    ObjectWatch(ObjectEpoch);
    charge(0xA514, 12);
    uint16_t frames = 3000;
    do {
        do {
            WaitFrameOrExit(0xA518);
            charge(0xA524, 24);
        } while (rd8(HurryPaused));
        charge(0xA52A, -4 + 24);
    } while (--frames);
    charge(0xA52E, -4 + 44);
    wr8(HurryPaused, 0);
    wr8(HurryOn, 0xFF);
    frames = 1500;
    do {
        WaitFrameOrExit(0xA53A);
        charge(0xA546, 24);
    } while (--frames);
    charge(0xA54A, -4 + 28);
    wr16(EnemyEpoch, (uint16_t)(rd16(EnemyEpoch) + 1));
    TaskExit();
}

/* $5914: the player that runs across the loading screen */
void TaskLoading(void)
{
    charge(0x5914, 28);
    ObjectWatch(LevelCount);
    charge(0x591C, 76);
    uint32_t object = CurrentTask, player = Player1, other = Player2;
    wr16(object + OBJ_X, 160);
    wr16(object + OBJ_Y, 72);
    if (rd8(FrameCount + 3) & 1) {
        charge(0x5938, -4 + 8);
        player = Player2, other = Player1;
    }
    charge(0x593A, 20);
    if (!rd8(player)) {
        charge(0x593E, -4 + 8);
        player = other;
    }
    charge(0x5940, 52);
    wr8(object + OBJ_FRAME, rd8(player + P_BANK));
    ObjectAnim(0x598C, 10);
    charge(0x5950, 24);
    wr32(object + OBJ_DX, 0);
    bool expired;
    do {
        charge(0x5954, 32);
        if (!(rd16(FrameCount + 2) & 0x1FFF)) {
            charge(0x595E, -4 + 32);
            ObjectAnim(0x59A5, 5);
            charge(0x5968, 36);
            bool mirrored = rd8(object + OBJ_FLAGS) & 1;
            if (!mirrored)
                charge(0x5974, -4 + 8);
            charge(0x5976, 16);
            wr32(object + OBJ_DX, mirrored ? 0x10000 : (uint32_t)-0x10000);
        }
        charge(0x597A, 60);
        wr32(object + OBJ_X, rd32(object + OBJ_X) + rd32(object + OBJ_DX));
        expired = ObjectStep();
        charge(0x5986, 12);
    } while (!expired);
    charge(0x5988, -4 + 12);
    ObjectExit();
}
