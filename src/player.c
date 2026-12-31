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

static int16_t obj_x(void) { return (int16_t)rd16(CurrentTask + OBJ_X); }
static int16_t obj_y(void) { return (int16_t)rd16(CurrentTask + OBJ_Y); }
static void set_flags(uint8_t bits)
{
    wr8(CurrentTask + OBJ_FLAGS, rd8(CurrentTask + OBJ_FLAGS) | bits);
}
static void clear_flags(uint8_t bits)
{
    wr8(CurrentTask + OBJ_FLAGS, (uint8_t)(rd8(CurrentTask + OBJ_FLAGS) & ~bits));
}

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

/* A row of LadderMap or FloorMap, and whether it has something at x. The original's btst looks at a
   long word, so to the left and right of the level it finds what's in the upper half, and for the
   object's own column that's something left there. PlayerTerrain keeps it in the level, and no lift
   is near an edge. Only PlayerDie takes it out, for the last round of an object that's over: what
   it finds there changes some cycles, and a move that nobody sees. */
static uint32_t row_at(uint32_t map, int16_t y) { return rd16(map + 2 * (uint32_t)(y >> 4)); }
static bool at_column(uint32_t row, int16_t x) { return row >> (x >> 4 & 31) & 1; }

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
