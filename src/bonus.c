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

/* $AE8A and $AF74: 28 pixels up, more and more slowly */
static void jump_out(uint32_t at)
{
    charge(at, 12);
    for (uint16_t n = 16; n; n--) {
        charge(at + 0x4, 56);
        wr16(CurrentTask + OBJ_Y, (uint16_t)(obj_y() - (n >> 2)));
        ObjectStep();
        charge(at + 0x10, 24);
    }
    charge(at + 0x14, -4 + 8);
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
    jump_out(0xAE8A);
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

/* $A86A, $A900 and $A9F8: a frame, and what hits enemies is where the bonus is */
static bool beam_step(uint32_t at, int cycles)
{
    uint32_t beam = rd32(CurrentTask + B_BEAM);
    charge(at, cycles);
    cpu_set_a3(beam);
    wr16(beam + BEAM_AT, (uint16_t)obj_x());
    wr16(beam + BEAM_AT + 2, (uint16_t)obj_y());
    return ObjectStep();
}

static void beam_free(void)
{
    uint32_t beam = rd32(CurrentTask + B_BEAM);
    cpu_set_a3(beam);
    wr8(beam, 0);
}

/* $A860: one of the blast's two frames, for 5 ticks */
static void blast_frame(uint8_t frame)
{
    wr8(CurrentTask + OBJ_FRAME + 1, frame);
    for (uint32_t at = 0xA860; at < 0xA868; at += 2) {
        charge(at, 20);
        beam_step(0xA86A, 68);
    }
    beam_step(0xA86A, 68);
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
        beam_free();
    }
    charge(0xA85C, 12);
    ObjectExit();
}

/* $A8D4 and $A9D2: whether a shot flies on. It ends when it has hit something, or at an edge of the
   level, with a sound and another animation. */
static bool flies_on(uint32_t at, uint32_t end_anim)
{
    uint32_t beam = rd32(CurrentTask + B_BEAM);
    int before = 0;
    cpu_set_a3(beam);
    if (rd32(beam + BEAM_AT)) {
        charge(at, -4 + 32);
        if (obj_x() > 12) {
            charge(at + 0xA, -4 + 20);
            if (obj_x() <= 0xF4)
                return true;
            before = -4;
        }
    }
    charge(at + 0x10, before + 24);
    PlaySfx(8);
    charge(at + 0x16, 32);
    ObjectAnim(end_anim, 5);
    return false;
}

/* A shot's first place in its record isn't 0, or it would have hit something already. */
static void beam_start(void)
{
    uint32_t beam = rd32(CurrentTask + B_BEAM);
    cpu_set_a3(beam);
    wr16(beam + BEAM_AT, (uint16_t)(rd16(beam + BEAM_AT) - 1));
}

/* $A87E: a beam that flies away from the player */
void TaskBonusBeam(void)
{
    uint32_t object = CurrentTask;
    charge(0xA87E, 36);
    wr16(object + OBJ_FRAME, 0x1300);
    BonusOut();
    charge(0xA888, 20);
    bool expired = ObjectExpired();
    charge(0xA88C, 12);
    if (!expired) {
        charge(0xA890, 32);
        ObjectAnim(0xA922, 1);
        uint32_t player = rd32(object + OBJ_RECORD);
        charge(0xA89A, 76);
        wr32(object + OBJ_DX, 0xFFFD0000);
        cpu_set_a4(player);
        if (obj_x() > (int16_t)rd16(player + P_X)) {
            charge(0xA8B0, -4 + 44);
            wr32(object + OBJ_DX, 0x30000);
            set_flags(1);
        }
        charge(0xA8BA, 32);
        beam_start();
        for (;;) {
            charge(0xA8C2, 84);
            wr32(object + OBJ_X, rd32(object + OBJ_X) + rd32(object + OBJ_DX));
            if (!flies_on(0xA8D4, 0xA925)) {
                charge(0xA8F4, 40);
                clear_flags(1);
                ObjectStepUntil();
                charge(0xA8FE, 12);
                break;
            }
            expired = beam_step(0xA900, 76);
            charge(0xA914, 12);
            if (expired) {
                charge(0xA916, -4 + 12);
                wr8(cpu_reg(A3), 0); /* the last task's, where the original means its beam */
                break;
            }
        }
        charge(0xA918, 28);
        beam_free();
    }
    charge(0xA91E, 12);
    ObjectExit();
}

/* $AA6A and $AB6E: until all four places are free, and then the record is, too */
static void beam_ends(uint32_t at)
{
    uint32_t beam = rd32(CurrentTask + B_BEAM);
    do {
        charge(at, 20);
        Yield();
        charge(at + 0x4, 100);
        cpu_set_a3(beam);
    } while (rd32(beam + BEAM_AT) | rd32(beam + BEAM_AT + 4) | rd32(beam + BEAM_AT + 8) |
             rd32(beam + BEAM_AT + 12));
    charge(at + 0x1A, 12);
    beam_free();
}

/* $AA22: 40 times, a bolt into each of the four places that's free. It ends once all of them have
   hit something or are over. */
void TaskBonus6(void)
{
    uint32_t object = CurrentTask;
    charge(0xAA22, 36);
    wr16(object + OBJ_FRAME, 0x1311);
    BonusOut();
    charge(0xAA2C, 20);
    bool expired = ObjectExpired();
    charge(0xAA30, 12);
    if (!expired) {
        uint32_t beam = rd32(object + B_BEAM);
        int before = 0, left = 40;
        charge(0xAA34, 48);
        wr16(object + OBJ_DX, (uint16_t)-8);
        clear_flags(1);
        for (;;) {
            charge(0xAA44, 44);
            cpu_set_a3(beam);
            BonusBolt(beam + BEAM_AT);
            for (uint32_t i = 1; i < 4; i++) {
                charge(0xAA4C + 2 * i, 20);
                BonusBolt(beam + BEAM_AT + 4 * i);
            }
            charge(0xAA54, 24);
            if (rd8(LevelOver))
                break;
            charge(0xAA5A, -4 + 24);
            if (!--left)
                break;
            charge(0xAA5E, -4 + 20);
            WaitFrame();
            charge(0xAA62, 20);
            expired = ObjectExpired();
            charge(0xAA66, 12);
            if (expired) {
                before = -4;
                break;
            }
        }
        charge(0xAA68, before + 8);
        beam_ends(0xAA6A);
    }
    charge(0xAA86, 12);
    ObjectExit();
}

/* $AB48: four balls at once, one for each place, a quarter turn apart */
void TaskBonus4(void)
{
    uint32_t object = CurrentTask;
    charge(0xAB48, 36);
    wr16(object + OBJ_FRAME, 0x130D);
    BonusOut();
    charge(0xAB52, 20);
    bool expired = ObjectExpired();
    charge(0xAB56, 12);
    if (!expired) {
        static const int16_t ways[4][2] = {{5, 3}, {-3, 5}, {-5, -3}, {3, -5}};
        uint32_t beam = rd32(object + B_BEAM);
        charge(0xAB5A, 52);
        cpu_set_a3(beam);
        for (uint32_t i = 0; i < 4; i++) {
            if (i)
                charge(0xAB66 + 2 * i, 20);
            BonusBall4(beam + BEAM_AT + 4 * i, ways[i][0], ways[i][1]);
        }
        beam_ends(0xAB6E);
    }
    charge(0xAB8A, 12);
    ObjectExit();
}

/* $A92A: a ball that jumps away from the player */
void TaskBonusBall(void)
{
    uint32_t object = CurrentTask;
    charge(0xA92A, 36);
    wr16(object + OBJ_FRAME, 0x1303);
    BonusOut();
    charge(0xA934, 20);
    bool expired = ObjectExpired();
    charge(0xA938, 12);
    if (!expired) {
        charge(0xA93C, 32);
        ObjectAnim(0xAA1A, 5);
        uint32_t player = rd32(object + OBJ_RECORD);
        charge(0xA946, 76);
        wr32(object + OBJ_DX, 0xFFFF0000);
        cpu_set_a4(player);
        if (obj_x() > (int16_t)rd16(player + P_X)) {
            charge(0xA95C, -4 + 24);
            wr32(object + OBJ_DX, 0x10000);
        }
        charge(0xA960, 48);
        wr32(object + OBJ_DY, 0xFFF80000);
        PlaySfx(7);
        charge(0xA96E, 32);
        beam_start();
        do {
            charge(0xA976, 28);
            if ((int16_t)rd16(object + OBJ_DY) > 6) {
                charge(0xA97E, -4 + 96);
                if (floor_at(obj_x(), (int16_t)(obj_y() + 10))) {
                    charge(0xA996, 48);
                    wr32(object + OBJ_DY, 0xFFF80000);
                    PlaySfx(7);
                }
            }
            charge(0xA9A4, 56);
            int32_t dy = (int32_t)rd32(object + OBJ_DY) + 0x6000;
            if (dy >= 0x80000) {
                charge(0xA9B6, 4);
                dy = 0x80000;
            }
            charge(0xA9B8, 124);
            wr32(object + OBJ_DY, (uint32_t)dy);
            wr32(object + OBJ_Y, rd32(object + OBJ_Y) + (uint32_t)dy);
            wr32(object + OBJ_X, rd32(object + OBJ_X) + rd32(object + OBJ_DX));
            if (!flies_on(0xA9D2, 0xAA1D)) {
                charge(0xA9F2, 20);
                ObjectStepUntil();
                charge(0xA9F6, 12);
                break;
            }
            expired = beam_step(0xA9F8, 76);
            charge(0xAA0C, 12);
        } while (!expired);
        charge(0xAA10, 28);
        beam_free();
    }
    charge(0xAA16, 12);
    ObjectExit();
}

/* A letter's fields, past an object's */
#define L_TICKS 0x16C  /* until it's the next one */
#define L_LETTER 0x16E /* 0 to 4 */

/* $AFBC: the letter that it is, or a frame without one in its last 8 ticks */
static void ExtraShow(void)
{
    uint32_t object = CurrentTask;
    uint16_t ticks = (uint16_t)(rd16(object + L_TICKS) - 1);
    charge(0xAFBC, 28);
    wr16(object + L_TICKS, ticks);
    if (!ticks) {
        uint16_t letter = (uint16_t)(rd16(object + L_LETTER) + 1);
        charge(0xAFC2, -4 + 60);
        ticks = 80;
        wr16(object + L_TICKS, ticks);
        if (letter >= 5) {
            charge(0xAFD4, -4 + 16);
            letter = 0;
        }
        wr16(object + L_LETTER, letter);
    }
    charge(0xAFD8, 72);
    clear_flags(1);
    wr8(object + OBJ_FRAME + 1, rd8(object + L_LETTER + 1));
    if (ticks < 8) {
        charge(0xAFEE, -4 + 36);
        wr8(object + OBJ_FRAME + 1, 6);
        if (ticks < 4) {
            charge(0xAFFA, -4 + 20);
            set_flags(1);
        }
    }
    charge(0xB000, 16);
}

/* $B002: a player who touches it has that letter, and gets 500 points. With all five, the enemies
   are gone and the level is over. */
static bool ExtraTaken(void)
{
    uint32_t object = CurrentTask;
    charge(0xB002, 28);
    uint32_t player = PlayerNear(10, 8);
    charge(0xB00A, 12);
    if (!player) {
        charge(0xB03A, 20);
        return false;
    }
    charge(0xB00C, -4 + 72);
    wr32(object + OBJ_RECORD, player);
    uint8_t got = (uint8_t)(rd8(player + P_EXTRA) | 1u << (rd16(object + L_LETTER) & 7));
    wr8(player + P_EXTRA, got);
    if (got == 0x1F) {
        charge(0xB020, -4 + 32);
        wr16(EnemyEpoch, (uint16_t)(rd16(EnemyEpoch) + 1));
        wr8(GameQuit, 0xFF); /* TaskLevelEnd doesn't wait then */
    }
    charge(0xB028, 28);
    ScorePopup(500);
    charge(0xB030, 24);
    PlaySfx(12);
    charge(0xB036, 20);
    return true;
}

/* $AF3E: a letter of EXTRA, instead of a bonus. It starts with any of them, and is another one
   every 80 ticks, until a player takes it or the time for it is over. */
void TaskBonusExtra(void)
{
    uint32_t object = CurrentTask;
    int before = -4;
    charge(0xAF3E, 44);
    wr16(BonusesOut, (uint16_t)(rd16(BonusesOut) + 1));
    ObjectWatch(ShotEpoch);
    charge(0xAF4A, 24);
    WaitTicks(10);
    charge(0xAF50, 36);
    wr16(object + L_TICKS, 80);
    uint32_t random = RandomNext();
    charge(0xAF5A, 208);
    wr16(object + L_LETTER, (uint16_t)((random >> 16) % 5));
    wr16(object + OBJ_FRAME, 0x1005);
    PlaySfx(6);
    jump_out(0xAF74);
    for (;;) {
        charge(0xAF8A, 20);
        bool taken = ExtraTaken();
        charge(0xAF8E, 12);
        if (taken) {
            before = 0;
            break;
        }
        charge(0xAF90, -4 + 96);
        if (!floor_at(obj_x(), (int16_t)(obj_y() + 16))) {
            charge(0xAFA8, 16);
            wr16(object + OBJ_Y, (uint16_t)(obj_y() + 1));
        }
        charge(0xAFAC, 20);
        ExtraShow();
        charge(0xAFAE, 20);
        bool expired = ObjectStep();
        charge(0xAFB2, 12);
        if (expired)
            break;
    }
    charge(0xAFB4, before + 28);
    wr16(BonusesOut, (uint16_t)(rd16(BonusesOut) - 1));
    ObjectExit();
}
