/* What a smashed enemy leaves, from the Amiga port's src/bonus.c. */
#include "game.h"

/* A bonus's field, past an object's: its record in Beams, once a player has it */
#define B_BEAM 0x16C

/* That record. What hits an enemy looks at its places (EnemyHitBeam). */
#define BEAM_SIZE 0x1A /* its first byte is set while it's in use */
#define BEAM_PLAYER 0x2
#define BEAM_DX 0x6 /* how far from each place it reaches */
#define BEAM_DY 0x8
#define BEAM_AT 0xA /* four places, each with its X and Y, or 0 */

/* $AEEA: a player who touches it gets 100 points, and it gets a record in Beams. Without a free one
   it stays where it is. */
static bool BonusTaken(void)
{
    uint32_t object = CurrentTask, beam = Beams;
    int before = 0;
    charge(0xAEEA, 28);
    uint32_t player = PlayerNear(10, 8);
    charge(0xAEF2, 12);
    if (!player) {
        charge(0xAF3A, 20);
        return false;
    }
    charge(0xAEF4, -4 + 44);
    wr32(object + OBJ_RECORD, player);
    cpu_set_a3(beam);
    if (rd8(beam)) {
        charge(0xAF00, -4 + 28);
        beam += BEAM_SIZE;
        cpu_set_a3(beam);
        if (rd8(beam)) {
            charge(0xAF3A, 20);
            return false;
        }
        before = -4;
    }
    charge(0xAF08, before + 208);
    wr8(beam, 0xFF);
    for (uint32_t at = beam + BEAM_AT; at < beam + BEAM_SIZE; at += 4)
        wr32(at, 0);
    wr16(beam + BEAM_DX, 16);
    wr16(beam + BEAM_DY, 16);
    wr32(beam + BEAM_PLAYER, player);
    wr32(object + B_BEAM, beam);
    ScorePopup(100);
    charge(0xAF36, 20);
    return true;
}

/* Whether there's floor at a place. It's never outside of the level, where btst would look at
   what's left in a register. */
static bool floor_at(int16_t x, int16_t y)
{
    return rd16(FloorMap + 2 * (uint32_t)(y >> 4)) >> (x >> 4 & 31) & 1;
}

/* $AE72: it jumps out of the enemy, falls to the floor and waits for a player. If that takes too
   long, its task ends here. */
void BonusOut(void)
{
    if (ORIGINAL(0xAE72))
        return;
    uint32_t object = CurrentTask;
    charge(0xAE72, 44);
    wr16(BonusesOut, (uint16_t)(rd16(BonusesOut) + 1));
    ObjectWatch(ShotEpoch);
    charge(0xAE7E, 24);
    WaitTicks(10);
    charge(0xAE84, 24);
    PlaySfx(6);
    charge(0xAE8A, 12);
    for (uint16_t n = 16; n; n--) {
        charge(0xAE8E, 56);
        wr16(object + OBJ_Y, (uint16_t)(obj_y() - (n >> 2)));
        ObjectStep();
        charge(0xAE9A, 24);
    }
    charge(0xAE9E, -4 + 8);
    for (;;) {
        charge(0xAEA0, 20);
        bool taken = BonusTaken();
        charge(0xAEA2, 12);
        if (taken)
            break;
        charge(0xAEA4, -4 + 28);
        if (obj_y() < 0xC0) {
            charge(0xAEAC, -4 + 96);
            bool falls = floor_at(obj_x(), (int16_t)(obj_y() + 15)); /* it's in the floor */
            if (!falls) {
                charge(0xAEC4, 68);
                falls = !floor_at(obj_x(), (int16_t)(obj_y() + 16));
            }
            if (falls) {
                charge(0xAED6, 16);
                wr16(object + OBJ_Y, (uint16_t)(obj_y() + 1));
            }
        }
        charge(0xAEDA, 20);
        bool expired = ObjectStep();
        charge(0xAEDE, 12);
        if (expired) {
            charge(0xAEE0, -4 + 12);
            ObjectExit();
        }
    }
    charge(0xAEE4, 32);
    wr16(BonusesOut, (uint16_t)(rd16(BonusesOut) - 1));
}

/* $A86A */
static void BlastStep(void)
{
    uint32_t beam = rd32(CurrentTask + B_BEAM);
    charge(0xA86A, 68);
    cpu_set_a3(beam);
    wr16(beam + BEAM_AT, (uint16_t)obj_x());
    wr16(beam + BEAM_AT + 2, (uint16_t)obj_y());
    ObjectStep();
}

/* $A860: one of the blast's two frames, for 5 ticks */
static void blast_frame(uint8_t frame)
{
    wr8(CurrentTask + OBJ_FRAME + 1, frame);
    for (uint32_t at = 0xA860; at < 0xA868; at += 2) {
        charge(at, 20);
        BlastStep();
    }
    BlastStep();
}

/* $A800: a blast that hits every enemy up to 48 pixels away */
void TaskBonusBlast(void)
{
    uint32_t object = CurrentTask;
    charge(0xA800, 36);
    wr16(object + OBJ_FRAME, 0x1309);
    BonusOut();
    charge(0xA80A, 20);
    bool expired = ObjectExpired();
    charge(0xA80E, 12);
    if (!expired) {
        uint32_t beam = rd32(object + B_BEAM);
        charge(0xA812, 124);
        cpu_set_a3(beam);
        wr16(beam + BEAM_DX, 48);
        wr16(beam + BEAM_DY, 48);
        wr16(object + OBJ_Y, (uint16_t)((obj_y() - 1) & ~15));
        wr8(object + OBJ_FRAME, 0x13);
        PlaySfx(8);
        charge(0xA83C, 12);
        for (int n = 10; n; n--) {
            charge(0xA840, 36);
            blast_frame(0x18);
            charge(0xA848, 36);
            blast_frame(0x19);
            charge(0xA850, 24);
        }
        charge(0xA854, -4 + 36);
        beam = rd32(object + B_BEAM);
        cpu_set_a3(beam);
        wr8(beam, 0);
    }
    charge(0xA85C, 12);
    ObjectExit();
}
