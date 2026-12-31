/* The players' objects, from the Amiga port's src/player.c. */
#include "game.h"

/* Its input, which goes with it from one routine to the next: PlayerTerrain takes out what the
   level doesn't allow, and puts FALL in. */
#define UP 0x01
#define LEFT 0x02
#define DOWN 0x04
#define RIGHT 0x08
#define FALL 0x10
#define FIRE 0x80

/* The object's player, in A4 too. */
static uint32_t record(void)
{
    uint32_t player = rd32(CurrentTask + OBJ_RECORD);
    cpu_set_a4(player);
    return player;
}

/* $A594 */
uint8_t PlayerInput(void)
{
    if (ORIGINAL(0xA594))
        return (uint8_t)cpu_reg(D7);
    charge(0xA594, 44);
    return rd8(record() + P_INPUT);
}

/* $A3CC: picks the flower at the object's feet that's in the column of x. */
static void FlowerPick(int16_t x)
{
    uint32_t object = CurrentTask;
    charge(0xA3CC, 36);
    uint16_t col = (uint16_t)(x >> 4);
    if (col >= 16) {
        charge(0xA464, 16);
        return;
    }
    charge(0xA3D6, 28);
    int16_t feet = (int16_t)(obj_y() + 8);
    if (feet < 0) {
        charge(0xA464, 16);
        return;
    }
    charge(0xA3E0, 60);
    uint16_t row = (uint16_t)(feet >> 4), flowers = rd16(FlowerMap + 2 * row);
    if (!(flowers >> col & 1)) {
        charge(0xA464, 16);
        return;
    }
    charge(0xA3EE, -4 + 64);
    wr16(FlowerMap + 2 * row, (uint16_t)(flowers & ~(1 << col)));
    TileDraw(col, row, -1, true);
    charge(0xA3FE, 164);
    uint16_t was_x = rd16(object + OBJ_X), was_y = rd16(object + OBJ_Y);
    wr16(object + OBJ_X, (uint16_t)(col * 16 + 8)); /* that's where the popup is */
    wr16(object + OBJ_Y, (uint16_t)(row * 16 + 8));
    uint32_t player = record();
    uint16_t combo = rd16(player + P_COMBO);
    if (combo < 4) {
        charge(0xA428, -4 + 16);
        wr16(player + P_COMBO, (uint16_t)(combo + 1));
    }
    charge(0xA42C, (28 + 2 * combo + 3) & ~3);
    ScorePopup((uint16_t)(50 << combo));
    charge(0xA434, 60);
    wr16(object + OBJ_Y, was_y);
    wr16(object + OBJ_X, was_x);
    uint16_t left = (uint16_t)(rd16(FlowerCount) - 1);
    wr16(FlowerCount, left);
    if (!left) {
        charge(0xA442, -4 + 40);
        SpawnTaskVbl(0, 0x116, 0xA466); /* TaskFlowersAll */
    }
    charge(0xA450, 36);
    uint16_t frame = rd16(FrameCount + 2);
    if (frame != rd16(FlowerSfxFrame)) {
        charge(0xA45A, -4 + 36);
        wr16(FlowerSfxFrame, frame);
        PlaySfx(2);
    }
    charge(0xA464, 16);
}

/* $A3B8: where it is, and 12 pixels to its left and right */
static void PlayerFlowers(void)
{
    charge(0xA3B8, 32);
    FlowerPick(obj_x());
    charge(0xA3BE, 36);
    FlowerPick((int16_t)(obj_x() - 12));
    charge(0xA3C6, 16);
    FlowerPick((int16_t)(obj_x() + 12));
}

/* $B30A: a frame, on a lift if there's one. It flashes, less and less often, until P_FLASH is below
   32, and enemies can touch it from 0 on. */
bool PlayerStep(void)
{
    if (ORIGINAL(0xB30A))
        return !(cpu_reg(SR) & Z);
    charge(0xB30A, 20);
    ObjectOnLift();
    charge(0xB30E, 40);
    uint32_t player = record();
    if (!rd8(player + P_DYING)) {
        charge(0xB318, -4 + 40);
        wr16(player + P_X, rd16(CurrentTask + OBJ_X));
        wr16(player + P_Y, rd16(CurrentTask + OBJ_Y));
    }
    charge(0xB324, 24);
    uint16_t flash = rd16(player + P_FLASH);
    bool toggle = false, shown = false;
    if (!flash) {
        charge(0xB35A, 16);
        wr8(player + P_HIT, 0xFF);
        shown = true;
    } else {
        charge(0xB32A, -4 + 52);
        wr16(player + P_FLASH, (uint16_t)(flash - 1));
        if (flash >> 5 == 1) {
            charge(0xB34C, 8);
            toggle = !(flash & 3);
        } else {
            charge(0xB336, -4 + 16);
            if (flash >> 5 == 2) {
                charge(0xB346, 20);
                toggle = !(flash & 1);
            } else {
                charge(0xB33A, -4 + 16);
                if (flash >> 5 == 3) {
                    charge(0xB340, 24);
                    toggle = !rd8(FrameSkip);
                } else {
                    charge(0xB33E, -4 + 12);
                    shown = true;
                }
            }
        }
        if (!shown)
            charge(0xB350, 12);
    }
    if (shown) {
        charge(0xB35E, 20);
        clear_flags(4);
    } else if (toggle) {
        charge(0xB352, -4 + 32);
        wr8(CurrentTask + OBJ_FLAGS, rd8(CurrentTask + OBJ_FLAGS) ^ 4);
    }
    charge(0xB364, 20);
    PlayerFlowers();
    charge(0xB368, 12);
    return ObjectStep();
}

/* $B4BC: a cloud, in place of the player */
static void PlayerAppear(void)
{
    charge(0xB4BC, 64);
    uint8_t bank = rd8(CurrentTask + OBJ_FRAME);
    wr8(CurrentTask + OBJ_FRAME, 0x12);
    ObjectAnim(0xB4DC, 6);
    charge(0xB4D0, 24);
    ObjectSteps(18);
    charge(0xB4D6, 32);
    wr8(CurrentTask + OBJ_FRAME, bank);
}

/* $B3C4: whether the object is at x, y, up to 8 pixels to the side. If it's at that height, x is
   something else afterwards. */
static bool PairEndHere(uint16_t *x, uint16_t y)
{
    bool here = false;
    charge(0xB3C4, 24);
    if (y == (uint16_t)obj_y()) {
        charge(0xB3CA, -4 + 24);
        int16_t off = (int16_t)(*x - obj_x());
        if (off < 0) {
            charge(0xB3D0, -4 + 4);
            off = (int16_t)-off;
        }
        charge(0xB3D2, 16);
        *x = (uint16_t)(off - 8);
        here = (uint16_t)off <= 8;
    }
    if (here) {
        charge(0xB3D6, -4 + 4);
        charge(0xB3D8, 16);
    } else {
        charge(0xB3DA, 20);
    }
    return here;
}

/* $B3B8: whether the object is at an end of the pair. Then to has the other end, but for the
   original's mistake: at the same height, the end that it looks at first has another X by then. */
static bool CellPairHere(uint32_t pair, uint16_t to[2])
{
    uint16_t x = rd16(pair), y = rd16(pair + 2), x2 = rd16(pair + 4), y2 = rd16(pair + 6);
    charge(0xB3B8, 48);
    bool here = PairEndHere(&x2, y2);
    charge(0xB3BE, 12);
    if (here) {
        charge(0xB3D8, 16);
        to[0] = x, to[1] = y;
        return true;
    }
    charge(0xB3C0, -4 + 16);
    to[0] = x2, to[1] = y2;
    return PairEndHere(&x, y);
}

/* A row of LadderMap or FloorMap, and whether it has something at x. The original's btst looks at a
   long word, so to the left and right of the level it finds what's in the upper half, and for the
   object's own column that's something left there. PlayerTerrain keeps it in the level, and no lift
   is near an edge. Only PlayerDie takes it out, for the last round of an object that's over: what
   it finds there changes some cycles, and a move that nobody sees. */
static uint32_t row_at(uint32_t map, int16_t y) { return rd16(map + 2 * (uint32_t)(y >> 4)); }
static bool at_column(uint32_t row, int16_t x) { return row >> (x >> 4 & 31) & 1; }

/* --- Ladders --- */

/* Its bit in LadderMap, and which row is the middle one of its three */
#define LADDER_BIT 0x16C
#define LADDER_ROW 0x170

/* $B18A: it's there until its player has another one, or none, and crumbles then. If there's a
   ladder already, nothing happens. */
static void LadderRun(uint32_t anim)
{
    uint32_t object = CurrentTask;
    charge(0xB18A, 24);
    ObjectAnim(anim, 2);
    charge(0xB190, 164);
    uint32_t bit = 1u << (obj_x() >> 4 & 31), row = LadderMap + 2 * (uint32_t)(obj_y() >> 4);
    uint16_t cell = (uint16_t)bit;
    wr32(object + LADDER_BIT, bit);
    wr32(object + LADDER_ROW, row);
    if (!(rd16(row + 2) & cell)) {
        charge(0xB1BA, -4 + 100);
        for (uint32_t at = row - 2; at <= row + 2; at += 2)
            wr16(at, rd16(at) | cell);
        uint32_t ladders = record() + P_LADDERS;
        wr16(ladders, (uint16_t)(rd16(ladders) + 1));
        ObjectWatch(ladders);
        charge(0xB1D2, 60);
        set_flags(2);
        wr8(object + OBJ_FRAME, 0x11);
        PlaySfx(4);
        charge(0xB1E4, 24);
        ObjectSteps(10);
        charge(0xB1EA, 20);
        ObjectAnimStop();
        charge(0xB1EE, 56);
        wr8(object + OBJ_FRAME + 1, rd8(record() + P_LADDER_FRAME));
        ObjectStepUntil();
        charge(0xB1FC, 104);
        for (uint32_t at = row - 2; at <= row + 2; at += 2)
            wr16(at, (uint16_t)(rd16(at) & ~cell));
        if (rd8(InGame)) {
            charge(0xB214, -4 + 20);
            ObjectRewatch();
            charge(0xB218, 32);
            ObjectAnim(0xB17A, 1);
            charge(0xB222, 20);
            ObjectStepUntil();
        }
    }
    charge(0xB226, 12);
    ObjectExit();
}

/* $B180 */
void TaskLadderDown(void)
{
    charge(0xB180, 20);
    LadderRun(0xB174);
}

/* $B186 */
void TaskLadder(void)
{
    charge(0xB186, 8);
    LadderRun(0xB16E);
}

/* $B6B8: a ladder, up from the floor or down from it. in has fire with up or down. */
static void PlayerLadderBuild(uint8_t in)
{
    uint32_t player = record();
    int16_t x = obj_x(), y = obj_y();
    charge(0xB6B8, 24);
    if (rd8(player + P_BUSY)) {
        charge(0xB720, 16);
        return;
    }
    charge(0xB6C0, 28);
    if (y & 15) {
        charge(0xB720, 16);
        return;
    }
    charge(0xB6C8, -4 + 96);
    if (!at_column(row_at(FloorMap, (int16_t)(y + 16)), x)) {
        charge(0xB720, 16);
        return;
    }
    charge(0xB6E0, 64);
    x = (int16_t)((x & ~15) + 8);
    y = (int16_t)((y + 8) & ~15);
    if (in & DOWN) {
        charge(0xB722, 20);
        if (y >= 160) {
            charge(0xB720, 16);
            return;
        }
        charge(0xB728, -4 + 72);
        wr8(player + P_BUSY, 0xFF);
        uint32_t object = ObjectSpawnChildRetry(0xB180); /* TaskLadderDown */
        charge(0xB73E, 48);
        wr16(object + OBJ_Y, (uint16_t)(y + 40));
        wr16(object + OBJ_X, (uint16_t)x);
        return;
    }
    charge(0xB6F8, 20);
    if (in & UP) {
        charge(0xB6FE, 20);
        if (y > 32) {
            charge(0xB704, -4 + 68);
            wr8(player + P_BUSY, 0xFF);
            uint32_t object = ObjectSpawnChildRetry(0xB186); /* TaskLadder */
            charge(0xB718, 32);
            wr16(object + OBJ_Y, (uint16_t)(y - 8));
            wr16(object + OBJ_X, (uint16_t)x);
        }
    }
    charge(0xB720, 16);
}

/* --- Points --- */

#define PopupPoints 0xB156u /* those that have a frame, from $11 on, and 0 */
#define POPUP_POINTS 0x16C

/* $B10E: points, where the player has got them. They're gone at once if they have no frame. */
void TaskScorePopup(void)
{
    uint32_t object = CurrentTask, at = PopupPoints;
    charge(0xB10E, 28);
    ObjectWatch(ObjectEpoch);
    charge(0xB116, 24);
    uint16_t points = rd16(object + POPUP_POINTS), value;
    uint8_t frame = 0x10;
    int before = 0;
    do {
        frame++;
        value = rd16(at);
        at += 2;
        charge(0xB120, 24);
        if (!value)
            break;
        charge(0xB126, -4 + 16);
    } while (value != points);
    if (value) {
        charge(0xB12A, -4 + 76);
        wr8(object + OBJ_FRAME + 1, frame);
        set_flags(2);
        wr16(object + TASK_PRIO, 0);
        wr8(object + OBJ_FRAME, 0x10);
        for (int n = 24; n; n--) {
            charge(0xB142, 20);
            ObjectStep();
            charge(0xB146, 20);
            ObjectStep();
            charge(0xB14A, 40);
            wr16(object + OBJ_Y, (uint16_t)(obj_y() - 1));
        }
        before = -4;
    }
    charge(0xB152, before + 12);
    ObjectExit();
}

/* $B0E0: the player of the running object gets points. */
void ScorePopup(uint16_t points)
{
    if (ORIGINAL(0xB0E0, D0, points))
        return;
    charge(0xB0E0, 36);
    uint32_t popup = ObjectSpawnChildRetry(0xB10E); /* TaskScorePopup */
    charge(0xB0EA, 28);
    charge(0xB0F0, -4 + 100);
    wr16(popup + OBJ_X, (uint16_t)obj_x());
    wr16(popup + OBJ_Y, (uint16_t)obj_y());
    wr16(popup + POPUP_POINTS, points);
    uint32_t score = record() + P_SCORE;
    wr32(score, rd32(score) + (uint32_t)(int16_t)points);
    charge(0xB10C, 16);
}

/* --- The rod --- */

/* $B2F8: so many frames, or until it has expired */
static void PlayerSteps(uint16_t n)
{
    bool expired = false;
    charge(0xB2F8, 20);
    for (int before = 0;; before = -4) {
        charge(0xB300, before + 24);
        if (!n--)
            break;
        charge(0xB2FC, 20);
        expired = PlayerStep();
        charge(0xB2FE, 12);
        if (expired)
            break;
    }
    charge(0xB304, expired ? 20 : -4 + 20);
    ObjectExpired();
}

/* $A60C: the end of the rod, until its animation is over */
void TaskRodTip(void)
{
    charge(0xA60C, 32);
    ObjectAnim(0xA62A, 2);
    charge(0xA616, 56);
    set_flags(2);
    wr8(CurrentTask + OBJ_FRAME, 0x12);
    ObjectStepUntil();
    charge(0xA626, 12);
    ObjectExit();
}

/* $A59E: what's around an enemy on the rod, in front of the player until the enemy moves on */
void TaskCarried(void)
{
    uint32_t object = CurrentTask;
    charge(0xA59E, 32);
    ObjectAnim(0xA608, 2);
    charge(0xA5A8, 88);
    set_flags(2);
    wr8(object + OBJ_FRAME, 0x12);
    uint32_t player = record();
    uint16_t x = rd16(player + P_CARRY);
    if ((int16_t)(x - obj_x()) < 0) {
        charge(0xA5C2, -4 + 52);
        clear_flags(1);
        wr16(object + OBJ_X, (uint16_t)(obj_x() - 32));
    } else {
        charge(0xA5D0, 40);
        set_flags(1);
        wr16(object + OBJ_X, (uint16_t)(obj_x() + 32));
    }
    charge(0xA5DC, 32);
    wr16(object + OBJ_Y, (uint16_t)(obj_y() + 7));
    for (;;) {
        charge(0xA5E4, 20);
        bool expired = ObjectStep();
        charge(0xA5E8, 12);
        if (expired)
            break;
        charge(0xA5EA, -4 + 68);
        player = record();
        wr16(object + OBJ_Y, (uint16_t)(rd16(player + P_Y) + 7));
        uint16_t now = rd16(player + P_CARRY);
        int before = 0;
        if (now) {
            charge(0xA5FE, -4 + 20);
            if (now == x)
                continue;
            before = -4;
        }
        charge(0xA602, before + 8);
        break;
    }
    charge(0xA604, 12);
    ObjectExit();
}

#define SmashSwingLeft 0xB690u /* where the enemy is in each of four steps, from the player */
#define SmashSwingRight 0xB6A0u
#define TASK_CARRIED 0xA59Eu /* what's around an enemy on the rod */

/* $B5EC: swings what's on the rod over to the other side, once each time that fire is pressed. It
   can get lost on the way. */
static void PlayerSmash(void)
{
    uint32_t player = record();
    charge(0xB5EC, 24);
    if (rd8(player + P_BUSY)) {
        charge(0xB68E, 16);
        return;
    }
    charge(0xB5F4, 64);
    wr8(player + P_BUSY, 0xFF);
    wr16(player + P_COMBO, 0);
    ObjectAnim(0xB6B0, 2);
    charge(0xB606, 36);
    uint32_t swing = SmashSwingLeft;
    if (rd8(CurrentTask + OBJ_FLAGS) & 1) {
        charge(0xB612, -4 + 8);
        swing = SmashSwingRight;
    }
    charge(0xB616, 12);
    int before = -4;
    for (int n = 4; n; n--, swing += 4) {
        charge(0xB61A, 112);
        player = record();
        wr16(player + P_CARRY, (uint16_t)(rd16(player + P_X) + rd16(swing)));
        wr16(player + P_CARRY + 2, (uint16_t)(rd16(player + P_Y) + rd16(swing + 2)));
        PlayerStep();
        charge(0xB638, 20);
        PlayerStep();
        charge(0xB63C, 56);
        if (!rd32(record() + P_CARRY)) {
            before = 0;
            break;
        }
        charge(0xB648, -4 + 24);
    }
    charge(0xB64C, before + 52);
    wr8(player + P_SWING, 0xFF);
    if (rd32(player + P_CARRY)) {
        charge(0xB658, -4 + 52);
        wr8(record() + P_SMASH, 0xFF);
        PlayerStep();
        /* The original means the player, but it has waited since A4 was that. So P_SMASH usually
           stays, and something else is cleared. */
        charge(0xB664, 36);
        wr8(cpu_reg(A4) + P_SMASH, 0);
        PlayerStep();
        charge(0xB66C, 20);
        PlayerStep();
        charge(0xB670, 20);
        PlayerStep();
    }
    charge(0xB674, 40);
    wr8(CurrentTask + OBJ_FLAGS, rd8(CurrentTask + OBJ_FLAGS) ^ 1);
    PlayerStep();
    charge(0xB67E, 28);
    ObjectSpawnChildRetry(TASK_CARRIED);
    charge(0xB686, 32);
    wr8(record() + P_SWING, 0);
    charge(0xB68E, 16);
}

/* $B594: an enemy is on the rod, until the player goes somewhere, falls or dies. It returns what
   the next block takes less. */
static int hold(void)
{
    for (;;) {
        charge(0xB594, 20);
        bool expired = PlayerStep();
        uint32_t player = record();
        charge(0xB598, 28);
        if (expired)
            return 0;
        charge(0xB59E, -4 + 28);
        if (!rd32(player + P_CARRY))
            return 0;
        charge(0xB5A4, -4 + 44);
        wr16(player + P_CARRY + 2, (uint16_t)obj_y());
        if (rd8(player + P_DYING))
            return 0;
        charge(0xB5B0, -4 + 20);
        /* The original has anything in D7. Only the time depends on that (ADR 0005). */
        bool falls = PlayerTerrain(0) & FALL;
        charge(0xB5B4, 20);
        if (falls)
            return 0;
        charge(0xB5BA, 20);
        uint8_t in = PlayerInput();
        charge(0xB5BE, 12);
        if (in & FIRE) {
            charge(0xB5C0, -4 + 20);
            PlayerSmash();
            charge(0xB5C4, 12);
            continue;
        }
        charge(0xB5C6, 36);
        wr8(player + P_BUSY, 0);
        if (in & (UP | LEFT | DOWN | RIGHT))
            return -4;
    }
}

/* $B4E8: from a floor, a ladder or a lift. An enemy that it catches takes P_HOLD away. */
static void PlayerRod(void)
{
    uint32_t object = CurrentTask, player = record();
    int before = 0;
    charge(0xB4E8, 24);
    if (rd8(player + P_BUSY)) {
        charge(0xB5E4, 16);
        return;
    }
    charge(0xB4F0, 24);
    if (!rd8(object + OBJ_ON_LIFT)) {
        int16_t below = (int16_t)(obj_y() + 16);
        charge(0xB4F6, -4 + 112);
        if (!at_column(row_at(FloorMap, below) | row_at(LadderMap, below), obj_x())) {
            charge(0xB5E4, 16);
            return;
        }
        before = 4;
    }
    charge(0xB514, before + 48);
    wr8(player + P_BUSY, 0xFF);
    ObjectAnim(0xB5E6, 4);
    charge(0xB522, 24);
    PlayerSteps(6);
    charge(0xB528, 28);
    bool right = rd8(object + OBJ_FLAGS) & 1;
    charge(right ? 0xB54A : 0xB530, right ? 28 : -4 + 28);
    uint32_t tip = ObjectSpawnChildRetry(0xA60C); /* TaskRodTip */
    charge(right ? 0xB552 : 0xB538, right ? 56 : 68);
    wr8(tip + OBJ_FLAGS, (uint8_t)((rd8(tip + OBJ_FLAGS) & ~1) | right));
    wr16(tip + OBJ_X, (uint16_t)(rd16(tip + OBJ_X) + (right ? 32 : -32)));
    wr16(tip + OBJ_Y, (uint16_t)(rd16(tip + OBJ_Y) + 7));
    charge(0xB562, 96);
    player = record();
    wr16(player + P_HOLD, rd16(tip + OBJ_X));
    wr16(player + P_HOLD + 2, (uint16_t)(rd16(tip + OBJ_Y) - 7));
    PlaySfx(0);
    charge(0xB57C, 24);
    PlayerSteps(6);
    charge(0xB582, 44);
    before = 0;
    if (!rd32(record() + P_HOLD)) {
        charge(0xB58C, -4 + 28);
        ObjectSpawnChildRetry(TASK_CARRIED);
        before = hold();
    }
    charge(0xB5D0, before + 96);
    player = record();
    wr8(player + P_BUSY, 0xFF);
    wr8(player + P_SMASH, 0);
    wr32(player + P_HOLD, 0);
    wr32(player + P_CARRY, 0);
    charge(0xB5E4, 16);
}

/* --- The ends of a life --- */

#define DieBounce 0xB464u /* how far it goes down in each tick, up to a $64 */

/* $B430: 2 pixels on, up to the side of the level */
static void PlayerFlyStep(void)
{
    bool right = rd8(CurrentTask + OBJ_FLAGS) & 1;
    charge(0xB430, 28);
    if (right)
        charge(0xB44A, 44);
    else
        charge(0xB438, -4 + 44);
    int16_t x = (int16_t)(obj_x() + (right ? 2 : -2));
    wr16(CurrentTask + OBJ_X, (uint16_t)x);
    if (right ? x >= 0x108 : x <= -8) {
        ObjectExpire();
        return;
    }
    charge(right ? 0xB458 : 0xB446, 12);
    ObjectStep();
}

/* $B3DE: an enemy has touched it. After a while, it flies out of the level. */
static void PlayerDie(void)
{
    uint32_t player = record(), at = DieBounce;
    charge(0xB3DE, 100);
    wr8(player + P_HIT, 0);
    wr16(player + P_LADDERS, (uint16_t)(rd16(player + P_LADDERS) + 1));
    set_flags(2);
    ObjectAnim(0xB45C, 8);
    charge(0xB3FA, 24);
    ObjectSteps(32);
    charge(0xB400, 32);
    ObjectAnim(0xB461, 3);
    charge(0xB40A, 8);
    bool expired;
    do {
        uint8_t dy = rd8(at++);
        charge(0xB40E, 28);
        if (dy == 0x64) {
            charge(0xB416, -4 + 16);
            at = DieBounce;
            dy = rd8(at++);
        }
        charge(0xB41C, 52);
        wr16(CurrentTask + OBJ_Y, (uint16_t)(obj_y() + (int8_t)dy));
        PlayerFlyStep();
        charge(0xB426, 20);
        expired = ObjectExpired();
        charge(0xB42A, 24);
    } while (!expired);
    charge(0xB42E, -4 + 16);
}

/* $B486: the level is over. It vanishes, and its life is back for the next one. */
static void PlayerLevelOver(void)
{
    charge(0xB486, 52);
    clear_flags(4);
    ObjectAnim(0xB4B4, 6);
    charge(0xB496, 24);
    ObjectSteps(24);
    charge(0xB49C, 36);
    wr8(CurrentTask + OBJ_FRAME, 0x12);
    ObjectStepUntil();
    charge(0xB4A6, 64);
    uint32_t player = record();
    wr16(player + P_LIVES, (uint16_t)(rd16(player + P_LIVES) + 1));
    wr8(player + P_OUT, 0xFF);
}

/* $B36C: fire, up at an end of a pair, and the ends of a life */
static void PlayerControl(void)
{
    charge(0xB36C, 24);
    if (rd8(LevelOver)) {
        PlayerLevelOver();
        return;
    }
    charge(0xB374, 40);
    uint32_t player = record();
    if (rd8(player + P_DYING)) {
        PlayerDie();
        return;
    }
    charge(0xB37E, -4 + 20);
    uint8_t in = PlayerInput();
    charge(0xB382, 12);
    if (in & FIRE) {
        charge(0xB4E0, 20);
        if (in & (UP | DOWN))
            PlayerLadderBuild(in);
        else
            PlayerRod();
        return;
    }
    charge(0xB386, 36);
    wr8(player + P_BUSY, 0);
    if (in & UP) {
        charge(0xB390, 28);
        bool ladder = LadderNear(0, 15);
        charge(0xB398, 12);
        if (!ladder) {
            uint16_t to[2];
            charge(0xB39A, -4 + 28);
            bool pair = CellPairHere(CellPairs, to);
            charge(0xB3A0, 12);
            if (!pair) {
                charge(0xB3A2, -4 + 28);
                pair = CellPairHere(CellPairs + 8, to);
                charge(0xB3A8, 12);
                if (pair)
                    charge(0xB3AA, -4 + 44);
            } else {
                charge(0xB3AA, 44);
            }
            if (pair) {
                wr16(CurrentTask + OBJ_X, to[0]);
                wr16(CurrentTask + OBJ_Y, to[1]);
                PlayerAppear();
            }
        }
    }
    charge(0xB3B6, 16);
}

/* $B748. Left and right at a ladder's top, up to 8 pixels below it, are up. */
uint8_t PlayerTerrain(uint8_t in)
{
    if (ORIGINAL(0xB748, D7, in))
        return (uint8_t)cpu_reg(D7);
    int16_t x = obj_x(), y = obj_y(), feet = (int16_t)(y + 15), below = (int16_t)(y + 16);
    charge(0xB748, 24);
    if (rd8(CurrentTask + OBJ_ON_LIFT)) {
        charge(0xB810, 120);
        in &= (uint8_t)~(FALL | DOWN);
        if (!at_column(row_at(LadderMap, feet), x)) {
            charge(0xB830, 12);
            in &= (uint8_t)~UP;
        }
        charge(0xB834, 16);
        return in;
    }
    charge(0xB750, 112);
    in &= (uint8_t)~FALL;
    uint32_t floor = row_at(FloorMap, feet);
    if (in & (LEFT | RIGHT)) {
        charge(0xB76E, -4 + 36);
        if ((y & 15) <= 8) {
            charge(0xB77A, -4 + 36);
            if (at_column(row_at(LadderMap, feet) & floor, x)) {
                charge(0xB784, 20);
                in = (uint8_t)((in | UP) & ~(LEFT | RIGHT));
            }
        }
    }
    charge(0xB78C, 68);
    if (!at_column(row_at(LadderMap, below), x)) {
        charge(0xB79E, 48);
        in &= (uint8_t)~DOWN;
        if ((uint16_t)(below >> 4 << 1) < 26) {
            charge(0xB7AC, -4 + 24);
            if (at_column((uint16_t)~row_at(FloorMap, below) | floor, x)) {
                charge(0xB7B4, 12);
                in |= FALL;
            }
        }
    }
    charge(0xB7B8, 68);
    if (!at_column(row_at(LadderMap, feet), x)) {
        charge(0xB7CA, 12);
        in &= (uint8_t)~UP;
    }
    charge(0xB7CE, 16);
    if (!at_column(floor, x)) {
        charge(0xB7D2, 64);
        if (at_column(floor, (int16_t)(x - 6))) {
            charge(0xB7E2, 12);
            in &= (uint8_t)~LEFT;
        }
        charge(0xB7E6, 48);
        if (at_column(floor, (int16_t)(x + 6))) {
            charge(0xB7F2, 12);
            in &= (uint8_t)~RIGHT;
        }
    }
    charge(0xB7F6, 32);
    if (x < 6) {
        charge(0xB800, -4 + 12);
        in &= (uint8_t)~LEFT;
    }
    charge(0xB804, 20);
    if (x > 250) {
        charge(0xB80A, -4 + 12);
        in &= (uint8_t)~RIGHT;
    }
    charge(0xB80E, 16);
    return in;
}

/* A step of OBJ_DX along a coordinate, and what it does on the way. */
static void move(uint32_t field, bool ahead, uint16_t way)
{
    uint32_t object = CurrentTask, d = rd32(object + OBJ_DX), at = rd32(object + field);
    wr16(object + OBJ_WAY, way);
    wr32(object + field, ahead ? at + d : at - d);
}

/* $B84C to the left, and $B836 to the right */
static void player_walk(bool right)
{
    charge(right ? 0xB836 : 0xB84C, right ? 88 : 76);
    move(OBJ_X, right, right ? 8 : 2);
    if (right)
        set_flags(1);
    else
        clear_flags(1);
    charge(0xB860, 36);
    if (rd32(CurrentTask + OBJ_ANIM_START) != 0xB872) {
        charge(0xB86A, 24);
        ObjectAnim(0xB872, 5);
    }
    charge(0xB870, 16);
}

/* $B8DE. Its sound comes as it starts. */
static void player_fall(uint8_t in)
{
    if (in & LEFT) {
        charge(0xB8B4, 88);
        clear_flags(1);
        move(OBJ_X, false, 0x12);
    } else {
        charge(0xB888, 20);
        if (in & RIGHT) {
            charge(0xB8CA, 76);
            set_flags(1);
            move(OBJ_X, true, 0x12);
        } else {
            charge(0xB88E, 12);
        }
    }
    charge(0xB8DE, 32);
    bool falling = rd8(CurrentTask + OBJ_FLAGS) & 8;
    set_flags(8);
    if (!falling) {
        charge(0xB8E6, -4 + 24);
        PlaySfx(3);
    }
    charge(0xB8EC, 52);
    wr8(CurrentTask + OBJ_FRAME + 1, 0x13);
    wr16(CurrentTask + OBJ_Y, (uint16_t)(obj_y() + 1));
    ObjectAnimStop();
    charge(0xB8FA, 16);
}

/* $B946 and $B936: on a ladder, where it turns to the other side every 8 pixels */
static void player_climb(bool down)
{
    charge(down ? 0xB936 : 0xB946, down ? 68 : 56);
    move(OBJ_Y, down, down ? 4 : 1);
    charge(0xB954, 36);
    wr8(CurrentTask + OBJ_FRAME + 1, 10);
    ObjectAnimStop();
    charge(0xB95E, 56);
    set_flags(1);
    if ((obj_y() + 4) & 8) {
        charge(0xB970, 20);
        clear_flags(1);
    }
    charge(0xB976, 16);
}

/* $B8FC. On a ladder it stays as it is. */
static void player_stand(void)
{
    charge(0xB8FC, 24);
    bool ladder = false;
    if (!rd8(CurrentTask + OBJ_ON_LIFT)) {
        charge(0xB902, -4 + 28);
        ladder = rd8(CurrentTask + OBJ_FRAME + 1) == 10;
    }
    if (!ladder) {
        charge(0xB90A, rd8(CurrentTask + OBJ_ON_LIFT) ? 36 : -4 + 36);
        if (rd32(CurrentTask + OBJ_ANIM_START) != 0xB91C) {
            charge(0xB914, 24);
            ObjectAnim(0xB91C, 15);
        }
    }
    charge(0xB91A, 16);
}

/* $B878: where its input takes it, and a frame */
static void PlayerMove(uint8_t in)
{
    charge(0xB878, 36);
    if (in & FALL) {
        charge(0xB882, 20);
        player_fall(in);
    } else {
        charge(0xB890, 40);
        clear_flags(8);
        if (!(in & LEFT))
            charge(0xB89C, 20);
        if (!(in & (LEFT | RIGHT)))
            charge(0xB8A2, 20);
        if (!(in & (LEFT | RIGHT | UP)))
            charge(0xB8AA, 4 + 20);
        if (in & (LEFT | RIGHT)) {
            player_walk(!(in & LEFT));
        } else if (in & (UP | DOWN)) {
            player_climb(!(in & UP));
        } else {
            charge(0xB8B2, 4 + 12);
            player_stand();
        }
    }
    PlayerStep();
}

/* $B27A: a life, which ends with its object */
void TaskPlayerObject(void)
{
    uint32_t object = CurrentTask;
    charge(0xB27A, 28);
    ObjectWatch(PlayerEpoch);
    charge(0xB282, 184);
    wr16(PlayersAlive, (uint16_t)(rd16(PlayersAlive) + 1));
    uint32_t player = record();
    wr8(player + P_DYING, 0);
    wr8(player + P_HIT, 0);
    wr8(player, 0xFF);
    wr32(player + P_X, 0); /* and P_Y */
    wr16(player + P_FLASH, 0x7F);
    wr32(object + OBJ_Y, 0xC00000);
    wr32(object + OBJ_DX, 0x10000);
    PlayerAppear();
    charge(0xB2B2, 16);
    wr16(FramesPerPicture, 2);
    bool expired;
    do {
        charge(0xB2B8, 20);
        PlayerControl();
        charge(0xB2BC, 20);
        uint8_t in = PlayerInput();
        charge(0xB2C0, 20);
        in = PlayerTerrain(in);
        charge(0xB2C4, 20);
        PlayerMove(in);
        charge(0xB2C8, 20);
        expired = ObjectExpired();
        charge(0xB2CC, 12);
    } while (!expired);
    charge(0xB2CE, -4 + 104);
    wr16(FramesPerPicture, 1);
    wr16(PlayersAlive, (uint16_t)(rd16(PlayersAlive) - 1));
    player = record();
    wr8(player + P_DEAD, 0xFF);
    wr16(player + P_LADDERS, (uint16_t)(rd16(player + P_LADDERS) + 1));
    bool end_enemies = rd8(DemoMode);
    int before = 0;
    if (!end_enemies) {
        charge(0xB2EA, -4 + 24);
        end_enemies = rd8(HurryOn);
        before = -4;
    }
    if (end_enemies) {
        charge(0xB2F0, before + 16);
        wr16(EnemyEpoch, (uint16_t)(rd16(EnemyEpoch) + 1));
    }
    charge(0xB2F4, 12);
    ObjectExit();
}
