/* What a smashed enemy leaves, from the Amiga port's src/bonus.c. */
#include "game.h"

/* A bonus's field, past an object's: its record in Beams, once a player has it */
#define B_BEAM 0x16C
/* What a bonus shoots has its place in that record there, and points have how many they are. */
#define B_PLACE 0x16C
#define B_POINTS 0x16C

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

/* $AF90 and $B08A: a pixel down, if there's no floor under it */
static void sink(uint32_t at, int before)
{
    charge(at, before + 96);
    if (!floor_at(obj_x(), (int16_t)(obj_y() + 16))) {
        charge(at + 0x18, 16);
        wr16(CurrentTask + OBJ_Y, (uint16_t)(obj_y() + 1));
    }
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

/* How a bonus starts. It's false if it was over before a player got it. */
static bool bonus_start(uint32_t at, uint16_t frame)
{
    charge(at, 36);
    wr16(CurrentTask + OBJ_FRAME, frame);
    BonusOut();
    charge(at + 0xA, 20);
    bool expired = ObjectExpired();
    charge(at + 0xE, 12);
    return !expired;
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
    if (bonus_start(0xA800, 0x1309)) {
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
    if (bonus_start(0xA87E, 0x1300)) {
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
            bool expired = beam_step(0xA900, 76);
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

/* $AA6A, $AB6E, $ACEC and $ADEE: until its places are free, two or all four, and then the record
   is, too */
static void beam_ends(uint32_t at, uint32_t places)
{
    uint32_t beam = rd32(CurrentTask + B_BEAM), any;
    do {
        charge(at, 20);
        Yield();
        charge(at + 0x4, 20 + 20 * (int)places);
        cpu_set_a3(beam);
        any = 0;
        for (uint32_t i = 0; i < places; i++)
            any |= rd32(beam + BEAM_AT + 4 * i);
    } while (any);
    charge(at + 0xA + 4 * places, 12);
    beam_free();
}

/* What a bonus shoots gets a place in the record, which isn't 0 from then on, so it's taken. */
static void shot_place(uint32_t shot, uint32_t place)
{
    wr32(shot + B_PLACE, place);
    wr16(place, (uint16_t)(rd16(place) - 1));
}

/* It has a frame with its own place there... */
static bool shot_step(uint32_t at)
{
    uint32_t place = rd32(CurrentTask + B_PLACE);
    charge(at, -4 + 52);
    wr16(place, (uint16_t)obj_x());
    wr16(place + 2, (uint16_t)obj_y());
    return ObjectStep();
}

/* ...and its end, which makes that free */
static void shot_ends(uint32_t at, int before)
{
    charge(at, before + 48);
    wr32(rd32(CurrentTask + B_PLACE), 0);
    ObjectExit();
}

/* $AAE6: a bolt, from the player on, for 10 ticks or to an edge of the level */
void TaskBonusBolt(void)
{
    uint32_t object = CurrentTask, player = rd32(object + OBJ_RECORD);
    int before = 0;
    charge(0xAAE6, 84);
    cpu_set_a4(player);
    wr16(object + OBJ_X, rd16(player + P_X));
    wr16(object + OBJ_Y, (uint16_t)(rd16(player + P_Y) + 1));
    for (int left = 10;;) {
        uint16_t frame;
        do {
            charge(0xAAFE, 20);
            frame = RandomNext() & 3;
            charge(0xAB02, 20);
        } while (!frame);
        charge(0xAB08, -4 + 92);
        wr16(object + OBJ_FRAME, (uint16_t)(frame + 0x1312));
        wr16(object + OBJ_X, (uint16_t)(rd16(object + OBJ_X) + rd16(object + OBJ_DX)));
        if (rd16(object + OBJ_X) >= 0x100)
            break;
        charge(0xAB24, -4 + 28);
        if (rd16(object + OBJ_Y) >= 0xE0)
            break;
        bool expired = shot_step(0xAB2C);
        charge(0xAB38, 12);
        if (expired)
            break;
        charge(0xAB3A, -4 + 24);
        if (!--left) {
            before = -4;
            break;
        }
    }
    shot_ends(0xAB3E, before);
}

/* $AABC: it goes along with its player, and shoots the way that the player went last. */
static void BoltAim(void)
{
    uint32_t object = CurrentTask, player = rd32(object + OBJ_RECORD);
    charge(0xAABC, 52);
    cpu_set_a4(player);
    int16_t way = (int16_t)(rd16(player + P_X) - rd16(object + OBJ_X));
    if (way) {
        charge(0xAACA, -4 + 44);
        wr16(object + OBJ_X, rd16(player + P_X));
        if (way < 0)
            charge(0xAAD8, -4 + 8);
        charge(0xAADC, 24);
        wr16(object + OBJ_DX, (uint16_t)(way < 0 ? -8 : 8));
        wr8(object + OBJ_FLAGS, way > 0);
    }
    charge(0xAAE4, 16);
}

/* $AA8A: a bolt for a place in the record, if it's free. It takes 3 ticks either way. */
static void BonusBolt(uint32_t place)
{
    uint32_t object = CurrentTask;
    charge(0xAA8A, 24);
    if (!rd32(place)) {
        charge(0xAA8E, -4 + 40);
        uint32_t bolt = ObjectSpawnChildRetry(0xAAE6); /* TaskBonusBolt */
        charge(0xAA98, 32);
        BoltAim();
        charge(0xAA9C, 68);
        wr16(bolt + OBJ_DX, rd16(object + OBJ_DX));
        wr8(bolt + OBJ_FLAGS, rd8(object + OBJ_FLAGS));
        shot_place(bolt, place);
    }
    charge(0xAAAE, 44);
    WaitTicks(3);
    charge(0xAAB8, 28);
}

/* $AA22: 40 times, a bolt into each of the four places that's free. It ends once all of them have
   hit something or are over. */
void TaskBonus6(void)
{
    uint32_t object = CurrentTask;
    if (bonus_start(0xAA22, 0x1311)) {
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
            bool expired = ObjectExpired();
            charge(0xAA66, 12);
            if (expired) {
                before = -4;
                break;
            }
        }
        charge(0xAA68, before + 8);
        beam_ends(0xAA6A, 4);
    }
    charge(0xAA86, 12);
    ObjectExit();
}

#define BALL_END 0x170 /* the FrameCount at which a ball is over */

/* $AC74: whether there's a wall that far from the ball. The edges of the level are some, too. */
static bool BallWall(int16_t dx, int16_t dy)
{
    uint16_t x = (uint16_t)(obj_x() + dx), y = (uint16_t)(obj_y() + dy);
    charge(0xAC74, 32);
    if (x < 0x100) {
        charge(0xAC7E, -4 + 48);
        if (y < 0xE0) {
            charge(0xAC8A, -4 + 60);
            return floor_at((int16_t)x, (int16_t)y);
        }
    }
    charge(0xAC96, 20);
    return true;
}

/* $ABD0, $ABEA, $AC04 and $AC1E: a ball that goes that way, and has a wall there, turns around. */
static void ball_turn(uint32_t at, uint32_t speed, int16_t dx, int16_t dy)
{
    speed += CurrentTask;
    charge(at, 24);
    if (((int16_t)rd16(speed) < 0) != (dx + dy < 0))
        return;
    charge(at + 0x6, -4 + 28);
    bool wall = BallWall(dx, dy);
    charge(at + 0xE, 12);
    if (!wall)
        return;
    charge(at + 0x10, -4 + 24);
    PlaySfx(10);
    charge(at + 0x16, 16);
    wr16(speed, (uint16_t)-rd16(speed));
}

/* $ABB4: a ball that bounces off the walls, for 250 frames or until it has hit something */
void TaskBonusBall4(void)
{
    uint32_t object = CurrentTask, place = rd32(object + B_PLACE);
    bool expired;
    charge(0xABB4, 48);
    wr8(object + OBJ_FRAME, 0x13);
    ObjectAnim(0xAC9A, 1);
    charge(0xABC4, 32);
    wr16(object + BALL_END, (uint16_t)(rd16(FrameCount + 2) + 250));
    do {
        ball_turn(0xABD0, OBJ_DX, 6, 0);
        ball_turn(0xABEA, OBJ_DX, -6, 0);
        ball_turn(0xAC04, OBJ_DY, 0, 6);
        ball_turn(0xAC1E, OBJ_DY, 0, -6);
        charge(0xAC38, 108);
        wr16(object + OBJ_X, (uint16_t)(rd16(object + OBJ_X) + rd16(object + OBJ_DX)));
        wr16(object + OBJ_Y, (uint16_t)(rd16(object + OBJ_Y) + rd16(object + OBJ_DY)));
        if (rd16(object + BALL_END) <= rd16(FrameCount + 2))
            break;
        charge(0xAC56, -4 + 24);
        if (!rd32(place))
            break;
        expired = shot_step(0xAC5A);
        charge(0xAC66, 12);
    } while (!expired);
    shot_ends(0xAC6A, 0);
}

/* $AB8E: a ball for a place in the record, which goes that way */
static void BonusBall4(uint32_t place, int16_t dx, int16_t dy)
{
    charge(0xAB8E, 60);
    uint32_t ball = ObjectSpawnChildRetry(0xABB4); /* TaskBonusBall4 */
    charge(0xAB9A, 124);
    wr16(ball + OBJ_DX, (uint16_t)dx);
    wr16(ball + OBJ_DY, (uint16_t)dy);
    shot_place(ball, place);
}

/* $AB48: four balls at once, one for each place, a quarter turn apart */
void TaskBonus4(void)
{
    uint32_t object = CurrentTask;
    if (bonus_start(0xAB48, 0x130D)) {
        static const int16_t ways[4][2] = {{5, 3}, {-3, 5}, {-5, -3}, {3, -5}};
        uint32_t beam = rd32(object + B_BEAM);
        charge(0xAB5A, 52);
        cpu_set_a3(beam);
        for (uint32_t i = 0; i < 4; i++) {
            if (i)
                charge(0xAB66 + 2 * i, 20);
            BonusBall4(beam + BEAM_AT + 4 * i, ways[i][0], ways[i][1]);
        }
        beam_ends(0xAB6E, 4);
    }
    charge(0xAB8A, 12);
    ObjectExit();
}

#define SPARK_TICKS 0x136 /* it would be over at 0, but its 10 ticks always are before */

/* $AD4C: a spark flies off and falls, for 10 ticks, or until it has hit something or is at an edge
   of the level. */
void TaskBonusSpark(void)
{
    uint32_t object = CurrentTask, place = rd32(object + B_PLACE);
    int before = 0;
    charge(0xAD4C, 44);
    wr16(object + OBJ_FRAME, 0x1316);
    wr16(object + SPARK_TICKS, 30);
    for (int left = 10;;) {
        charge(0xAD5C, 156);
        uint32_t dy = rd32(object + OBJ_DY) + 0x6000;
        wr32(object + OBJ_X, rd32(object + OBJ_X) + rd32(object + OBJ_DX));
        wr32(object + OBJ_DY, dy);
        wr32(object + OBJ_Y, rd32(object + OBJ_Y) + dy);
        wr16(object + SPARK_TICKS, (uint16_t)(rd16(object + SPARK_TICKS) - 1));
        charge(0xAD80, -4 + 28);
        if (rd16(object + OBJ_X) >= 0x100)
            break;
        charge(0xAD88, -4 + 28);
        if (rd16(object + OBJ_Y) >= 0xE0)
            break;
        charge(0xAD90, -4 + 24);
        if (!rd32(place))
            break;
        bool expired = shot_step(0xAD94);
        charge(0xADA0, 12);
        if (expired)
            break;
        charge(0xADA2, -4 + 24);
        if (!--left) {
            before = -4;
            break;
        }
    }
    shot_ends(0xADA6, before);
}

/* From -by to 15 - by pixels, and any fraction of one */
static uint32_t spark_speed(uint32_t random, uint16_t by)
{
    return ((random & 15) - by) << 16 | random >> 16;
}

/* $AD10: a spark for a place in the record, if it's free, mostly up */
static void BonusSpark(uint32_t place)
{
    charge(0xAD10, 24);
    if (!rd32(place)) {
        charge(0xAD14, -4 + 40);
        uint32_t spark = ObjectSpawnChildRetry(0xAD4C); /* TaskBonusSpark */
        charge(0xAD1E, 32);
        uint32_t random = RandomNext();
        charge(0xAD24, 52);
        wr32(spark + OBJ_DX, spark_speed(random, 8));
        random = RandomNext();
        charge(0xAD34, 64);
        wr32(spark + OBJ_DY, spark_speed(random, 10));
        shot_place(spark, place);
    }
    charge(0xAD48, 24);
}

/* $ACA0: sparks for 250 ticks, one in each place as soon as it's free */
void TaskBonus5(void)
{
    uint32_t object = CurrentTask;
    if (bonus_start(0xACA0, 0x1316)) {
        uint32_t beam = rd32(object + B_BEAM);
        int before = 0;
        charge(0xACB2, 80);
        wr16(beam + BEAM_DX, 24);
        wr16(beam + BEAM_DY, 24);
        ObjectAnim(0xAD0C, 5);
        charge(0xACCC, 12);
        for (int left = 250;;) {
            charge(0xACD0, 44);
            cpu_set_a3(beam);
            BonusSpark(beam + BEAM_AT);
            for (uint32_t i = 1; i < 4; i++) {
                charge(0xACD8 + 2 * i, 20);
                BonusSpark(beam + BEAM_AT + 4 * i);
            }
            charge(0xACE0, 24);
            if (!--left)
                break;
            charge(0xACE4, -4 + 20);
            bool expired = ObjectStep();
            charge(0xACE8, 12);
            if (expired) {
                before = -4;
                break;
            }
        }
        charge(0xACEA, before + 8);
        beam_ends(0xACEC, 4);
    }
    charge(0xAD08, 12);
    ObjectExit();
}

/* $AE28: one half flies out of the level, faster and faster. It goes through what it hits. */
void TaskBonusHalf(void)
{
    uint32_t object = CurrentTask;
    int before = 0;
    charge(0xAE28, 48);
    wr8(object + OBJ_FRAME, 0x13);
    ObjectAnim(0xAE6E, 5);
    for (;;) {
        charge(0xAE38, 128);
        int32_t dx = (int32_t)rd32(object + OBJ_DX);
        dx += dx >> 4;
        wr32(object + OBJ_DX, (uint32_t)dx);
        wr32(object + OBJ_X, rd32(object + OBJ_X) + (uint32_t)dx);
        if (rd16(object + OBJ_X) >= 0x100)
            break;
        bool expired = shot_step(0xAE56);
        charge(0xAE62, 12);
        if (expired) {
            before = -4;
            break;
        }
    }
    shot_ends(0xAE64, before);
}

/* $AE06: a half for a place in the record, which flies that way */
static void BonusHalf(uint32_t place, int32_t dx, bool mirrored)
{
    charge(0xAE06, 60);
    uint32_t half = ObjectSpawnChildRetry(0xAE28); /* TaskBonusHalf */
    charge(0xAE12, 116);
    wr32(half + OBJ_DX, (uint32_t)dx);
    wr8(half + OBJ_FLAGS, mirrored);
    shot_place(half, place);
}

/* $ADB0: it splits, and one half flies to each side. */
void TaskBonusSpread(void)
{
    uint32_t object = CurrentTask;
    if (bonus_start(0xADB0, 0x1312)) {
        uint32_t beam = rd32(object + B_BEAM);
        charge(0xADC2, 24);
        PlaySfx(8);
        charge(0xADC8, 92);
        cpu_set_a3(beam);
        wr16(beam + BEAM_DX, 48);
        wr16(beam + BEAM_DY, 24);
        BonusHalf(beam + BEAM_AT, 0x4000, true);
        charge(0xADE6, 36);
        BonusHalf(beam + BEAM_AT + 4, -0x4000, false);
        beam_ends(0xADEE, 2);
    }
    charge(0xAE02, 12);
    ObjectExit();
}

/* $A92A: a ball that jumps away from the player */
void TaskBonusBall(void)
{
    uint32_t object = CurrentTask;
    if (bonus_start(0xA92A, 0x1303)) {
        bool expired;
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
        sink(0xAF90, -4);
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

/* $B0B4: a player who touches them gets them, and then they're over. */
static void PointsTaken(void)
{
    uint32_t object = CurrentTask;
    charge(0xB0B4, 28);
    uint32_t player = PlayerNear(10, 8);
    charge(0xB0BC, 12);
    if (player) {
        charge(0xB0BE, -4 + 48);
        wr32(object + OBJ_RECORD, player);
        ScorePopup(rd16(object + B_POINTS));
        charge(0xB0CA, 24);
        PlaySfx(12);
        charge(0xB0D0, 20);
        ObjectExpire();
    }
    charge(0xB0D4, 16);
}

/* $B03E: what an enemy leaves that a bonus has hit: 500 points, 1,000, 2,000, 3,000, and 4,000 for
   all others in the level. They go up first, and on the way a player gets them again in each tick,
   because only the loop after that looks whether they're over. */
void TaskBonusPoints(void)
{
    uint32_t object = CurrentTask;
    charge(0xB03E, 44);
    wr16(BonusesOut, (uint16_t)(rd16(BonusesOut) + 1));
    ObjectWatch(ShotEpoch);
    charge(0xB04A, 32);
    uint16_t n = rd16(PointsCount);
    if (n < 4) {
        charge(0xB054, -4 + 16);
        wr16(PointsCount, (uint16_t)(n + 1));
    }
    charge(0xB058, 84);
    wr16(object + B_POINTS, rd16(PointsTable + 2u * n));
    wr16(object + OBJ_FRAME, (uint16_t)(0x1007 + n));
    for (uint16_t left = 16; left; left--) {
        charge(0xB074, 56);
        wr16(object + OBJ_Y, (uint16_t)(obj_y() - (left >> 2)));
        PointsTaken();
        charge(0xB07E, 20);
        ObjectStep();
        charge(0xB082, 24);
    }
    charge(0xB086, -4 + 8);
    bool expired;
    do {
        charge(0xB088, 20);
        PointsTaken();
        sink(0xB08A, 0);
        charge(0xB0A6, 20);
        expired = ObjectStep();
        charge(0xB0AA, 12);
    } while (!expired);
    charge(0xB0AC, -4 + 28);
    wr16(BonusesOut, (uint16_t)(rd16(BonusesOut) - 1));
    ObjectExit();
}
