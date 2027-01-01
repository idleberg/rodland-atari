/* The enemies, from the Amiga port's src/enemy.c. */
#include "game.h"

/* An enemy's fields, past an object's. */
#define E_SPEED 0x132  /* sixteenths of a pixel a frame */
#define E_STATE 0x134  /* what EnemyThink does with it. 4: it's on a player's rod */
#define E_TIMER 0x136  /* frames until it looks where to go */
#define E_CHARGE 0x138 /* and until it may get faster */
#define E_WAIT 0x13A
#define E_DIR 0x13C     /* 0: left, 1: up, 2: right, 3: down */
#define E_BLOCKED 0x13D /* a direction that it may not take, or $FF */
#define E_HITS 0x140    /* how many smashes it still takes */
#define E_TARGET 0x160  /* the player that it's after */
#define E_FALLING 0x168
#define E_KIND 0x16A /* its bank, when it's as it should be */
#define E_PULL 0x16C /* what bank 8 gets faster by in each tick of a dive: 16.16 */

/* $BF00 */
uint32_t PlayerOther(uint32_t player)
{
    if (ORIGINAL(0xBF00, A4, player))
        return cpu_reg(A4);
    charge(0xBF00, 28);
    uint32_t other = Player1;
    if (player == Player1) {
        charge(0xBF0A, 8);
        other = Player2;
    }
    charge(0xBF0E, 20);
    if (!rd8(other)) {
        charge(0xBF12, -4 + 4);
        other = player;
    }
    cpu_set_a4(other);
    charge(0xBF14, 16);
    return other;
}

/* $BEEA: any of the players who are there */
uint32_t PlayerPick(void)
{
    if (ORIGINAL(0xBEEA))
        return cpu_reg(A4);
    charge(0xBEEA, 28);
    uint32_t player = Player1;
    if (!rd8(Player1)) {
        charge(0xBEF2, -4 + 8);
        player = Player2;
    }
    charge(0xBEF6, 20);
    uint32_t random = RandomNext();
    charge(0xBEFA, 16);
    if (!(random & 0x80))
        return PlayerOther(player);
    cpu_set_a4(player);
    charge(0xBEFE, -4 + 16);
    return player;
}

/* $9608: from D to 2D frames, but D is less in each level. divu leaves its operand as it was if the
   result is too long. */
void EnemyChargeTimer(void)
{
    if (ORIGINAL(0x9608))
        return;
    charge(0x9608, 48);
    uint16_t frames = (uint16_t)((60 - rd16(LevelIndex)) * 8);
    uint32_t random = RandomNext();
    charge(0x9614, 176);
    bool fits = random / frames <= 0xFFFF;
    uint16_t more = (uint16_t)(fits ? random % frames : random >> 16);
    wr16(CurrentTask + E_CHARGE, (uint16_t)(frames + more));
}

/* $9620 */
void EnemyWaitTimer(void)
{
    if (ORIGINAL(0x9620))
        return;
    charge(0x9620, 44);
    uint16_t frames = (uint16_t)((50 - rd16(LevelIndex)) * 2);
    if (!rd8(DemoMode)) {
        charge(0x962E, -4 + 20);
        uint32_t random = RandomNext();
        charge(0x9632, 12);
        frames = (uint16_t)(frames + (random & 0x7F));
    }
    charge(0x9638, 28);
    wr16(CurrentTask + E_WAIT, frames);
}

/* $B22A: a cloud in place of the enemy, which goes where the rod does */
void EnemyAppear(void)
{
    if (ORIGINAL(0xB22A))
        return;
    uint32_t object = CurrentTask;
    charge(0xB22A, 64);
    uint8_t bank = rd8(object + OBJ_FRAME);
    wr8(object + OBJ_FRAME, 0x12);
    ObjectAnim(0xB276, 8);
    charge(0xB23E, 12);
    bool expired;
    int left = 24;
    do {
        charge(0xB242, 28);
        if (rd16(object + E_STATE) == 4) {
            charge(0xB24A, -4 + 44);
            uint32_t player = rd32(object + OBJ_RECORD);
            cpu_set_a4(player);
            if (rd32(player + P_CARRY)) {
                charge(0xB254, -4 + 40);
                wr16(object + OBJ_Y, rd16(player + P_CARRY + 2));
                wr16(object + OBJ_X, rd16(player + P_CARRY));
            }
        }
        charge(0xB260, 20);
        expired = ObjectStep();
        charge(0xB264, 12);
        if (expired)
            break;
        charge(0xB266, -4 + 24);
    } while (--left);
    charge(0xB26A, expired ? 56 : -4 + 56);
    wr8(object + OBJ_FRAME, bank);
    wr16(object + OBJ_Y, (uint16_t)(rd16(object + OBJ_Y) - 1));
}

/* $96AA: whether a or b has a cell at so far from the object, 6 pixels to its left or its right.
   btst looks at a long word, so for a column outside of the level it finds what is left in the
   upper half of D2. EnemyChooseDir gets there, 16 pixels to the left of an X of 8 or 9, and so do
   minions of the later bosses that land outside. What depends on D2 is the time, and nothing that
   can be seen (ADR 0005). C has 0 there. */
static bool cells_near(uint32_t a, uint32_t b, int16_t x, int16_t y)
{
    charge(0x96AA, 104);
    uint32_t row = (uint32_t)(((int16_t)(obj_y() + y) >> 4) * 2);
    uint32_t cells = rd16(a + row) | rd16(b + row);
    int16_t right = (int16_t)(obj_x() + x + 6), left = (int16_t)(obj_x() + x - 6);
    if (right >= 256) {
        charge(0x96C8, -4 + 8);
        right = 255;
    }
    charge(0x96CC, 16);
    if (left < 0) {
        charge(0x96D0, -4 + 4);
        left = 0;
    }
    charge(0x96D2, 48);
    bool there = cells >> (right >> 4 & 31) & 1;
    if (!there) {
        charge(0x96DA, 8);
        there = cells >> (left >> 4 & 31) & 1;
    }
    charge(0x96DC, 16);
    return there;
}

/* $9692 */
bool LadderNear(int16_t x, int16_t y)
{
    if (ORIGINAL(0x9692, D0, (uint16_t)x, D1, (uint16_t)y))
        return !(cpu_reg(SR) & Z);
    charge(0x9692, 24);
    return cells_near(LadderMap, LadderMap, x, y);
}

/* $969A */
bool FloorNear(int16_t x, int16_t y)
{
    if (ORIGINAL(0x969A, D0, (uint16_t)x, D1, (uint16_t)y))
        return !(cpu_reg(SR) & Z);
    charge(0x969A, 24);
    return cells_near(FloorMap, FloorMap, x, y);
}

/* $96A2 */
bool FloorLadderNear(int16_t x, int16_t y)
{
    if (ORIGINAL(0x96A2, D0, (uint16_t)x, D1, (uint16_t)y))
        return !(cpu_reg(SR) & Z);
    charge(0x96A2, 16);
    return cells_near(FloorMap, LadderMap, x, y);
}

/* $963E */
bool EnemyFall(void)
{
    if (ORIGINAL(0x963E))
        return !(cpu_reg(SR) & Z);
    uint32_t object = CurrentTask;
    charge(0x963E, 40);
    wr8(object + E_FALLING, 0);
    if (!rd8(object + OBJ_ON_LIFT)) {
        charge(0x9648, -4 + 28);
        if (obj_y() < 0xC0) {
            charge(0x9650, -4 + 28);
            bool falls = FloorNear(0, 15); /* it's in the floor */
            int before = 0;
            charge(0x9656, 12);
            if (!falls) {
                charge(0x9658, -4 + 28);
                falls = !FloorLadderNear(0, 16);
                before = -4;
                charge(0x965E, 12);
            }
            if (falls) {
                charge(0x9660, before + 52);
                wr16(object + OBJ_Y, (uint16_t)(obj_y() + 1));
                wr8(object + E_FALLING, 0xFF);
                return true;
            }
        }
    }
    charge(0x966C, 20);
    return false;
}

/* How far a is from b, as a word. The block at is the original's neg.w. */
static uint16_t distance(uint32_t at, uint16_t a, uint16_t b)
{
    int16_t d = (int16_t)(a - b);
    if (d < 0) {
        charge(at, -4 + 4);
        d = (int16_t)-d;
    }
    return (uint16_t)d;
}

/* $98F0: whether the object's feet are at a lift. It's the same test as in on_lift in object.c. */
static bool lift_under(uint32_t lift)
{
    cpu_set_a3(lift);
    charge(0x98F0, 20);
    if (rd8(lift)) {
        charge(0x98F4, -4 + 28);
        uint16_t top = rd16(lift + 4);
        if ((int16_t)top > 16) {
            charge(0x98FC, -4 + 36);
            uint16_t off = distance(0x9908, (uint16_t)(obj_y() + 24), top);
            charge(0x990A, 20);
            if (off < 5) {
                charge(0x9910, -4 + 28);
                off = distance(0x9918, (uint16_t)obj_x(), rd16(lift + 2));
                charge(0x991A, 20);
                if (off < 10) {
                    charge(0x9920, -4 + 4);
                    charge(0x9922, 16);
                    return true;
                }
            }
        }
    }
    charge(0x9924, 20);
    return false;
}

/* $98DC: that lift, or 0 */
static uint32_t LiftUnder(void)
{
    charge(0x98DC, 52);
    bool under = lift_under(Lifts);
    charge(0x98EA, 12);
    if (under) {
        charge(0x9922, 16);
        return Lifts;
    }
    charge(0x98EC, -4 + 8);
    return lift_under(Lifts + 6) ? Lifts + 6 : 0;
}

/* $9670: the enemies' ObjectOnLift */
static bool EnemyLifts(void)
{
    uint32_t object = CurrentTask;
    charge(0x9670, 36);
    wr8(object + OBJ_ON_LIFT, 0);
    uint32_t lift = LiftUnder();
    charge(0x9678, 12);
    if (!lift) {
        charge(0x968E, 20);
        return false;
    }
    charge(0x967A, -4 + 76);
    wr16(object + OBJ_Y, (uint16_t)(rd16(lift + 4) - 28));
    wr8(object + OBJ_ON_LIFT, 0xFF);
    return true;
}

/* The end of the next four, from at on: whether the X and Y at place are closer than dx and dy to
   the object. */
static bool within(uint32_t at, uint32_t place, uint16_t dx, uint16_t dy)
{
    charge(at, -4 + 28);
    uint16_t off = distance(at + 0x8, (uint16_t)obj_y(), rd16(place + 2));
    charge(at + 0xA, 16);
    if (off < dy) {
        charge(at + 0xE, -4 + 28);
        off = distance(at + 0x16, (uint16_t)obj_x(), rd16(place));
        charge(at + 0x18, 16);
        if (off < dx) {
            charge(at + 0x1C, -4 + 4);
            charge(at + 0x1E, 16);
            return true;
        }
    }
    charge(at + 0x20, 20);
    return false;
}

/* $9810 */
static bool holding(uint32_t player, uint16_t dx, uint16_t dy)
{
    charge(0x9810, 20);
    if (rd8(player)) {
        charge(0x9814, -4 + 28);
        if (rd32(player + P_HOLD))
            return within(0x981A, player + P_HOLD, dx, dy);
    }
    charge(0x983A, 20);
    return false;
}

/* $9852 */
static bool swinging(uint32_t player, uint16_t dx, uint16_t dy)
{
    charge(0x9852, 20);
    if (rd8(player)) {
        charge(0x9856, -4 + 24);
        if (rd8(player + P_SWING)) {
            charge(0x985C, -4 + 28);
            if (rd32(player + P_CARRY))
                return within(0x9862, player + P_CARRY, dx, dy);
        }
    }
    charge(0x9882, 20);
    return false;
}

/* $9970 */
static bool touching(uint32_t player, uint16_t dx, uint16_t dy)
{
    charge(0x9970, 24);
    if (rd8(player + P_HIT))
        return within(0x9976, player + P_X, dx, dy);
    charge(0x9996, 20);
    return false;
}

/* $99AE */
static bool is_near(uint32_t player, uint16_t dx, uint16_t dy)
{
    charge(0x99AE, 20);
    if (rd8(player))
        return within(0x99B2, player + P_X, dx, dy);
    charge(0x99D2, 20);
    return false;
}

/* The start of the four, at at: the first player that is what it asks for, or 0. A4 has the last
   one that it asked for. end is the rts for the first. */
static uint32_t first_player(uint32_t at, uint32_t end, bool (*is)(uint32_t, uint16_t, uint16_t),
                             uint16_t dx, uint16_t dy)
{
    charge(at, 52);
    cpu_set_a4(Player1);
    bool first = is(Player1, dx, dy);
    charge(at + 0xE, 12);
    if (first) {
        charge(end, 16);
        return Player1;
    }
    charge(at + 0x10, -4 + 8);
    cpu_set_a4(Player2);
    return is(Player2, dx, dy) ? Player2 : 0;
}

/* $97FC */
uint32_t PlayerHolding(uint16_t dx, uint16_t dy)
{
    if (ORIGINAL(0x97FC, D0, dx, D1, dy))
        return cpu_reg(SR) & Z ? 0 : cpu_reg(A4);
    return first_player(0x97FC, 0x9838, holding, dx, dy);
}

/* $983E: the enemy that a player swings */
static uint32_t PlayerSwinging(uint16_t dx, uint16_t dy)
{
    return first_player(0x983E, 0x9880, swinging, dx, dy);
}

/* $995C */
uint32_t PlayerTouching(uint16_t dx, uint16_t dy)
{
    if (ORIGINAL(0x995C, D0, dx, D1, dy))
        return cpu_reg(SR) & Z ? 0 : cpu_reg(A4);
    return first_player(0x995C, 0x9994, touching, dx, dy);
}

/* $999A */
uint32_t PlayerNear(uint16_t dx, uint16_t dy)
{
    if (ORIGINAL(0x999A, D0, dx, D1, dy))
        return cpu_reg(SR) & Z ? 0 : cpu_reg(A4);
    return first_player(0x999A, 0x99D0, is_near, dx, dy);
}

/* $9892: the place of a beam that's at the object, or 0. It has four. */
static uint32_t beam_at(uint32_t beam)
{
    cpu_set_a3(beam);
    charge(0x9892, 20);
    if (!rd8(beam)) {
        charge(0x98CA, 16);
        return 0;
    }
    charge(0x9896, -4 + 60);
    uint16_t dx = rd16(beam + 6), dy = rd16(beam + 8);
    for (uint32_t at = beam + 10;; at += 4) {
        bool last = at == beam + 22;
        charge(0x98AC, 24);
        uint16_t off = distance(0x98B2, (uint16_t)obj_x(), rd16(at));
        charge(0x98B4, 16);
        if (off >= dx) {
            charge(0x98CC, 20);
            if (last) {
                charge(0x98D2, 4 + 20);
                return 0;
            }
            continue;
        }
        charge(0x98B8, -4 + 24);
        off = distance(0x98BE, (uint16_t)obj_y(), rd16(at + 2));
        charge(0x98C0, 16);
        if (off < dy) {
            charge(0x98D6, 28);
            return at;
        }
        charge(0x98C4, -4 + 12);
        if (last) {
            charge(0x98C8, 4 + 4);
            charge(0x98CA, 16);
            return 0;
        }
    }
}

/* $9886 */
static uint32_t BeamOn(void)
{
    charge(0x9886, 28);
    uint32_t at = beam_at(Beams);
    charge(0x988C, 12);
    if (at) {
        charge(0x98CA, 16);
        return at;
    }
    charge(0x988E, -4 + 8);
    return beam_at(Beams + 0x1A);
}

static void set_state(uint16_t state, uint16_t frames)
{
    wr16(CurrentTask + E_STATE, state);
    wr16(CurrentTask + E_TIMER, frames);
}

/* $97D8: a beam ends it. It leaves its pieces and a bonus. */
static bool EnemyHitBeam(void)
{
    charge(0x97D8, 20);
    uint32_t at = BeamOn();
    charge(0x97DC, 12);
    if (at) {
        charge(0x97DE, -4 + 48);
        wr32(at, 0);
        ObjectSpawnChild(0xA630); /* TaskSmashPieces */
        charge(0x97E8, 28);
        ObjectSpawnChild(0xB03E); /* TaskBonusPoints */
        charge(0x97F0, 20);
        ObjectExpire();
        charge(0x97F4, 20);
        wr16(CurrentTask + E_STATE, 0);
    }
    charge(0x97FA, 16);
    return at != 0;
}

/* $96E8 and $9766: it flies up and away from the player. */
static void knock(uint32_t at, int before, uint32_t player)
{
    uint32_t object = CurrentTask;
    uint16_t way = 1;
    charge(at, before + 56);
    wr32(object + OBJ_RECORD, player);
    if ((int16_t)rd16(player + P_X) > obj_x()) {
        charge(at + 0x10, -4 + 4);
        way = (uint16_t)-1;
    }
    charge(at + 0x12, 60);
    wr16(object + OBJ_DX, way);
    wr16(object + OBJ_Y, (uint16_t)(obj_y() - 8));
    set_state(10, 50);
    charge(at + 0x26, 16);
}

/* $9710: a rod gets it. If the player is close, it's on the rod from then on. */
static bool EnemyHitHeld(void)
{
    uint32_t object = CurrentTask;
    charge(0x9710, 28);
    uint32_t player = PlayerHolding(32, 16);
    charge(0x9718, 12);
    if (!player) {
        charge(0x9764, 16);
        return false;
    }
    charge(0x971A, -4 + 68);
    wr16(object + E_CHARGE, 50);
    wr32(object + OBJ_RECORD, player);
    uint16_t off = distance(0x972E, rd16(player + P_X), (uint16_t)obj_x());
    charge(0x9730, 20);
    if (off > 56) {
        knock(0x9766, 0, player);
        return true;
    }
    charge(0x9736, -4 + 92);
    wr32(player + P_CARRY, rd32(player + P_HOLD));
    wr32(player + P_HOLD, 0);
    int16_t away = 10;
    if ((int16_t)rd16(player + P_X) > obj_x()) {
        charge(0x974C, -4 + 4);
        away = -10;
    }
    charge(0x974E, 60);
    wr16(player + P_CARRY, (uint16_t)(rd16(player + P_CARRY) + away));
    wr16(object + OBJ_X, (uint16_t)(obj_x() + away));
    ObjectSpawnChild(0x99D6); /* TaskCaughtGlow */
    charge(0x975E, 16);
    wr16(object + E_STATE, 4);
    charge(0x9764, 16);
    return true;
}

/* $96DE: another enemy, which a player swings, hits it. */
static bool EnemyHitSwung(void)
{
    charge(0x96DE, 28);
    uint32_t player = PlayerSwinging(32, 16);
    charge(0x96E6, 12);
    if (!player) {
        charge(0x970E, 16);
        return false;
    }
    knock(0x96E8, -4, player);
    return true;
}

/* $9928: a player who touches it dies, and it's glad. But not on a rod, or right after a smash. */
static bool EnemyTouch(void)
{
    uint32_t object = CurrentTask;
    charge(0x9928, 28);
    uint32_t player = PlayerTouching(14, 12);
    charge(0x992E, 12);
    if (!player) {
        charge(0x9954, 16);
        return false;
    }
    charge(0x9930, -4 + 28);
    bool held = rd16(object + E_STATE) == 5;
    if (!held) {
        charge(0x9938, -4 + 28);
        held = rd16(object + E_STATE) == 4;
    }
    if (held) {
        charge(0x9956, 32);
        wr8(player + P_DYING, 0xFF);
        return false;
    }
    charge(0x9940, -4 + 64);
    wr32(object + OBJ_RECORD, player);
    wr8(player + P_DYING, 0xFF);
    set_state(6, 84);
    charge(0x9954, 16);
    return true;
}

/* What an enemy asks for, one after the other from at on, until one of them has hit it. Each takes
   size bytes, 6 or 8, which is with a longer branch. */
typedef bool hit(void);
static hit *const Hits[] = {EnemyHitBeam, EnemyHitHeld, EnemyTouch, EnemyHitSwung};
static hit *const HitsStunned[] = {EnemyHitBeam, EnemyHitHeld, EnemyHitSwung};
static bool any_hit(uint32_t at, uint32_t size, hit *const *hits, int n)
{
    for (int i = 0; i < n; i++, at += size) {
        charge(at, i && size == 6 ? -4 + 20 : 20);
        bool is = hits[i]();
        charge(at + 4, 12);
        if (is)
            return true;
    }
    return false;
}

/* $978E: the bank that it should have, with a cloud if that's another one: its own, 15 when it's in
   a hurry, and 20 while the time to that isn't counted */
static void EnemyLook(void)
{
    uint32_t object = CurrentTask, at = 0x97D0;
    uint8_t bank = rd8(object + E_KIND);
    int cycles = 24;
    charge(0x978E, 24);
    if (!rd16(HurryOn)) { /* and HurryPaused */
        charge(0x97C6, 36);
    } else {
        charge(0x9794, -4 + 24);
        if (rd8(HurryPaused)) {
            charge(0x97B4, 28);
            bank = 20, at = 0x97BC, cycles = 28;
        } else {
            charge(0x979A, -4 + 28);
            bank = 15, at = 0x97A2, cycles = 36;
        }
    }
    if (rd8(object + OBJ_FRAME) == bank) {
        charge(0x97B2, 16);
        return;
    }
    charge(at, -4 + cycles);
    wr8(object + OBJ_FRAME, bank);
    EnemyAppear();
    if (at == 0x97A2) {
        charge(0x97AC, 16);
        wr16(object + E_SPEED, 18);
        charge(0x97B2, 16);
    }
}

/* A row of cmpi.b and beq with a bank each, whose second one is at next: whether the enemy's is one
   of them. Each takes size bytes, as in any_hit. The caller charges the first, which loads it, too.
 */
static bool bank_in(uint32_t next, uint32_t size, const uint8_t *banks, int n)
{
    uint8_t bank = rd8(CurrentTask + OBJ_FRAME);
    for (int i = 0; bank != banks[i]; next += size) {
        if (++i == n)
            return false;
        charge(next, size == 6 ? -4 + 20 : 20);
    }
    return true;
}

/* $9B9E and $9B6C, how the next four end */
static bool seen(bool is, int before)
{
    charge(is ? 0x9B9E : 0x9B6C, before + 20);
    return is;
}

/* How far a player is in front of the enemy. Behind it that's below 0, which is a large word. */
static uint16_t ahead(uint32_t at, uint32_t player)
{
    charge(at, -4 + 52);
    uint16_t off = (uint16_t)(rd16(player + P_X) - obj_x());
    if (!(rd8(CurrentTask + OBJ_FLAGS) & 1)) {
        charge(at + 0x10, -4 + 4);
        off = (uint16_t)-off;
    }
    charge(at + 0x12, 20);
    return off;
}

/* $9B4A: above it, and not far to the side */
static bool sees_above(uint32_t player)
{
    charge(0x9B4A, 24);
    if (!rd8(player + P_HIT))
        return seen(false, 0);
    charge(0x9B50, -4 + 36);
    if ((int16_t)rd16(player + P_Y) >= obj_y())
        return seen(false, 0);
    charge(0x9B5A, -4 + 36);
    uint16_t off = distance(0x9B64, rd16(player + P_X), (uint16_t)obj_x());
    charge(0x9B66, 20);
    bool is = off <= 32;
    return seen(is, is ? 0 : -4);
}

/* $9B70: in front of it, but not close, and not above */
static bool sees_below(uint32_t player)
{
    charge(0x9B70, 24);
    if (!rd8(player + P_HIT))
        return seen(false, 0);
    charge(0x9B76, -4 + 36);
    if ((int16_t)rd16(player + P_Y) < obj_y())
        return seen(false, 0);
    uint16_t off = ahead(0x9B80, player);
    if (off > 64)
        return seen(false, 0);
    charge(0x9B98, -4 + 20);
    bool is = off >= 32;
    return seen(is, is ? -4 : 0);
}

/* $9BA2: in front of it, at the same height */
static bool sees_level(uint32_t player)
{
    charge(0x9BA2, 24);
    if (!rd8(player + P_HIT))
        return seen(false, 0);
    charge(0x9BA8, -4 + 36);
    if ((int16_t)rd16(player + P_Y) != obj_y())
        return seen(false, 0);
    if (ahead(0x9BB2, player) > 64)
        return seen(false, 0);
    charge(0x9BCA, -4 + 12);
    return seen(true, 0);
}

/* $9BCC: the same, but twice as far, and not while there's a shot */
static bool sees_far(uint32_t player)
{
    charge(0x9BCC, 28);
    if (rd32(Shot))
        return seen(false, 0);
    charge(0x9BD2, -4 + 24);
    if (!rd8(player + P_HIT))
        return seen(false, 0);
    charge(0x9BD8, -4 + 36);
    if ((int16_t)rd16(player + P_Y) != obj_y())
        return seen(false, 0);
    if (ahead(0x9BE2, player) > 128)
        return seen(false, 0);
    charge(0x9BFC, 12);
    return seen(true, 0);
}

/* $9B3C: whether it sees one of the players, and then it attacks for that many ticks. at is its
   bank's part of EnemyWaitTick, and to where that goes on. */
static bool attack_if(uint32_t at, bool (*sees)(uint32_t player), uint32_t to, int cycles,
                      uint16_t frames)
{
    charge(at, 28);
    charge(0x9B3C, 24);
    cpu_set_a4(Player1);
    bool is = sees(Player1);
    charge(0x9B42, 12);
    if (is) {
        charge(0x9B0E, 16);
    } else {
        charge(0x9B44, -4 + 16);
        cpu_set_a4(Player2);
        is = sees(Player2);
    }
    charge(at + 0x8, 12);
    if (is) {
        charge(to, cycles);
        set_state(7, frames);
    } else if (at + 0xA != 0x9A94) { /* the last one is right before that */
        charge(at + 0xA, -4 + 12);
        charge(0x9A94, 20);
    } else {
        charge(0x9A94, -4 + 20);
    }
    return is;
}

/* $9A1A: once it has waited long enough, it attacks as soon as its bank's condition is there. */
static bool EnemyWaitTick(void)
{
    static const uint8_t banks[] = {3, 7, 14, 10, 13, 2};
    uint32_t object = CurrentTask;
    uint16_t wait = rd16(object + E_WAIT);
    uint8_t bank = rd8(object + OBJ_FRAME);
    charge(0x9A1A, 24);
    if (wait) {
        charge(0x9A20, -4 + 36);
        wr16(object + E_WAIT, (uint16_t)(wait - 1));
        return false;
    }
    charge(0x9A28, 32);
    if (!bank_in(0x9A32, 6, banks, sizeof banks)) {
        charge(0x9A52, 20);
        if (bank != 8) {
            charge(0x9A58, -4 + 12);
            charge(0x9A94, 20);
            return false;
        }
    }
    bool is;
    switch (bank) {
    case 10:
        return attack_if(0x9A5A, sees_above, 0x9A98, 48, 50);
    case 3:
        return attack_if(0x9A66, sees_below, 0x9A98, 48, 50);
    case 13:
        is = attack_if(0x9A72, sees_far, 0x9AA6, 64, 150);
        if (is)
            wr8(Shot, 0xFF);
        return is;
    case 7:
    case 14:
        is = attack_if(bank == 7 ? 0x9A7E : 0x9A8A, sees_level, 0x9B02, 32, 100);
        if (is)
            charge(0x9B0E, 16);
        return is;
    case 2: /* lets another one out, unless there are many already */
        charge(0x9B10, 28);
        if (rd16(LevelIndex) < 2)
            break;
        charge(0x9B1A, 56);
        wr16(object + E_WAIT, 100);
        if ((int16_t)(rd16(EnemiesLeft) + rd16(BonusesOut)) >= 6)
            break;
        charge(0x9B2E, 48);
        set_state(7, 116);
        return true;
    default: { /* 8 dives at its player, or up to it */
        charge(0x9AB8, 112);
        wr16(object + E_WAIT, 100);
        wr32(object + OBJ_DY, 0);
        uint32_t player = rd32(object + E_TARGET), pull = 0x1000;
        cpu_set_a4(player);
        clear_flags(1);
        if ((int16_t)rd16(player + P_X) > obj_x()) {
            charge(0x9AD6, -4 + 20);
            set_flags(1);
        }
        charge(0x9ADC, 48);
        int16_t y = (int16_t)rd16(player + P_Y);
        if (y == obj_y())
            break;
        charge(0x9AEC, -4 + 12);
        if (y < obj_y()) {
            charge(0x9AEE, -4 + 8);
            pull = (uint32_t)-0x1000;
        }
        charge(0x9AF0, 64);
        wr32(object + E_PULL, pull);
        set_state(7, 100);
        return true;
    }
    }
    charge(0x9A94, 20);
    return false;
}

/* $9BFE: once its time is up, or if it's the last one, it stops to get faster, if its bank does
   that. 13 does it when its shot comes back. */
static bool EnemyChargeTick(void)
{
    static const uint8_t banks[] = {4, 6, 12, 11, 9, 14, 3, 10};
    uint32_t object = CurrentTask;
    bool is = false;
    int before = 0;
    charge(0x9BFE, 28);
    if (rd8(object + OBJ_FRAME) == 13) {
        charge(0x9C6A, 28);
        uint32_t shot = rd32(Shot);
        if (shot) {
            charge(0x9C70, -4 + 24);
            uint16_t off = distance(0x9C76, (uint16_t)shot, (uint16_t)obj_y());
            charge(0x9C78, 20);
            if (off < 12) {
                charge(0x9C7E, -4 + 28);
                off = distance(0x9C86, (uint16_t)(shot >> 16), (uint16_t)obj_x());
                charge(0x9C88, 20);
                is = off < 12;
            }
        }
        if (is) {
            charge(0x9C8E, -4 + 44);
            clear_flags(1);
            if (!(rd8(Shot + 4) & 0x80)) {
                charge(0x9C9A, -4 + 32);
                set_flags(1);
            }
        }
    } else {
        charge(0x9C06, -4 + 28);
        uint16_t speed = rd16(object + E_SPEED);
        if (speed < 24) {
            charge(0x9C0E, -4 + 28);
            is = rd16(EnemiesLeft) == 1;
            if (!is) {
                charge(0x9C16, -4 + 28);
                uint16_t left = (uint16_t)(rd16(object + E_CHARGE) - 1);
                wr16(object + E_CHARGE, left);
                if (!left) {
                    charge(0x9C1C, -4 + 28);
                    is = speed < 16;
                    before = -4;
                }
            }
        }
        if (is) {
            charge(0x9C24, before + 32);
            is = bank_in(0x9C2E, 6, banks, sizeof banks);
            before = -4;
        } else {
            before = 0;
        }
    }
    if (!is) {
        charge(0x9C58, before + 20);
        return false;
    }
    charge(0x9C5C, 48);
    set_state(8, 100);
    return true;
}

/* $9E12 and $9E4E: to the right or to the left, but not to the edge of the level, and not into
   floor from outside */
static bool go_along(bool right)
{
    uint32_t at = right ? 0x9E12 : 0x9E4E;
    charge(at, 32);
    if (right ? obj_x() < 0xF0 : obj_x() > 0x10) {
        charge(at + 0xA, -4 + 28);
        bool can = FloorNear(0, 15);
        int before = 0;
        charge(at + 0x12, 12);
        if (!can) {
            charge(at + 0x14, -4 + 28);
            can = !FloorNear(right ? 16 : -16, 15);
            before = -4;
            charge(at + 0x1C, 12);
        }
        if (can) {
            charge(at + 0x1E, before + 84);
            wr8(CurrentTask + E_DIR, right ? 2 : 0);
            if (right)
                set_flags(1);
            else
                clear_flags(1);
            set_state(0, 4);
            return true;
        }
    }
    charge(0x9E4A, 20);
    return false;
}

/* $9DEC and $9DC6: down or up a ladder. Bank 8 flies. */
static bool go_ladder(bool down)
{
    uint32_t at = down ? 0x9DEC : 0x9DC6;
    charge(at, 28);
    if (rd8(CurrentTask + OBJ_FRAME) != 8) {
        charge(at + 0x8, -4 + 28);
        bool ladder = LadderNear(0, down ? 16 : 15);
        charge(at + 0x10, 12);
        if (ladder) {
            charge(at + 0x12, -4 + 64);
            wr8(CurrentTask + E_DIR, down ? 3 : 1);
            set_state(down ? 2 : 1, 4);
            return true;
        }
    }
    charge(0x9E4A, 20);
    return false;
}

/* $9DB4: a direction as in E_DIR, if it can go there */
static bool EnemyGo(uint8_t dir, int before)
{
    dir &= 3;
    charge(0x9DB4, before + 20);
    if (dir == 0)
        return go_along(false);
    charge(0x9DBC, 16);
    if (dir == 1)
        return go_ladder(false);
    charge(0x9DC0, -4 + 16);
    if (dir == 2)
        return go_along(true);
    charge(0x9DC4, -4 + 12);
    return go_ladder(true);
}

/* $9D9E: the same, but not to E_BLOCKED, and not back */
static bool EnemyTry(uint8_t dir)
{
    dir &= 3;
    charge(0x9D9E, 32);
    if (dir != rd8(CurrentTask + E_BLOCKED)) {
        charge(0x9DA8, -4 + 36);
        if (dir != (rd8(CurrentTask + E_DIR) ^ 2))
            return EnemyGo(dir, -4);
    }
    charge(0x9D9C, 16);
    return false;
}

/* $9D0C: the first way after the one that the last enemy went from here, or else back. 3 and 11
   don't leave their floor, and 15, 9 and 12 don't climb away from their player. */
static void EnemyChooseDir(uint8_t last)
{
    static const uint8_t climbers[] = {15, 9, 12};
    uint32_t object = CurrentTask;
    uint8_t bank = rd8(object + OBJ_FRAME);
    bool stays = bank == 3;
    int before = 0;
    charge(0x9D0C, 56);
    wr8(object + E_BLOCKED, 0xFF);
    if (!stays) {
        charge(0x9D1C, -4 + 20);
        stays = bank == 11;
        before = -4;
    }
    if (stays) {
        charge(0x9D22, before + 28);
        bool floor = FloorNear(16, 16);
        charge(0x9D2A, 12);
        if (!floor) {
            charge(0x9D2C, -4 + 16);
            wr8(object + E_BLOCKED, 2);
        }
        charge(0x9D32, 28);
        floor = FloorNear(-16, 16);
        charge(0x9D3A, 12);
        if (!floor) {
            charge(0x9D3C, -4 + 16);
            wr8(object + E_BLOCKED, 0);
        }
    }
    charge(0x9D40, 32);
    if (bank_in(0x9D4A, 6, climbers, sizeof climbers)) {
        charge(0x9D56, (bank == 12 ? -4 : 0) + 60); /* the last one is a bne */
        uint32_t player = rd32(object + E_TARGET);
        cpu_set_a4(player);
        int16_t y = (int16_t)rd16(player + P_Y);
        if (y != obj_y()) {
            charge(0x9D68, -4 + 12);
            if (y < obj_y())
                charge(0x9D6A, -4 + 4);
            charge(0x9D6C, 12);
            wr8(object + E_BLOCKED, y < obj_y() ? 3 : 1);
        }
    }
    bool went = false;
    for (uint32_t i = 0; i < 4 && !went; i++) {
        charge(0x9D70 + 8 * i, i ? -4 + 40 : 40);
        went = EnemyTry((uint8_t)(last + 1 + i));
        charge(0x9D76 + 8 * i, 12);
    }
    if (!went) {
        charge(0x9D90, -4 + 40);
        EnemyGo(rd8(object + E_DIR) ^ 2, 0);
    }
    charge(0x9D9A, 8);
    charge(0x9D9C, 16);
}

/* $9F74: where its player is. 3 would be above it, and 10 below. */
static int16_t EnemyTargetY(void)
{
    uint32_t object = CurrentTask, player = rd32(object + E_TARGET);
    charge(0x9F74, 68);
    cpu_set_a4(player);
    int16_t y = (int16_t)rd16(player + P_Y);
    if (rd8(object + OBJ_FRAME) == 3) {
        charge(0x9F88, -4 + 8);
        y -= 48;
    }
    charge(0x9F8C, 28);
    if (rd8(object + OBJ_FRAME) == 10) {
        charge(0x9F94, -4 + 8);
        y += 48;
    }
    charge(0x9F98, 16);
    return y;
}

/* $9E84: at its player's height, it goes there. 20 flees, and 7, 9, 15 and 5 turn back for it. */
static bool EnemyLevelWith(void)
{
    static const uint8_t banks[] = {7, 9, 15, 5, 20};
    uint32_t object = CurrentTask, player = rd32(object + E_TARGET);
    int16_t x = (int16_t)rd16(player + P_X);
    charge(0x9E84, 56);
    cpu_set_a4(player);
    if ((int16_t)rd16(player + P_Y) != obj_y()) {
        charge(0x9F08, 20);
        return false;
    }
    charge(0x9E92, -4 + 36);
    if (!bank_in(0x9E9E, 6, banks, sizeof banks)) {
        charge(0x9EB6, -4 + 28);
        if (x <= obj_x())
            return EnemyTry(0);
        charge(0x9EC0, 16);
        return EnemyTry(2);
    }
    if (rd8(object + OBJ_FRAME) == 20) {
        charge(0x9EC6, 28);
        if (x >= obj_x())
            return EnemyTry(0);
        charge(0x9ED0, 16);
        return EnemyTry(2);
    }
    charge(0x9ED6, 24);
    if (x <= obj_x())
        return go_along(false);
    charge(0x9EDE, 12);
    return go_along(true);
}

/* $9F20: whether a lift is up to 64 pixels below the object, and not farther to the side */
static bool lift_below(uint32_t lift)
{
    cpu_set_a3(lift);
    charge(0x9F20, 20);
    if (rd8(lift)) {
        charge(0x9F24, -4 + 36);
        uint16_t down = (uint16_t)(rd16(lift + 4) - obj_y());
        if (down <= 64) {
            charge(0x9F30, -4 + 28);
            int16_t off = (int16_t)distance(0x9F38, rd16(lift + 2), (uint16_t)obj_x());
            charge(0x9F3A, 16);
            if (off <= (int16_t)down) {
                charge(0x9F42, 20);
                return true;
            }
            charge(0x9F3E, -4 + 20);
            return false;
        }
    }
    charge(0x9F3E, 20);
    return false;
}

/* $9F0C: that lift, or 0 */
static uint32_t LiftBelow(void)
{
    charge(0x9F0C, 52);
    bool below = lift_below(Lifts);
    charge(0x9F1A, 12);
    if (below) {
        charge(0x9F42, 20);
        return Lifts;
    }
    charge(0x9F1C, -4 + 8);
    return lift_below(Lifts + 6) ? Lifts + 6 : 0;
}

/* $9EE2: if its player is above it, it goes to a lift. */
static bool EnemyLiftChase(void)
{
    charge(0x9EE2, 20);
    int16_t y = EnemyTargetY();
    charge(0x9EE6, 24);
    if (y >= obj_y()) {
        charge(0x9F08, 20);
        return false;
    }
    charge(0x9EEC, -4 + 20);
    uint32_t lift = LiftBelow();
    charge(0x9EEE, 12);
    if (lift) {
        charge(0x9EF0, -4 + 44);
        int16_t off = (int16_t)(obj_x() - rd16(lift + 2));
        if (off <= -16)
            return go_along(true);
        charge(0x9F00, 20);
        if (off >= 16)
            return go_along(false);
    }
    charge(0x9F08, 20);
    return false;
}

/* $9CA2: in the middle of a cell with floor below it, it looks where to go, but only 4 ticks after
   the last time. */
static void EnemyTurn(void)
{
    uint32_t object = CurrentTask;
    int left = (int16_t)rd16(object + E_TIMER) - 1;
    charge(0x9CA2, 28);
    wr16(object + E_TIMER, (uint16_t)left);
    if (left >= 0) {
        charge(0x9D0A, 16);
        return;
    }
    int16_t y = obj_y();
    charge(0x9CA8, -4 + 32);
    if (y >= 15) {
        charge(0x9CB2, -4 + 20);
        if (y <= 0xF1) {
            charge(0x9CB8, -4 + 20);
            if (y & 15) {
                charge(0x9D0A, 16);
                return;
            }
        }
    }
    charge(0x9CC0, 28);
    bool floor = FloorNear(0, 16);
    charge(0x9CC8, 12);
    if (!floor) {
        charge(0x9D0A, 16);
        return;
    }
    charge(0x9CCC, 36);
    if ((obj_x() + 8) & 14) {
        charge(0x9D0A, 16);
        return;
    }
    charge(0x9CD8, -4 + 20);
    bool went = EnemyLiftChase();
    charge(0x9CDC, 12);
    if (!went) {
        charge(0x9CDE, -4 + 20);
        went = EnemyLevelWith();
        charge(0x9CE2, 12);
    }
    /* The original writes to A0, which it has only set for the other way. Here it's from FloorNear,
       so the direction goes to the level's first row. */
    uint32_t cell = FloorMap;
    if (!went) {
        charge(0x9CE4, -4 + 116);
        cell = Trails + (uint32_t)((int16_t)(obj_x() + 8) >> 4) + ((obj_y() + 8) & 0xF0);
        EnemyChooseDir(rd8(cell));
        charge(0x9D04, 12);
    }
    charge(0x9D06, 16);
    wr8(cell, rd8(object + E_DIR));
    charge(0x9D0A, 16);
}

/* lea, cmpa.l, beq, and ObjectAnim if it's another animation than it has */
static void animate(uint32_t at, int before, uint32_t anim, uint16_t ticks)
{
    charge(at, before + 36);
    if (rd32(CurrentTask + OBJ_ANIM_START) != anim) {
        charge(at + 0xA, 24);
        ObjectAnim(anim, ticks);
    }
}

/* How far it gets in a tick, as 16.16 */
static uint32_t enemy_step(void) { return (uint32_t)rd16(CurrentTask + E_SPEED) << 12; }

/* $8EF6: on a lift, with its player not below it. Now and then it turns. */
static void enemy_rides(void)
{
    uint32_t object = CurrentTask;
    charge(0x8EF6, 28);
    if (rd8(object + OBJ_FRAME) == 15) {
        animate(0x8EFE, -4, 0x8F2F, 2);
        charge(0x8F0E, 12);
    } else {
        charge(0x8F10, 20);
        ObjectAnimStop();
        charge(0x8F14, 16);
        wr8(object + OBJ_FRAME + 1, 3);
    }
    charge(0x8F1A, 20);
    uint32_t random = RandomNext();
    charge(0x8F1E, 20);
    if (!(random & 0x7F)) {
        charge(0x8F24, -4 + 20);
        wr8(object + OBJ_FLAGS, rd8(object + OBJ_FLAGS) ^ 1);
    }
    charge(0x8F2A, 16);
}

/* $8E5A: state 0 */
static void EnemyWalk(void)
{
    uint32_t object = CurrentTask;
    charge(0x8E5A, 20);
    EnemyLook();
    if (any_hit(0x8E5E, 6, Hits, 4)) {
        charge(0x8ECE, 16);
        return;
    }
    charge(0x8E76, -4 + 20);
    bool lift = EnemyLifts();
    charge(0x8E7A, 12);
    if (lift) {
        charge(0x8E7C, -4 + 20);
        int16_t y = (int16_t)(EnemyTargetY() - 16);
        charge(0x8E80, 32);
        if (y <= obj_y()) {
            enemy_rides();
            return;
        }
    }
    charge(0x8E8A, lift ? -4 + 20 : 20);
    bool is = EnemyFall();
    charge(0x8E8E, 12);
    if (is) {
        charge(0x8ED0, 28);
        if (rd8(object + OBJ_FRAME) != 8) {
            charge(0x8ED8, -4 + 20);
            ObjectAnimStop();
            charge(0x8EDC, 32);
            wr8(object + OBJ_FRAME + 1, 14);
            return;
        }
        animate(0x8EE4, 0, 0x8F2C, 2);
        charge(0x8EF4, 16);
        return;
    }
    charge(0x8E90, -4 + 20);
    is = EnemyWaitTick();
    charge(0x8E94, 12);
    if (!is) {
        charge(0x8E96, -4 + 20);
        is = EnemyChargeTick();
        charge(0x8E9A, 12);
    }
    if (is) {
        charge(0x8ECE, 16);
        return;
    }
    charge(0x8E9C, -4 + 64);
    uint32_t d = enemy_step();
    if (!(rd8(object + OBJ_FLAGS) & 1)) {
        charge(0x8EAE, -4 + 8);
        d = -d;
    }
    charge(0x8EB0, 60);
    wr32(object + OBJ_X, rd32(object + OBJ_X) + d);
    if (rd32(object + OBJ_ANIM_START) != 0x8F2F) {
        charge(0x8EBE, 44);
        ObjectAnim(0x8F2F, (uint16_t)((int16_t)(36 - rd16(object + E_SPEED)) >> 2));
    }
    charge(0x8ECA, 20);
    EnemyTurn();
    charge(0x8ECE, 16);
}

/* $9F5E */
static void EnemyFaceRandom(void)
{
    charge(0x9F5E, 40);
    clear_flags(1);
    uint32_t random = RandomNext();
    charge(0x9F68, 16);
    if (random & 0x80) {
        charge(0x9F6C, -4 + 20);
        set_flags(1);
    }
    charge(0x9F72, 16);
}

/* $8F34 and $8FAE: states 1 and 2, up and down a ladder. It turns to the other side every 4 pixels.
 */
static void enemy_climb(bool down)
{
    uint32_t object = CurrentTask, at = down ? 0x8FAE : 0x8F34;
    charge(at, 20);
    EnemyLook();
    if (any_hit(at + 0x4, 6, Hits, 4)) {
        charge(at + 0x66, 16);
        return;
    }
    charge(at + 0x1C, -4 + 44);
    wr8(object + OBJ_ON_LIFT, 0);
    bool ladder = false;
    if (rd8(object + OBJ_FRAME) != 8) {
        charge(at + 0x28, -4 + 28);
        ladder = LadderNear(0, down ? 16 : 15);
        charge(at + 0x30, 12);
    }
    if (!ladder) {
        charge(at + 0x68, 20);
        EnemyFaceRandom();
        charge(at + 0x6C, 48);
        set_state(0, 4);
        return;
    }
    charge(at + 0x32, -4 + 80);
    uint32_t d = enemy_step();
    wr32(object + OBJ_Y, rd32(object + OBJ_Y) + (down ? d : -d));
    ObjectAnimStop();
    charge(at + 0x44, 72);
    wr8(object + OBJ_FRAME + 1, 10);
    clear_flags(1);
    if ((obj_y() + 2) & 4) {
        charge(at + 0x5C, -4 + 20);
        set_flags(1);
    }
    charge(at + 0x62, 20);
    EnemyTurn();
    charge(at + 0x66, 16);
}

/* $903E and $9092: a tick in which it does nothing. The ticks that are left, or -1. */
static int enemy_stunned(uint32_t at)
{
    uint32_t object = CurrentTask;
    charge(at, -4 + 20);
    EnemyLifts();
    charge(at + 0x4, 20);
    EnemyFall();
    charge(at + 0x8, 20);
    ObjectAnimStop();
    charge(at + 0xC, 44);
    wr8(object + OBJ_FRAME + 1, 13);
    int left = rd16(object + E_TIMER) - 1;
    wr16(object + E_TIMER, (uint16_t)left);
    return left;
}

/* $9074 and $90CE */
static void walk_again(uint32_t at)
{
    charge(at, 32);
    set_state(0, 4);
    charge(at + 0xC, 16);
}

/* $9028: state 3, right after a rod has let go of it. It shakes its head, slower and slower. */
static void EnemyDropped(void)
{
    charge(0x9028, 20);
    EnemyLook();
    if (any_hit(0x902C, 6, HitsStunned, 3)) {
        charge(0x9080, 16);
        return;
    }
    int left = enemy_stunned(0x903E);
    if (left < 0) {
        walk_again(0x9074);
        return;
    }
    charge(0x9056, -4 + 72);
    clear_flags(1);
    if (!((left - ((int16_t)left >> 2)) & 4)) {
        charge(0x906C, 20);
        set_flags(1);
    }
    charge(0x9072, 16);
}

/* $9082: state 10, after knock */
static void EnemyKnockedBack(void)
{
    uint32_t object = CurrentTask;
    charge(0x9082, 20);
    EnemyLook();
    if (any_hit(0x9086, 6, HitsStunned, 2)) {
        charge(0x90DA, 16);
        return;
    }
    int left = enemy_stunned(0x9092);
    if (left < 0) {
        walk_again(0x90CE);
        return;
    }
    charge(0x90AA, -4 + 32);
    if (!(left & 3)) {
        charge(0x90B4, -4 + 20);
        wr8(object + OBJ_FLAGS, rd8(object + OBJ_FLAGS) ^ 1);
    }
    charge(0x90BA, 20);
    int16_t d = (int16_t)(left - 40);
    if (d >= 0) {
        charge(0x90C0, -4 + 24);
        if (rd8(object + OBJ_DX) & 0x80) {
            charge(0x90C6, -4 + 4);
            d = (int16_t)-d;
        }
        charge(0x90C8, 16);
        wr16(object + OBJ_X, (uint16_t)(obj_x() + d));
    }
    charge(0x90CC, 16);
}

/* --- On the rod --- */

/* $99D6: what glows around an enemy on the rod, until it's off that */
void TaskCaughtGlow(void)
{
    uint32_t object = CurrentTask;
    int before = 0;
    charge(0x99D6, 32);
    ObjectAnim(0x9A10, 2);
    charge(0x99E0, 52);
    set_flags(2);
    wr8(object + OBJ_FRAME, 0x12);
    wr16(object + TASK_PRIO, 0xFF);
    for (;;) {
        charge(0x99F2, 44);
        uint32_t player = rd32(object + OBJ_RECORD);
        cpu_set_a4(player);
        uint32_t at = rd32(player + P_CARRY);
        if (!at)
            break;
        charge(0x99FC, -4 + 48);
        wr16(object + OBJ_Y, (uint16_t)at);
        wr16(object + OBJ_X, (uint16_t)(at >> 16));
        bool expired = ObjectStep();
        charge(0x9A0A, 12);
        if (expired) {
            before = -4;
            break;
        }
    }
    charge(0x9A0C, before + 12);
    ObjectExit();
}

/* $A630 */
void TaskSmashPieces(void)
{
    charge(0xA630, 24);
    PlaySfx(5);
    go_on(0xA636); /* TaskLiftPieces */
}

/* $A636 */
void TaskLiftPieces(void)
{
    charge(0xA636, 32);
    ObjectAnim(0xA64E, 5);
    charge(0xA640, 36);
    wr8(CurrentTask + OBJ_FRAME, 0x12);
    ObjectStepUntil();
    charge(0xA64A, 12);
    ObjectExit();
}

/* $9138: it's off the rod */
static void let_go(uint32_t player)
{
    charge(0x9138, 72);
    wr32(player + P_CARRY, 0);
    set_state(3, 44);
}

/* $9176: the last smash. It leaves its pieces and its bonus, or a letter of EXTRA while the time to
   the hurry isn't counted. */
static void enemy_dies(uint32_t player)
{
    charge(0x9176, 52);
    wr32(player + P_CARRY, 0);
    ObjectSpawnChild(0xA630); /* TaskSmashPieces */
    charge(0x9182, 40);
    uint32_t bonus = rd32(CurrentTask + OBJ_PATH);
    if (rd8(HurryPaused)) {
        charge(0x918C, -4 + 8);
        bonus = 0xAF3E; /* TaskBonusExtra */
    }
    charge(0x9190, 20);
    ObjectSpawnChild(bonus);
    charge(0x9194, 24);
    ScorePopup(100);
    charge(0x919A, 24);
    PlaySfx(5);
    charge(0x91A0, 12);
    ObjectExpire();
}

/* $90DC: state 4. It's where the rod has it, and turned to the player. The rod loses it at the
   edges of the level, and in a smash that has nothing below it. Any other smash counts. */
static void EnemyCaught(void)
{
    uint32_t object = CurrentTask;
    charge(0x90DC, 20);
    EnemyLook();
    charge(0x90E0, 20);
    ObjectAnimStop();
    charge(0x90E4, 60);
    wr8(object + OBJ_FRAME + 1, 11);
    uint32_t player = rd32(object + OBJ_RECORD);
    cpu_set_a4(player);
    if (!rd32(player + P_CARRY)) {
        let_go(player);
        return;
    }
    charge(0x90F4, -4 + 68);
    int16_t x = (int16_t)rd16(player + P_CARRY), from = (int16_t)rd16(player + P_X);
    wr16(object + OBJ_Y, rd16(player + P_CARRY + 2));
    wr16(object + OBJ_X, (uint16_t)x);
    if (x != from) {
        charge(0x9108, -4 + 12);
        if (x > from) {
            charge(0x910A, -4 + 32);
            clear_flags(1);
        } else {
            charge(0x9112, 20);
            set_flags(1);
        }
    }
    int16_t edge = 1;
    charge(0x9118, 20);
    bool out = x <= edge;
    if (!out) {
        charge(0x911E, -4 + 24);
        edge = 255;
        out = x >= edge;
    }
    if (out) {
        charge(0x912E, 32);
        wr16(object + OBJ_X, (uint16_t)edge);
        wr16(object + OBJ_Y, (uint16_t)(obj_y() - 32));
        let_go(player);
        return;
    }
    charge(0x9126, -4 + 24);
    if (!rd8(player + P_SMASH)) {
        charge(0x912C, -4 + 16);
        return;
    }
    charge(0x914A, 44);
    wr8(player + P_SMASH, 0);
    bool below = FloorLadderNear(0, 20);
    charge(0x9156, 12);
    if (!below) {
        let_go(player);
        return;
    }
    charge(0x9158, -4 + 28);
    uint16_t hits = (uint16_t)(rd16(object + E_HITS) - 1);
    wr16(object + E_HITS, hits);
    if (!hits) {
        enemy_dies(player);
        return;
    }
    charge(0x915E, -4 + 56);
    set_state(5, 7);
    ScorePopup(50);
    charge(0x9170, 16);
    PlaySfx(1);
}

/* $91A4: state 5, after a smash that wasn't the last. For 7 ticks, it doesn't go with the rod. */
static void EnemySmashed(void)
{
    uint32_t object = CurrentTask;
    charge(0x91A4, 20);
    EnemyTouch();
    charge(0x91A8, 20);
    EnemyLook();
    charge(0x91AC, 20);
    ObjectAnimStop();
    charge(0x91B0, 44);
    wr8(object + OBJ_FRAME + 1, 12);
    uint16_t left = (uint16_t)(rd16(object + E_TIMER) - 1);
    wr16(object + E_TIMER, left);
    if (left) {
        charge(0x91BC, -4 + 16);
        return;
    }
    charge(0x91BE, 32);
    wr16(object + E_STATE, 4);
}

/* --- What it does to a player --- */

/* One tick less in this state. True if there were none left. */
static bool time_up(void)
{
    uint16_t left = rd16(CurrentTask + E_TIMER);
    wr16(CurrentTask + E_TIMER, (uint16_t)(left - 1));
    return !left;
}

/* $91C6: state 6. A player has died of it, and it's glad. */
static void EnemyGloat(void)
{
    charge(0x91C6, 20);
    EnemyLook();
    if (!any_hit(0x91CA, 6, HitsStunned, 3)) {
        charge(0x91DC, -4 + 20);
        EnemyLifts();
        charge(0x91E0, 20);
        EnemyFall();
        charge(0x91E4, 28);
        if (time_up()) {
            charge(0x91FC, 48);
            set_state(0, 4);
            return;
        }
        animate(0x91EA, -4, 0x920A, 7);
    }
    charge(0x91FA, 16);
}

/* $93D0 and $9590, how most of the next two's parts end: its animation. The part's last block is at
   at. */
static void act(uint32_t at, int cycles, uint32_t end, uint32_t anim, uint16_t ticks)
{
    charge(at, cycles);
    charge(end, 28);
    if (rd32(CurrentTask + OBJ_ANIM_START) != anim) {
        charge(end + 0x6, 20);
        ObjectAnim(anim, ticks);
    }
    charge(end + 0xA, 16);
}

/* Something that an attack lets out, on the enemy's side. cycles are those of the block after it,
   which has more to do for some of them. */
static uint32_t let_out(uint32_t at, int before, uint32_t entry, int cycles)
{
    charge(at, before + 28);
    uint32_t child = ObjectSpawnChild(entry);
    charge(at + 0x8, 12);
    charge(at + 0xA, -4 + cycles);
    wr8(child + OBJ_FLAGS, rd8(CurrentTask + OBJ_FLAGS));
    return child;
}

#define REACH_ENEMY 0x16C /* a field past an object's: the enemy that it belongs to */

/* The same for the two that reach for a player. It's over with the enemy's state. */
static void reach_out(uint32_t at, uint32_t entry)
{
    uint32_t object = CurrentTask, child = let_out(at, -4, entry, 76);
    wr32(child + REACH_ENEMY, object);
    wr32(child + OBJ_WATCH, object + E_STATE);
    wr16(child + OBJ_WATCHED, rd16(object + E_STATE));
}

#define REACH_TIP 0x170 /* and for its other half, how far the first one is */

/* A player who's closer than reach_to dies. at is right after PlayerTouching. */
static void deadly(uint32_t at, uint16_t reach_to)
{
    uint32_t player = PlayerTouching(reach_to, reach_to);
    charge(at, 12);
    if (player) {
        charge(at + 0x2, -4 + 16);
        wr8(player + P_DYING, 0xFF);
    }
}

/* A tick of something that is. True once it has expired. */
static bool deadly_step(uint32_t at)
{
    deadly(at, 12);
    charge(at + 0x6, 20);
    bool expired = ObjectStep();
    charge(at + 0xA, 12);
    return expired;
}

/* $9FB4: what bank 3 throws. It flies up a bit, and then falls out of the level. */
void TaskThrow(void)
{
    uint32_t object = CurrentTask, dx = 0xFFFF0000;
    charge(0x9FB4, 28);
    ObjectWatch(ShotEpoch);
    charge(0x9FBC, 68);
    set_flags(2);
    wr16(object + TASK_PRIO, 0xFF);
    ObjectAnim(0xA042, 3);
    charge(0x9FD2, 44);
    if (rd8(object + OBJ_FLAGS) & 1) {
        charge(0x9FE0, -4 + 8);
        dx = 0x10000;
    }
    clear_flags(1);
    charge(0x9FE2, 96);
    wr32(object + OBJ_X, rd32(object + OBJ_X) + (dx << 4));
    wr16(object + OBJ_Y, (uint16_t)(obj_y() - 8));
    int32_t dy = -0x18000;
    bool expired;
    do {
        charge(0x9FF8, 72);
        dy += 0x1000;
        if (dy >= 0x18000) {
            charge(0xA00C, 20);
            dy = 0x18000;
            dx = 0;
        }
        charge(0xA014, 104);
        wr32(object + OBJ_X, rd32(object + OBJ_X) + dx);
        wr32(object + OBJ_Y, rd32(object + OBJ_Y) + (uint32_t)dy);
        wr32(object + OBJ_DX, dx);
        wr32(object + OBJ_DY, (uint32_t)dy);
        expired = deadly_step(0xA02A);
        if (expired)
            break;
        charge(0xA036, -4 + 28);
    } while ((uint16_t)obj_y() < 0xE0);
    charge(0xA03E, expired ? 12 : -4 + 12);
    ObjectExit();
}

/* $A046: what bank 10 shoots. It goes straight up, out of the level. */
void TaskShotUp(void)
{
    uint32_t object = CurrentTask;
    bool expired;
    charge(0xA046, 28);
    ObjectWatch(ShotEpoch);
    charge(0xA04E, 88);
    set_flags(2);
    wr16(object + TASK_PRIO, 0xFF);
    wr16(object + OBJ_Y, (uint16_t)(obj_y() - 16));
    ObjectAnim(0xA098, 4);
    do {
        charge(0xA06A, 44);
        wr16(object + OBJ_Y, (uint16_t)(obj_y() - 1));
        if (obj_y() & 0x10) {
            charge(0xA076, -4 + 16);
            wr16(object + OBJ_Y, (uint16_t)(obj_y() - 1));
        }
        charge(0xA07A, 28);
        expired = deadly_step(0xA082);
        if (expired)
            break;
        charge(0xA08E, -4 + 24);
    } while (obj_y() >= 0);
    charge(0xA094, expired ? 12 : -4 + 12);
    ObjectExit();
}

/* How much its DX and DY change in each tick: 16.16 */
#define BOOM_DDX 0x16C
#define BOOM_DDY 0x170

/* $A09C: bank 13's boomerang. It turns around after a while, and is back after 100 ticks. The
   enemy looks at Shot for it. */
void TaskBoomerang(void)
{
    uint32_t object = CurrentTask, dx = 0x40000, ddx = (uint32_t)-0x13B1;
    bool expired;
    charge(0xA09C, 28);
    ObjectWatch(ShotEpoch);
    charge(0xA0A4, 68);
    set_flags(2);
    wr16(object + TASK_PRIO, 0xFF);
    ObjectAnim(0xA14E, 2);
    charge(0xA0BA, 48);
    if (!(rd8(object + OBJ_FLAGS) & 1)) {
        charge(0xA0CC, -4 + 16);
        dx = -dx;
        ddx = -ddx;
    }
    charge(0xA0D0, 96);
    wr32(object + OBJ_DX, dx);
    wr32(object + BOOM_DDX, ddx);
    wr32(object + OBJ_DY, (uint32_t)-0x10000);
    wr32(object + BOOM_DDY, 0xA3D);
    wr16(object + E_TIMER, 100);
    do {
        charge(0xA0EE, 188);
        dx = rd32(object + OBJ_DX) + rd32(object + BOOM_DDX);
        uint32_t dy = rd32(object + OBJ_DY) + rd32(object + BOOM_DDY);
        wr32(object + OBJ_DX, dx);
        wr32(object + OBJ_X, rd32(object + OBJ_X) + dx);
        wr32(object + OBJ_DY, dy);
        wr32(object + OBJ_Y, rd32(object + OBJ_Y) + dy);
        if (rd16(object + E_TIMER) == 50) {
            charge(0xA116, -4 + 24);
            wr32(object + BOOM_DDY, -rd32(object + BOOM_DDY));
        }
        charge(0xA11A, 28);
        deadly(0xA122, 12);
        charge(0xA128, 80);
        wr16(Shot, (uint16_t)obj_x());
        wr16(Shot + 2, (uint16_t)obj_y());
        wr16(Shot + 4, rd16(object + OBJ_DX));
        expired = ObjectStep();
        charge(0xA13E, 12);
        if (expired)
            break;
        charge(0xA140, -4 + 28);
        wr16(object + E_TIMER, (uint16_t)(rd16(object + E_TIMER) - 1));
    } while (rd16(object + E_TIMER));
    charge(0xA146, expired ? 36 : -4 + 36);
    wr32(Shot, 0);
    ObjectExit();
}

/* $A22E and $A1B0: how the two for bank 7 and bank 14 reach out, and back, until their time is up.
 */
static void reach(bool seven)
{
    uint32_t object = CurrentTask, enemy = rd32(object + REACH_ENEMY);
    uint32_t at = seven ? 0xA22E : 0xA1B0, rest = seven ? 0xA246 : 0xA1CA;
    int16_t ticks = seven ? 52 : 84, most = seven ? 64 : 32;
    bool expired;
    do {
        uint16_t left = rd16(object + E_TIMER);
        int16_t far = (int16_t)(ticks - left);
        charge(at, 36);
        if ((uint16_t)far >= left) {
            charge(at + 0xC, -4 + 4);
            far = (int16_t)left;
        }
        charge(at + 0xE, seven ? 36 : 32);
        far = (int16_t)(seven ? far * 4 + 8 : far * 2 + 16);
        if (far > most) {
            charge(rest, -4 + 4);
            far = most;
        }
        charge(rest + 0x2, 28);
        if (!(rd8(object + OBJ_FLAGS) & 1)) {
            charge(rest + 0xA, -4 + 4);
            far = (int16_t)-far;
        }
        charge(rest + 0xC, 68);
        wr16(object + OBJ_X, (uint16_t)(rd16(enemy + OBJ_X) + far));
        expired = deadly_step(rest + 0x20);
        if (expired)
            break;
        charge(rest + 0x2C, -4 + 28);
    } while (!time_up());
    charge(rest + 0x32, expired ? 12 : -4 + 12);
    ObjectExit();
}

/* $A1A0: what bank 14 reaches out with, up to 32 pixels */
void TaskReachE(void)
{
    charge(0xA1A0, 32);
    ObjectAnim(0xA200, 12);
    charge(0xA1AA, 16);
    wr16(CurrentTask + E_TIMER, 84);
    reach(false);
}

/* $A204: what bank 7 reaches out with, up to 64 pixels. It has another half between it and the
   enemy. */
void TaskReach7(void)
{
    uint32_t object = CurrentTask;
    charge(0xA204, 28);
    uint32_t child = ObjectSpawnChild(0xA27C); /* TaskReachMiddle */
    charge(0xA20C, 12);
    charge(0xA20E, -4 + 64);
    wr8(child + OBJ_FLAGS, rd8(object + OBJ_FLAGS));
    wr32(child + REACH_ENEMY, rd32(object + REACH_ENEMY));
    wr32(child + REACH_TIP, object);
    charge(0xA21E, 20);
    ObjectAnimStop();
    charge(0xA222, 32);
    wr8(object + OBJ_FRAME + 1, 0x13);
    wr16(object + E_TIMER, 52);
    reach(true);
}

/* $A27C: halfway between the enemy and what it reaches out with */
void TaskReachMiddle(void)
{
    uint32_t object = CurrentTask;
    bool expired;
    charge(0xA27C, 20);
    ObjectAnimStop();
    charge(0xA280, 32);
    wr8(object + OBJ_FRAME + 1, 0x14);
    wr16(object + E_TIMER, 52);
    do {
        uint32_t enemy = rd32(object + REACH_ENEMY), tip = rd32(object + REACH_TIP);
        charge(0xA28C, 96);
        wr16(object + OBJ_X, (uint16_t)((int16_t)(rd16(enemy + OBJ_X) + rd16(tip + OBJ_X)) >> 1));
        expired = ObjectStep();
        charge(0xA2A6, 12);
        if (expired)
            break;
        charge(0xA2A8, -4 + 28);
    } while (!time_up());
    charge(0xA2AE, expired ? 12 : -4 + 12);
    ObjectExit();
}

/* $92E0: bank 8 dives. First it only flaps, and near the end it's pulled back. */
static void dive(uint16_t left)
{
    uint32_t object = CurrentTask, dx = 0x8000;
    charge(0x92E0, 20);
    if (left >= 82) {
        charge(0x932E, 20);
        act(0x9328, 16, 0x93D0, 0x9428, 2);
        return;
    }
    charge(0x92E6, -4 + 20);
    if (left == 16) {
        charge(0x92EC, -4 + 24);
        wr32(object + E_PULL, -rd32(object + E_PULL));
    }
    charge(0x92F0, 60);
    int32_t dy = (int32_t)(rd32(object + E_PULL) + rd32(object + OBJ_DY)), most = 0x10000;
    bool fast = dy > most;
    if (!fast) {
        charge(0x9300, 24);
        most = -most;
        fast = dy < most;
    }
    if (fast) {
        charge(0x9306, 4);
        dy = most;
    }
    charge(0x9308, 72);
    wr32(object + OBJ_DY, (uint32_t)dy);
    wr32(object + OBJ_Y, rd32(object + OBJ_Y) + (uint32_t)dy);
    if (!(rd8(object + OBJ_FLAGS) & 1)) {
        charge(0x931A, -4 + 4);
        dx = -dx;
    }
    charge(0x931C, 48);
    wr32(object + OBJ_X, rd32(object + OBJ_X) + dx);
    act(0x9328, 16, 0x93D0, 0x9425, 2);
}

/* $9256: a tick of its bank's attack, with so many left. False if it has none. */
static bool attack(uint16_t left)
{
    /* a bank, and where the original asks for the next one, or gives up */
    static const struct {
        uint8_t bank;
        uint16_t at;
        int cycles;
    } banks[] = {{3, 0x9264, -4 + 20}, {2, 0x926A, -4 + 20}, {10, 0x9272, 20}, {14, 0x927A, 20},
                 {7, 0x9282, 20},      {8, 0x9288, -4 + 20}, {13, 0x9290, 12}};
    uint32_t object = CurrentTask, child;
    uint8_t bank = rd8(object + OBJ_FRAME);
    int before = 0;
    charge(0x9256, 44);
    for (size_t i = 0; bank != banks[i].bank;) {
        charge(banks[i].at, banks[i].cycles);
        if (++i == sizeof banks / sizeof *banks)
            return false;
    }
    switch (bank) {
    case 2: /* another enemy. If it's smashed, it leaves a ball. */
        charge(0x9294, 20);
        if (left == 0x20) {
            child = let_out(0x929A, -4, 0xA154, 60); /* TaskEnemyLetOut */
            wr16(EnemiesLeft, (uint16_t)(rd16(EnemiesLeft) + 1));
            wr32(child + OBJ_PATH, 0xA92A); /* TaskBonusBall */
        }
        act(0x92B6, 24, 0x93D0, 0x93EE, 6);
        break;
    case 3: /* it throws something */
        charge(0x92C0, 20);
        if (left == 0xA)
            let_out(0x92C6, -4, 0x9FB4, 20); /* TaskThrow */
        act(0x92D6, 24, 0x93D0, 0x93FE, 10);
        break;
    case 7:
        charge(0x9352, 20);
        if (left == 0x34)
            reach_out(0x9358, 0xA204); /* TaskReach7 */
        act(0x9378, 24, 0x93D0, 0x940D, 8);
        break;
    case 8:
        dive(left);
        break;
    case 10: /* it shoots up, three times */
        charge(0x93AE, 16);
        if (left) {
            charge(0x93B2, -4 + 16);
            if (left != 8) {
                charge(0x93B6, -4 + 16);
                before = -4;
            }
        }
        if (!left || left == 8 || left == 16)
            let_out(0x93BA, before, 0xA046, 20); /* TaskShotUp */
        act(0x93CA, 12, 0x93D0, 0x9403, 4);
        break;
    case 13:
        charge(0x9334, 20);
        if (left == 0x66)
            let_out(0x933A, -4, 0xA09C, 20); /* TaskBoomerang */
        act(0x934A, 24, 0x93D0, 0x941E, 8);
        break;
    default: /* 14 */
        charge(0x9380, 20);
        if (left == 0x54)
            reach_out(0x9386, 0xA1A0); /* TaskReachE */
        act(0x93A6, 24, 0x93D0, 0x9418, 4);
    }
    return true;
}

/* $920E: state 7. It attacks until its time is up, or it's in a hurry, on a lift or falls. */
static void EnemyAttack(void)
{
    uint32_t object = CurrentTask;
    bool over = rd16(HurryOn); /* and HurryPaused */
    charge(0x920E, 24);
    if (!over) {
        if (any_hit(0x9216, 8, Hits, 4)) {
            charge(0x93EC, 16);
            return;
        }
        charge(0x9236, 20);
        over = EnemyLifts();
        charge(0x923A, 12);
    }
    if (!over) {
        charge(0x923E, 28);
        if (rd8(object + OBJ_FRAME) != 8) {
            charge(0x9246, -4 + 20);
            over = EnemyFall();
            charge(0x924A, 12);
        }
    }
    if (!over) {
        charge(0x924E, 28);
        over = time_up();
    }
    if (!over && attack(rd16(object + E_TIMER)))
        return;
    charge(0x93DC, 20);
    EnemyWaitTimer();
    charge(0x93E0, 32);
    set_state(0, 4);
    charge(0x93EC, 16);
}

/* $9F9A: back into the level */
static void EnemyClampX(void)
{
    int16_t x = obj_x(), edge = 8;
    charge(0x9F9A, 32);
    if (x > edge) {
        charge(0x9FA4, -4 + 24);
        edge = 0xF8;
        if (x < edge) {
            charge(0x9FAC, -4 + 16);
            return;
        }
    }
    charge(0x9FAE, 28);
    wr16(CurrentTask + OBJ_X, (uint16_t)edge);
}

/* $94B2: bank 11 crouches, shakes from side to side, and jumps. It returns its frame, as the next
   one does. */
static uint8_t charge_jump(uint16_t left)
{
    uint32_t object = CurrentTask;
    charge(0x94B2, 20);
    EnemyClampX();
    charge(0x94B6, 32);
    if (left >= 0x20) {
        charge(0x94C0, -4 + 24);
        if (left & 0x10)
            return 5;
        charge(0x94C8, 16);
        return 6;
    }
    charge(0x94CC, 44);
    wr8(object + OBJ_X + 1, rd8(object + OBJ_X + 1) ^ 1);
    if (left > 0x10)
        return 7;
    charge(0x94DA, -4 + 12);
    if (left == 0x10) {
        charge(0x94DC, -4 + 16);
        wr16(object + OBJ_Y, (uint16_t)(obj_y() - 8));
    }
    charge(0x94E0, 76);
    wr8(object + OBJ_X + 1, rd8(object + OBJ_X + 1) ^ 1);
    uint32_t dx = (uint32_t)left << 13;
    if (rd8(object + OBJ_FLAGS) & 1) {
        charge(0x94F6, -4 + 8);
        dx = -dx;
    }
    charge(0x94F8, 36);
    wr32(object + OBJ_X, rd32(object + OBJ_X) + dx);
    return 8;
}

/* $94FE and $9520: banks 6 and 9. At the end, the frame changes with that bit of the ticks. */
static uint8_t charge_shake(uint32_t at, uint16_t left, uint16_t bit, int last)
{
    charge(at, 32);
    if (left >= 50) {
        charge(at + 0xA, -4 + 24);
        if (left > 70)
            return 5;
        charge(at + 0x12, -4 + 16);
        return 6;
    }
    charge(at + 0x16, 24);
    if (left & bit)
        return 7;
    charge(at + 0x1E, last);
    return 8;
}

/* $959C: from now on, it's faster. The last one gets as fast as they can be. */
static void EnemyChargeEnd(void)
{
    uint32_t object = CurrentTask;
    int before = 0;
    charge(0x959C, 104);
    set_state(0, 4);
    uint16_t speed = (uint16_t)(rd16(object + E_SPEED) + ((int16_t)rd16(LevelIndex) >> 3) + 3);
    wr16(object + E_SPEED, speed);
    bool fastest = speed > 24;
    if (!fastest) {
        charge(0x95BC, -4 + 28);
        fastest = rd16(EnemiesLeft) == 1;
        before = -4;
    }
    if (fastest) {
        charge(0x95C4, before + 16);
        wr16(object + E_SPEED, 24);
    }
    charge(0x95CA, 12);
    EnemyChargeTimer();
}

/* $942C: state 8. It stops until it's ready to be faster, each bank in its own way. */
static void EnemyCharge(void)
{
    static const uint8_t banks[] = {4, 14, 3, 10, 12, 13};
    uint32_t object = CurrentTask;
    bool over = rd16(HurryOn);
    charge(0x942C, 24);
    if (!over) {
        if (any_hit(0x9434, 8, Hits, 4)) {
            charge(0x959A, 16);
            return;
        }
        charge(0x9454, 20);
        EnemyLifts();
        charge(0x9458, 20);
        EnemyFall();
        charge(0x945C, 28);
        over = time_up();
    }
    if (over) {
        EnemyChargeEnd();
        return;
    }
    uint16_t left = rd16(object + E_TIMER);
    uint8_t bank = rd8(object + OBJ_FRAME), frame;
    charge(0x9464, 32);
    if (bank_in(0x9470, 8, banks, sizeof banks)) {
        switch (bank) {
        case 3:
            act(0x9582, 24, 0x9590, 0x95E2, 4);
            break;
        case 4:
            act(0x9572, 24, 0x9590, 0x95CE, 7);
            break;
        case 10:
            act(0x958A, 12, 0x9590, 0x95E9, 6);
            break;
        case 12:
            act(0x9546, 24, 0x9590, 0x95EE, 20);
            break;
        case 14:
            act(0x957A, 24, 0x9590, 0x95D7, 8);
            break;
        default: /* 13 gets its shot back, which pushes it */
            charge(0x954E, 28);
            if ((int16_t)(80 - left) < 0) {
                uint32_t dx = (uint32_t)(left - 80) << 13;
                charge(0x9556, -4 + 52);
                if (!(rd8(object + OBJ_FLAGS) & 1)) {
                    charge(0x9564, -4 + 8);
                    dx = -dx;
                }
                charge(0x9566, 24);
                wr32(object + OBJ_X, rd32(object + OBJ_X) + dx);
            }
            act(0x956A, 24, 0x9590, 0x95F3, 5);
        }
        return;
    }
    charge(0x9498, 20);
    ObjectAnimStop();
    charge(0x949C, 20);
    if (bank == 11) {
        frame = charge_jump(left);
    } else {
        charge(0x94A2, -4 + 20);
        if (bank == 6) {
            frame = charge_shake(0x94FE, left, 4, 16);
        } else {
            charge(0x94A8, -4 + 20);
            if (bank != 9) {
                charge(0x94AE, -4 + 12);
                EnemyChargeEnd();
                return;
            }
            frame = charge_shake(0x9520, left, 8, 4);
        }
    }
    charge(0x9540, 24);
    wr8(object + OBJ_FRAME + 1, frame);
    charge(0x959A, 16);
}

/* A row of cmpi.w and beq.w with a state each, after the move.w that loads E_STATE at at. An rts
   follows the last one. */
static bool state_in(uint32_t at, const uint8_t *states, uint32_t n)
{
    uint16_t state = rd16(CurrentTask + E_STATE);
    charge(at, 32);
    for (uint32_t i = 0; state != states[i];) {
        if (++i == n) {
            charge(at + 4 + 8 * n, 16);
            return false;
        }
        charge(at + 4 + 8 * i, 20);
    }
    return true;
}

/* $8E04: a tick of it, by E_STATE */
void EnemyThink(void)
{
    if (ORIGINAL(0x8E04))
        return;
    static const uint8_t states[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 10};
    if (!state_in(0x8E04, states, sizeof states))
        return;
    switch (rd16(CurrentTask + E_STATE)) {
    case 0:
        EnemyWalk();
        break;
    case 1:
        enemy_climb(false);
        break;
    case 2:
        enemy_climb(true);
        break;
    case 3:
        EnemyDropped();
        break;
    case 4:
        EnemyCaught();
        break;
    case 5:
        EnemySmashed();
        break;
    case 6:
        EnemyGloat();
        break;
    case 7:
        EnemyAttack();
        break;
    case 8:
        EnemyCharge();
        break;
    default:
        EnemyKnockedBack();
    }
}

/* $8DAE: a tick after the other, until it has expired. In a game with two players, it goes for the
   other one every 256 frames. */
static void EnemyRun(void)
{
    uint32_t object = CurrentTask;
    bool expired;
    do {
        charge(0x8DAE, 20);
        EnemyThink();
        charge(0x8DB2, 32);
        int16_t x = (int16_t)rd16(object + OBJ_X), y;
        if (x < 8) {
            charge(0x8DBC, -4 + 4);
            x = 8;
        }
        charge(0x8DBE, 20);
        if (x > 0xF8) {
            charge(0x8DC4, -4 + 8);
            x = 0xF8;
        }
        charge(0x8DC8, 44);
        wr16(object + OBJ_X, (uint16_t)x);
        y = (int16_t)rd16(object + OBJ_Y);
        if (y > 0xC0) {
            charge(0x8DD6, -4 + 8);
            y = 0xC0;
        }
        charge(0x8DDA, 36);
        wr16(object + OBJ_Y, (uint16_t)y);
        if (!rd8(DemoMode)) {
            charge(0x8DE4, -4 + 24);
            if (!rd8(FrameCount + 3)) {
                charge(0x8DEA, -4 + 36);
                uint32_t target = PlayerOther(rd32(object + E_TARGET));
                charge(0x8DF2, 16);
                wr32(object + E_TARGET, target);
            }
        }
        charge(0x8DF6, 20);
        expired = ObjectStep();
        charge(0x8DFA, 12);
    } while (!expired);
    charge(0x8DFC, -4 + 28);
    wr16(EnemiesLeft, (uint16_t)(rd16(EnemiesLeft) - 1));
    ObjectExit();
}

/* $A154: what bank 2 lets out: another one, which drops beside it and goes the other way */
void TaskEnemyLetOut(void)
{
    uint32_t object = CurrentTask;
    int16_t d = -10;
    charge(0xA154, 44);
    wr8(object + E_KIND, rd8(object + OBJ_FRAME));
    uint32_t target = PlayerPick();
    charge(0xA160, 36);
    wr32(object + E_TARGET, target);
    EnemyChargeTimer();
    charge(0xA168, 20);
    EnemyWaitTimer();
    charge(0xA16C, 116);
    wr16(object + E_HITS, 3);
    wr16(object + E_SPEED, 10);
    set_state(3, 44);
    wr8(object + E_DIR, 0);
    uint8_t flags = rd8(object + OBJ_FLAGS);
    wr8(object + OBJ_FLAGS, flags ^ 1);
    if (!(flags & 1)) {
        charge(0xA192, -4 + 20);
        wr8(object + E_DIR, 2);
        d = 10;
    }
    charge(0xA198, 28);
    wr16(object + OBJ_X, (uint16_t)(obj_x() + d));
    EnemyRun();
}

/* $8D2A */
void TaskEnemy(void)
{
    uint32_t object = CurrentTask;
    uint8_t kind = rd8(object + OBJ_FRAME);
    charge(0x8D2A, 44);
    wr8(object + E_KIND, kind);
    if (kind == 0x16)
        go_on(0x859A);
    charge(0x8D3A, 20);
    if (kind == 0x17)
        go_on(0x8122);
    charge(0x8D42, 20);
    if (kind == 0x18)
        go_on(0x7B02);
    charge(0x8D4A, 20);
    if (kind == 0x19)
        go_on(0x6B5C);
    charge(0x8D52, 28);
    ObjectWatch(EnemyEpoch);
    do {
        charge(0x8D5A, 20);
        Yield();
        charge(0x8D5E, 24);
    } while (!rd8(InGame));
    charge(0x8D64, -4 + 20);
    uint32_t target = PlayerPick();
    charge(0x8D68, 36);
    wr32(object + E_TARGET, target);
    EnemyChargeTimer();
    charge(0x8D70, 20);
    EnemyWaitTimer();
    charge(0x8D74, 20);
    uint32_t random = RandomNext();
    charge(0x8D78, 32);
    WaitTicks((int16_t)((random & 0x1F) + 1));
    charge(0x8D82, 84);
    wr16(object + E_HITS, 3);
    wr16(object + E_SPEED, 10);
    wr16(object + E_STATE, 0);
    wr16(object + E_TIMER, 4);
    EnemyAppear();
    charge(0x8D9E, 44);
    bool right = rd8(object + OBJ_FLAGS) & 1;
    wr8(object + E_DIR, 0);
    if (right) {
        charge(0x8DAA, -4 + 16);
        wr8(object + E_DIR, 2);
    }
    EnemyRun();
}

/* --- The first stage's bosses, and what they let out --- */

/* Each of them is in one of six places, three on a side, and goes up or down into a free one. */
#define B_REST 0x16E /* ticks until a rod can hit it again */

/* $8104: the screen gets lighter, with a sound. */
uint16_t BossHitFlash(void)
{
    if (ORIGINAL(0x8104))
        return (uint16_t)cpu_reg(D0);
    charge(0x8104, 20);
    FlashSpawn();
    charge(0x8108, 16);
    return PlaySfx(9);
}

/* -d for an object that's mirrored, or for one that isn't, and d for the other. The block at is the
   original's neg.w. */
static int16_t turned(uint32_t at, bool mirrored, int16_t d)
{
    if ((rd8(CurrentTask + OBJ_FLAGS) & 1) != mirrored)
        return d;
    charge(at, -4 + 4);
    return (int16_t)-d;
}

/* $8856: its place's bit in BossSlots, from its height and its side. Only the lowest three bits of
   it count. */
static uint16_t BossSlot(void)
{
    uint16_t slot = (uint16_t)-2;
    charge(0x8856, 32);
    if (rd8(CurrentTask + OBJ_FLAGS) & 1) {
        charge(0x8860, -4 + 4);
        slot = 2;
    }
    charge(0x8862, 12);
    for (int32_t y = (uint16_t)obj_y(); y >= 0; y -= 0x30) {
        charge(0x8866, 24);
        slot++;
    }
    charge(0x886E, -4 + 16);
    return slot;
}

/* $8840 and $881E: whether the player is below it, or above */
static bool player_past(uint32_t player, bool below)
{
    int before = 0;
    cpu_set_a4(player);
    charge(below ? 0x8840 : 0x881E, 24);
    if (rd8(player + P_HIT)) {
        int16_t y = (int16_t)(rd16(player + P_Y) + 8);
        charge(below ? 0x8846 : 0x8824, -4 + 40);
        if (below ? y > obj_y() : y < obj_y()) {
            charge(0x8830, (below ? 0 : -4) + 20);
            return true;
        }
        before = below ? -4 : 0;
    }
    charge(0x8852, before + 20);
    return false;
}

/* $8834 and $8812: whether one of them is */
static bool BossPlayerPast(bool below)
{
    uint32_t at = below ? 0x8834 : 0x8812;
    charge(at, 28);
    bool is = player_past(Player1, below);
    charge(at + 0x6, 12);
    if (is) {
        charge(0x8830, 20);
        return true;
    }
    charge(at + 0x8, -4 + 8);
    return player_past(Player2, below);
}

/* $87AE and $87E0: down or up, if there's a player, and nobody else is or goes there. The way down
   has two longer branches. */
static bool boss_goes(bool down)
{
    uint32_t at = down ? 0x87B2 : 0x87E2, longer = down ? 2 : 0;
    charge(down ? 0x87AE : 0x87E0, (down ? -4 : 0) + 20);
    bool there = BossPlayerPast(down);
    charge(at, 12);
    if (!there)
        return false;
    charge(at + 0x2, -4 + 28);
    if (down ? obj_y() >= 0xC8 : obj_y() <= 0x38)
        return false;
    charge(at + 0xA, -4 + 20);
    uint16_t from = BossSlot();
    charge(at + 0xC + longer, 36);
    uint8_t slots = rd8(BossSlots), to = (uint8_t)(1 << ((from + (down ? 1 : -1)) & 7));
    wr8(BossSlots, slots | to);
    if (slots & to)
        return false;
    charge(at + 0x16 + longer, -4 + 80);
    wr8(BossSlots, (uint8_t)(rd8(BossSlots) & ~(1 << (from & 7))));
    wr8(BossBusy, 0xFF);
    set_state(down ? 2 : 1, 0x30);
    return true;
}

/* $8796: now and then, it goes to where a player is. */
static bool BossMove(void)
{
    charge(0x8796, 24);
    if (!rd8(BossBusy)) {
        charge(0x879C, -4 + 20);
        uint32_t random = RandomNext();
        charge(0x87A0, 20);
        if (!(random & 0x1F)) {
            charge(0x87A6, -4 + 20);
            random = RandomNext();
            charge(0x87AA, 16);
            if (boss_goes(random & 0x80))
                return true;
        }
    }
    charge(0x880E, 20);
    return false;
}

/* $8870: now and then, it starts to let a minion out, but not if there are 11 of them and the
   bosses. */
static bool BossLetOutCheck(void)
{
    charge(0x8870, 24);
    if (!rd8(BossBusy)) {
        charge(0x8876, -4 + 44);
        if ((int16_t)(rd16(EnemiesLeft) + rd16(BossMinions)) < 11) {
            charge(0x8884, -4 + 20);
            uint32_t random = RandomNext();
            charge(0x8888, 20);
            if (!(random & 0x3F)) {
                charge(0x888E, -4 + 64);
                wr8(BossBusy, 0xFF);
                set_state(0xD, 0x20);
                return true;
            }
        }
    }
    charge(0x88A0, 20);
    return false;
}

/* $88A4: a rod hits it, and it's thrown back. The ninth hit is the last one. */
static bool BossHit(void)
{
    uint32_t object = CurrentTask;
    uint16_t rest = rd16(object + B_REST);
    charge(0x88A4, 24);
    if (rest) {
        charge(0x88AA, -4 + 28);
        wr16(object + B_REST, (uint16_t)(rest - 1));
        charge(0x88F8, 20);
        return false;
    }
    charge(0x88B0, 28);
    uint32_t player = PlayerHolding(0x30, 0x10);
    charge(0x88B8, 12);
    if (!player) {
        charge(0x88F8, 20);
        return false;
    }
    charge(0x88BA, -4 + 36);
    wr32(object + OBJ_RECORD, player);
    BossHitFlash();
    charge(0x88C2, 36);
    wr16(object + B_REST, 10);
    ObjectReappear();
    charge(0x88CC, 32);
    int16_t back = turned(0x88D6, true, 0x10);
    charge(0x88D8, 44);
    wr16(object + OBJ_X, (uint16_t)(obj_x() + back));
    uint16_t hits = (uint16_t)(rd16(object + E_HITS) - 1);
    wr16(object + E_HITS, hits);
    if (hits) {
        charge(0x88E2, -4 + 28);
        ScorePopup(200);
        charge(0x88EA, 48);
        set_state(3, 0x10);
    } else {
        charge(0x88FC, 28);
        ScorePopup(1000);
        charge(0x8904, 48);
        set_state(9, 0x30);
    }
    return true;
}

/* $8912, $8C88, $810E, $6EDA, $7218 and $768C: a player who touches it dies. */
static void BossTouch(uint32_t at, uint16_t dx, uint16_t dy)
{
    charge(at, 28);
    uint32_t player = PlayerTouching(dx, dy);
    charge(at + 0x8, 12);
    if (player) {
        charge(at + 0xA, -4 + 32);
        wr32(CurrentTask + OBJ_RECORD, player);
        wr8(player + P_DYING, 0xFF);
    }
    charge(at + 0x12, 16);
}

/* A frame that it keeps. cycles are those of the block after ObjectAnimStop, which mostly has more
   to do. */
static void frame_set(uint32_t at, int before, uint8_t frame, int cycles)
{
    charge(at, before + 20);
    ObjectAnimStop();
    charge(at + 0x4, cycles);
    wr8(CurrentTask + OBJ_FRAME + 1, frame);
}

/* $863C: state 11. It stands there, in the background. */
static void boss_stands(void)
{
    static hit *const does[] = {BossHit, BossLetOutCheck, BossMove};
    if (!any_hit(0x863C, 6, does, 3)) {
        charge(0x864E, -4 + 20);
        BossTouch(0x8912, 0x30, 0x18);
        frame_set(0x8652, 0, 0, 36);
        ObjectVanish();
    }
    charge(0x865E, 16);
}

/* $8660: state 3, after a hit. It comes back to its place. */
static void boss_comes_back(void)
{
    uint32_t object = CurrentTask;
    charge(0x8660, 20);
    ObjectReappear();
    frame_set(0x8664, 0, 2, 44);
    if (time_up()) {
        charge(0x8686, 32);
        wr16(object + E_STATE, 11);
        return;
    }
    charge(0x8674, -4 + 32);
    int16_t d = turned(0x867E, true, -1);
    charge(0x8680, 32);
    wr16(object + OBJ_X, (uint16_t)(obj_x() + d));
}

/* $868E and $86B2: states 2 and 1, down and up to its next place */
static void boss_changes_place(bool down)
{
    uint32_t object = CurrentTask, at = down ? 0x868E : 0x86B2;
    charge(at, 20);
    ObjectReappear();
    frame_set(at + 0x4, 0, 0, 44);
    if (time_up()) {
        charge(at + 0x18, 48);
        wr8(BossBusy, 0);
        wr16(object + E_STATE, 11);
        return;
    }
    charge(at + 0x12, -4 + 32);
    wr16(object + OBJ_Y, (uint16_t)(obj_y() + (down ? 1 : -1)));
}

/* $86D6: state 9. It's beaten, and leaves in three steps. */
static void boss_leaves(void)
{
    uint32_t object = CurrentTask;
    charge(0x86D6, 20);
    ObjectReappear();
    frame_set(0x86DA, 0, 2, 44);
    if (time_up()) {
        charge(0x8704, 20);
        uint16_t slot = BossSlot();
        charge(0x8708, 28);
        wr8(BossSlots, (uint8_t)(rd8(BossSlots) & ~(1 << (slot & 7))));
        ObjectExpire();
        return;
    }
    charge(0x86EA, -4 + 28);
    if (!(rd16(object + E_TIMER) & 15)) {
        charge(0x86F2, -4 + 32);
        int16_t d = turned(0x86FC, true, 0x10);
        charge(0x86FE, 16);
        wr16(object + OBJ_X, (uint16_t)(obj_x() + d));
    }
    charge(0x8702, 16);
}

/* $8710: state 14. It comes in from the side, in four steps. */
static void boss_comes_in(void)
{
    uint32_t object = CurrentTask;
    frame_set(0x8710, 0, 0, 44);
    if (time_up()) {
        charge(0x873C, 32);
        wr16(object + E_STATE, 11);
        return;
    }
    charge(0x871E, -4 + 40);
    if (!((rd16(object + E_TIMER) + 8) & 15)) {
        charge(0x872C, -4 + 28);
        int16_t d = turned(0x8734, true, -0x10);
        charge(0x8736, 16);
        wr16(object + OBJ_X, (uint16_t)(obj_x() + d));
    }
    charge(0x873A, 16);
}

/* $8744: state 13. It lets a minion out, and two if there are only one or two bosses left. */
static void boss_lets_out(void)
{
    uint32_t object = CurrentTask;
    int before = 0;
    charge(0x8744, 20);
    bool is = BossHit();
    charge(0x8748, 12);
    if (!is) {
        charge(0x874A, -4 + 28);
        if (!time_up()) {
            charge(0x8750, -4 + 20);
            ObjectReappear();
            frame_set(0x8754, 0, 1, 60);
            uint16_t left = rd16(object + E_TIMER);
            bool now = left == 0x1E;
            if (!now) {
                charge(0x876C, -4 + 20);
                if (rd16(EnemiesLeft) <= 2) {
                    charge(0x8772, -4 + 20);
                    now = left == 0xC;
                    before = -4;
                }
            }
            if (now)
                let_out(0x8778, before, 0x8926, 20); /* TaskBossMinion */
            charge(0x8788, 16);
            return;
        }
        charge(0x878A, 16);
        wr16(object + E_STATE, 11);
    }
    charge(0x8790, 32);
    wr8(BossBusy, 0);
}

/* $85FE: a tick of it, by E_STATE */
static void BossThink(void)
{
    static const uint8_t states[] = {11, 13, 3, 14, 1, 2, 9};
    if (!state_in(0x85FE, states, sizeof states))
        return;
    switch (rd16(CurrentTask + E_STATE)) {
    case 1:
        boss_changes_place(false);
        break;
    case 2:
        boss_changes_place(true);
        break;
    case 3:
        boss_comes_back();
        break;
    case 9:
        boss_leaves();
        break;
    case 11:
        boss_stands();
        break;
    case 13:
        boss_lets_out();
        break;
    default: /* 14 */
        boss_comes_in();
    }
}

/* How the task of a boss starts, from at: it waits for the level. */
static void boss_waits(uint32_t at)
{
    charge(at, 28);
    ObjectWatch(EnemyEpoch);
    do {
        charge(at + 0x8, 20);
        Yield();
        charge(at + 0xC, 24);
    } while (!rd8(InGame));
}

/* And how it goes on, up to its end. */
static void boss_runs(uint32_t at, void (*think)(void))
{
    bool expired;
    do {
        charge(at, 20);
        think();
        charge(at + 0x4, 20);
        expired = ObjectStep();
        charge(at + 0x8, 12);
    } while (!expired);
    charge(at + 0xA, -4 + 44);
    wr8(BossBusy, 0);
    wr16(EnemiesLeft, (uint16_t)(rd16(EnemiesLeft) - 1));
    ObjectExit();
}

/* $859A */
void TaskBoss16(void)
{
    uint32_t object = CurrentTask;
    boss_waits(0x859A);
    charge(0x85AC, -4 + 76);
    set_flags(2);
    wr16(object + TASK_PRIO, 0);
    WaitTicks((int16_t)(obj_y() >> 1));
    charge(0x85C0, 60);
    wr16(object + OBJ_Y, (uint16_t)(obj_y() - 8));
    wr16(object + E_TIMER, 0x40);
    int16_t d = turned(0x85D2, true, 0x40);
    charge(0x85D4, 64);
    wr16(object + OBJ_X, (uint16_t)(obj_x() + d));
    wr16(object + E_HITS, 9);
    wr16(object + B_REST, 0);
    wr16(object + E_STATE, 14);
    boss_runs(0x85E8, BossThink);
}

/* A minion is of the bank that lets it out: 22 to 24, or 27, which is the last boss's. */
#define M_DY 0x16C     /* 16.16 */
#define M_DX 0x170     /* bank 23's: 16.16 */
#define M_DY_END 0x170 /* bank 22's: when it's as fast as that, it has landed */

/* $8C9C: a rod hits it, and it's thrown away from the player. */
static bool MinionCaught(void)
{
    uint32_t object = CurrentTask;
    charge(0x8C9C, 28);
    uint32_t player = PlayerHolding(16, 12);
    charge(0x8CA4, 12);
    if (player) {
        charge(0x8CA6, -4 + 40);
        wr32(object + OBJ_RECORD, player);
        ScorePopup(100);
        charge(0x8CB0, 56);
        clear_flags(1);
        if ((int16_t)rd16(player + P_X) > obj_x()) {
            charge(0x8CC0, -4 + 20);
            set_flags(1);
        }
        charge(0x8CC6, 64);
        wr16(object + OBJ_Y, (uint16_t)(obj_y() - 8));
        wr16(object + M_DY, 0); /* and not its lower half */
        set_state(9, 30);
    }
    charge(0x8CDA, 16);
    return player != 0;
}

/* $8CDC: bank 22 jumps now and then, but not near the sides. */
static bool minion_jumps(void)
{
    uint32_t object = CurrentTask;
    charge(0x8CDC, 28);
    if (rd8(object + OBJ_FRAME) == 22) {
        charge(0x8CE4, -4 + 32);
        if (obj_x() >= 0x50) {
            charge(0x8CEE, -4 + 20);
            if (obj_x() < 0xB0) {
                charge(0x8CF4, -4 + 20);
                uint32_t random = RandomNext();
                charge(0x8CF8, 20);
                if (!(random & 0xFF)) {
                    charge(0x8CFE, -4 + 72);
                    wr32(object + M_DY, (uint32_t)-0x34000);
                    set_state(1, 16);
                    return true;
                }
            }
        }
    }
    charge(0x8D14, 20);
    return false;
}

/* $8D18: EnemyFall for something with its feet 8 pixels lower */
static bool minion_falls(void)
{
    uint32_t object = CurrentTask;
    charge(0x8D18, 36);
    wr16(object + OBJ_Y, (uint16_t)(obj_y() - 8));
    bool falls = EnemyFall();
    charge(0x8D20, falls ? 44 : 40); /* sne takes longer if it is */
    wr16(object + OBJ_Y, (uint16_t)(obj_y() + 8));
    return falls;
}

/* Three times cmpi.b and beq, from at: for bank 23, and then for the other two. It returns 0 for
   bank 22, which none of them is, and 1 to 3 for 23, 24 and 27. */
static int minion_kind(uint32_t at, uint8_t second, uint8_t third)
{
    uint8_t bank = rd8(CurrentTask + OBJ_FRAME);
    charge(at, 28);
    if (bank == 23)
        return 1;
    charge(at + 0x8, -4 + 28);
    if (bank != second) {
        charge(at + 0x10, -4 + 28);
        if (bank != third)
            return 0;
    }
    return bank == 24 ? 2 : 3;
}

/* $89C2: state 0. It walks until it's out at a side, and falls where there's no floor. */
static void minion_walks(void)
{
    static const struct {
        uint16_t at, anim;
        int cycles;
        uint16_t ticks;
    } walks[] = {{0x89FC, 0x8A99, -4 + 24, 2},
                 {0x8A14, 0x8A9E, 12, 4},
                 {0x8A04, 0x8AA3, 24, 3},
                 {0x8A0C, 0x8A94, 24, 3}};
    static const struct {
        uint16_t at;
        uint8_t frame;
    } falls[] = {{0x8A64, 6}, {0x8A88, 0x14}, {0x8A7C, 0x13}, {0x8A70, 0x12}};
    uint32_t object = CurrentTask;
    charge(0x89C2, 20);
    bool is = MinionCaught();
    charge(0x89C6, 12);
    if (is) {
        charge(0x8A4A, 16);
        return;
    }
    charge(0x89CA, 20);
    BossTouch(0x8C88, 12, 12);
    charge(0x89CE, 20);
    is = minion_falls();
    charge(0x89D2, 12);
    if (is) {
        int kind = minion_kind(0x8A4C, 24, 27);
        frame_set(falls[kind].at, kind ? 0 : -4, falls[kind].frame, 32);
        return;
    }
    charge(0x89D4, -4 + 20);
    is = minion_jumps();
    charge(0x89D8, 12);
    if (!is) {
        charge(0x89DA, -4 + 28);
        if ((uint16_t)obj_x() > 0x100) {
            ObjectExpire();
            return;
        }
        int kind = minion_kind(0x89E4, 27, 24);
        charge(walks[kind].at, walks[kind].cycles);
        charge(0x8A1A, 28);
        if (rd32(object + OBJ_ANIM_START) != walks[kind].anim) {
            charge(0x8A20, 20);
            ObjectAnim(walks[kind].anim, walks[kind].ticks);
        }
        charge(0x8A24, 28);
        bool right = rd8(object + OBJ_FLAGS) & 1;
        uint32_t d = right ? enemy_step() : -enemy_step();
        charge(right ? 0x8A3C : 0x8A2C, right ? 60 : -4 + 72);
        wr32(object + OBJ_X, rd32(object + OBJ_X) + d);
    }
    charge(0x8A4A, 16);
}

/* $8B00: from a drop, it goes into a small jump. */
static void minion_bounces(void)
{
    charge(0x8B00, 56);
    wr32(CurrentTask + M_DY, (uint32_t)-0x12000);
    wr16(CurrentTask + E_STATE, 1);
}

/* A tick of a drop, up to 2 pixels. The caller moves it, in its next block. */
static uint32_t drop_step(uint32_t at, int before)
{
    int32_t dy = (int32_t)(rd32(CurrentTask + M_DY) + 0xC00);
    charge(at, before + 72);
    wr32(CurrentTask + M_DY, (uint32_t)dy);
    if (dy > 0x20000) {
        charge(at + 0x14, 4);
        dy = 0x20000;
    }
    return (uint32_t)dy;
}

/* $8B18: bank 23 drops, and turns every 8 ticks. */
static void MinionDrop(void)
{
    uint32_t object = CurrentTask;
    charge(0x8B18, 28);
    if (obj_y() >= 0xC8) {
        minion_bounces();
        return;
    }
    uint32_t dy = drop_step(0x8B20, -4);
    charge(0x8B36, 44);
    wr32(object + OBJ_Y, rd32(object + OBJ_Y) + dy);
    ObjectAnimStop();
    uint16_t ticks = (uint16_t)(rd16(object + E_TIMER) + 1);
    charge(0x8B3E, 60);
    wr8(object + OBJ_FRAME + 1, 0x14);
    wr16(object + E_TIMER, ticks);
    if (!(ticks & 7)) {
        charge(0x8B50, -4 + 20);
        wr8(object + OBJ_FLAGS, rd8(object + OBJ_FLAGS) ^ 1);
    }
    charge(0x8B56, 56);
    wr32(object + OBJ_X, rd32(object + OBJ_X) + rd32(object + M_DX));
}

/* $8B94: bank 24 drops straight down. */
static void minion_drops_straight(void)
{
    uint32_t object = CurrentTask;
    charge(0x8B94, 28);
    if (obj_y() >= 0xC8) {
        minion_bounces();
        return;
    }
    uint32_t dy = drop_step(0x8B9E, 0);
    charge(0x8BB4, 56);
    wr32(object + OBJ_Y, rd32(object + OBJ_Y) + dy);
    wr8(object + OBJ_FRAME + 1, 0x13);
}

/* $8B60: bank 27 flies the way that it was thrown. */
static void minion_flies(void)
{
    uint32_t object = CurrentTask;
    charge(0x8B60, 28);
    if (obj_y() >= 0xC8) {
        minion_bounces();
        return;
    }
    frame_set(0x8B68, -4, 0x16, 64);
    uint16_t ticks = (uint16_t)(rd16(object + E_TIMER) + 1);
    wr16(object + E_TIMER, ticks);
    if (!(ticks & 4)) {
        charge(0x8B80, -4 + 16);
        wr8(object + OBJ_FRAME + 1, 0x17);
    }
    charge(0x8B84, 96);
    wr32(object + OBJ_X, rd32(object + OBJ_X) + rd32(object + OBJ_DX));
    wr32(object + OBJ_Y, rd32(object + OBJ_Y) + rd32(object + OBJ_DY));
}

/* $8AA8: state 14, right after the boss has let it out. Bank 22 flies in an arc. */
static void minion_comes_out(void)
{
    uint32_t object = CurrentTask;
    uint8_t bank = rd8(object + OBJ_FRAME);
    charge(0x8AA8, 20);
    bool is = MinionCaught();
    charge(0x8AAC, 12);
    if (is) {
        charge(0x8AFE, 16);
        return;
    }
    charge(0x8AAE, -4 + 20);
    BossTouch(0x8C88, 12, 12);
    charge(0x8AB2, 28);
    if (bank == 23) {
        MinionDrop();
        return;
    }
    charge(0x8ABA, -4 + 28);
    if (bank == 24) {
        minion_drops_straight();
        return;
    }
    charge(0x8AC4, 28);
    if (bank == 27) {
        minion_flies();
        return;
    }
    int32_t dy = (int32_t)(rd32(object + M_DY) + 0x1800);
    charge(0x8ACE, 76);
    wr32(object + M_DY, (uint32_t)dy);
    if (dy >= (int32_t)rd32(object + M_DY_END)) {
        charge(0x8B10, 32);
        wr16(object + E_STATE, 0);
        return;
    }
    charge(0x8AE0, 44);
    wr32(object + OBJ_Y, rd32(object + OBJ_Y) + (uint32_t)dy);
    ObjectAnimStop();
    charge(0x8AE8, 48);
    wr8(object + OBJ_FRAME + 1, 6);
    int16_t d = turned(0x8AF8, false, 1);
    charge(0x8AFA, 16);
    wr16(object + OBJ_X, (uint16_t)(obj_x() + d));
    charge(0x8AFE, 16);
}

/* $8BC0: state 1. It jumps, and bank 22 straight up. */
static void minion_in_a_jump(void)
{
    uint32_t object = CurrentTask;
    uint8_t bank = rd8(object + OBJ_FRAME), frame = 6;
    charge(0x8BC0, 20);
    bool is = MinionCaught();
    charge(0x8BC4, 12);
    if (is) {
        charge(0x8C1E, 16);
        return;
    }
    charge(0x8BC6, -4 + 20);
    BossTouch(0x8C88, 12, 12);
    int32_t dy = (int32_t)(rd32(object + M_DY) + 0x1800);
    charge(0x8BCA, 72);
    wr32(object + M_DY, (uint32_t)dy);
    if (dy >= 0x10000) {
        charge(0x8C20, 32);
        wr16(object + E_STATE, 0);
        return;
    }
    charge(0x8BDE, 44);
    wr32(object + OBJ_Y, rd32(object + OBJ_Y) + (uint32_t)dy);
    ObjectAnimStop();
    charge(0x8BE6, 32);
    if (bank == 22) {
        charge(0x8C18, 4);
    } else {
        charge(0x8BF0, -4 + 20);
        if (bank == 24) {
            charge(0x8C04, 4);
            frame = 0x13;
        } else {
            charge(0x8BF6, -4 + 20);
            charge(bank == 27 ? 0x8C00 : 0x8BFC, bank == 27 ? 16 : -4 + 16);
            frame = bank == 27 ? 0x15 : 0x14;
        }
        charge(0x8C06, 32);
        int16_t d = turned(0x8C10, false, 1);
        charge(0x8C12, 28);
        wr16(object + OBJ_X, (uint16_t)(obj_x() + d));
    }
    charge(0x8C1A, 12);
    wr8(object + OBJ_FRAME + 1, frame);
    charge(0x8C1E, 16);
}

/* $8C28: state 9, after a rod has hit it. It flies away, and is gone. */
static void minion_flies_away(void)
{
    static const struct {
        uint16_t at;
        int cycles;
        uint8_t frame;
    } looks[] = {{0x8C4A, -4 + 16, 7}, {0x8C56, 4, 0x15}, {0x8C52, 16, 0x14}, {0x8C4E, 16, 0x15}};
    uint32_t object = CurrentTask;
    charge(0x8C28, 28);
    if (time_up()) {
        charge(0x8C82, 20);
        ObjectExpire();
        charge(0x8C86, 16);
        return;
    }
    charge(0x8C2E, -4 + 20);
    ObjectAnimStop();
    int kind = minion_kind(0x8C32, 24, 27);
    charge(looks[kind].at, looks[kind].cycles);
    charge(0x8C58, 44);
    wr8(object + OBJ_FRAME + 1, looks[kind].frame);
    int16_t d = turned(0x8C66, true, 2);
    charge(0x8C68, 120);
    uint32_t dy = rd32(object + M_DY);
    wr16(object + OBJ_X, (uint16_t)(obj_x() + d));
    wr32(object + OBJ_Y, rd32(object + OBJ_Y) + dy - 0x10000);
    wr32(object + M_DY, dy + 0x1800);
}

/* $899C: a tick of it, by E_STATE */
static void MinionThink(void)
{
    static const uint8_t states[] = {0, 9, 1, 14};
    if (!state_in(0x899C, states, sizeof states))
        return;
    switch (rd16(CurrentTask + E_STATE)) {
    case 0:
        minion_walks();
        break;
    case 1:
        minion_in_a_jump();
        break;
    case 9:
        minion_flies_away();
        break;
    default: /* 14 */
        minion_comes_out();
    }
}

/* $8926. Bank 27 has its speed from whoever throws it. */
void TaskBossMinion(void)
{
    uint32_t object = CurrentTask;
    uint8_t bank = rd8(object + OBJ_FRAME);
    bool expired;
    charge(0x8926, 80);
    wr16(BossMinions, (uint16_t)(rd16(BossMinions) + 1));
    set_flags(2);
    wr16(object + TASK_PRIO, 0x101);
    ObjectWatch(ShotEpoch);
    charge(0x893E, 72);
    wr16(object + E_SPEED, 16);
    wr32(object + M_DY, (uint32_t)-0x20000);
    if (bank == 23) {
        charge(0x8972, 20);
        uint32_t random = RandomNext();
        charge(0x8976, 28);
        wr32(object + M_DX, (uint32_t)((int16_t)random * 2));
    } else {
        charge(0x8956, -4 + 20);
        if (bank == 24) {
            charge(0x896C, 36);
            wr32(object + M_DY, 0);
        } else {
            charge(0x895C, -4 + 20);
            if (bank != 27) {
                charge(0x8962, -4 + 36);
                wr32(object + M_DY_END, 0x20000);
            }
        }
    }
    charge(0x897E, 32);
    set_state(14, 16);
    do {
        charge(0x898A, 20);
        MinionThink();
        charge(0x898E, 20);
        expired = ObjectStep();
        charge(0x8992, 12);
    } while (!expired);
    charge(0x8994, -4 + 28);
    wr16(BossMinions, (uint16_t)(rd16(BossMinions) - 1));
    ObjectExit();
}

/* --- The second stage's boss --- */

/* It comes up out of the floor in one of four places, with a part beside it, or one on each side in
   the middle. While it stays there, a spout above it lets minions out. A rod only hits its parts.
 */
#define B_LAST_X 0x16C    /* where it came up last */
#define PART_ANIM 0x16C   /* a part's when it's hit */
#define PART_BEATEN 0x170 /* and its frame once the boss is beaten */
#define SPOUT_Y 0x16C     /* the boss's at the start. The spout is over once that changes */
#define SPOUT_TICKS 0x16E /* until the next minion */

/* What a hit does besides */
typedef enum {
    HIT_ONLY,
    HIT_PARTS,       /* BossPartHit tells the boss's parts... */
    HIT_PARTS_FIRST, /* ...or does it before the hit counts */
    HIT_SPARK,       /* a spark comes out. The original doesn't set a priority for that, so it has
                        what PlaySfx left */
} hit_does;

/* Whether there's a rod where the boss is now. It takes a hit then. */
static void boss_rod_check(uint32_t at, uint16_t dx, uint16_t dy, hit_does does)
{
    static const uint8_t ends[] = {
        [HIT_ONLY] = 0x22, [HIT_PARTS] = 0x26, [HIT_PARTS_FIRST] = 0x26, [HIT_SPARK] = 0x2A};
    uint32_t object = CurrentTask, end = at + ends[does];
    charge(at, 28);
    uint32_t player = PlayerHolding(dx, dy);
    charge(at + 0x8, 12);
    if (player) {
        charge(at + 0xA, -4 + 36);
        wr32(object + OBJ_RECORD, player);
        uint16_t prio = BossHitFlash();
        if (does == HIT_SPARK) {
            charge(at + 0x12, 28);
            ObjectAlloc((int16_t)prio, 0x71B4); /* TaskBoss19Spark */
            at += 0x8;
        }
        charge(at + 0x12, does == HIT_PARTS_FIRST ? 40 : 24);
        if (does == HIT_PARTS_FIRST) {
            wr8(BossPartHit, 0xFF);
            at += 0x4;
        }
        uint16_t hits = rd16(object + E_HITS);
        if (hits) {
            charge(at + 0x18, -4 + 16);
            wr16(object + E_HITS, (uint16_t)(hits - 1));
        }
        charge(at + 0x1C, does == HIT_PARTS ? 32 : 16);
        if (does == HIT_PARTS)
            wr8(BossPartHit, 0xFF);
        wr16(object + B_REST, 10);
    }
    charge(end, 16);
}

/* $8572 */
static void BossPartCheck(void) { boss_rod_check(0x8572, 0x20, 0x10, HIT_PARTS); }

static void move_x(int16_t d) { wr16(CurrentTask + OBJ_X, (uint16_t)(obj_x() + d)); }

/* $8538: the same where its parts are. It's moved there for that, and back. */
static void boss17_parts_check(void)
{
    charge(0x8538, 24);
    if (rd8(BossMiddle)) {
        charge(0x853E, -4 + 40);
        move_x(0x29);
        BossPartCheck();
        charge(0x8546, 40);
        move_x(-0x52);
        BossPartCheck();
        charge(0x854E, 36);
        move_x(0x29);
        return;
    }
    int16_t x = obj_x();
    charge(0x8556, 48);
    int16_t d = turned(0x8564, false, 0x30);
    charge(0x8566, 36);
    move_x(d);
    BossPartCheck();
    charge(0x856C, 32);
    wr16(CurrentTask + OBJ_X, (uint16_t)x);
}

/* A rod hits it, if none has in the last ten ticks. True after the last hit. It leaves in state 9,
   which takes so many ticks. parts is as in boss_rod_check. */
static bool boss_hit(uint32_t at, void (*check)(void), uint16_t ticks, bool parts)
{
    uint32_t object = CurrentTask;
    uint16_t rest = rd16(object + B_REST);
    charge(at, parts ? 40 : 24);
    if (parts) {
        wr8(BossPartHit, 0);
        at += 4;
    }
    if (rest) {
        charge(at + 0x6, -4 + 16);
        wr16(object + B_REST, (uint16_t)(rest - 1));
        charge(at + 0xA, 20);
        return false;
    }
    charge(at + 0xE, 20);
    check();
    charge(at + 0x10, 24);
    if (rd16(object + E_HITS)) {
        charge(at + 0xA, 20);
        return false;
    }
    charge(at + 0x16, -4 + 80);
    wr8(BossPartHit, 0);
    wr8(BossBeaten, 0xFF);
    set_state(9, ticks);
    return true;
}

/* $8508 */
static bool Boss17Hit(void) { return boss_hit(0x8508, boss17_parts_check, 300, true); }

/* $82CC: it's under the floor, and comes up somewhere else. It faces the middle, and in one of
   eight times, it's in the middle itself if it's in one of the two places there. */
static void boss17_comes_up(void)
{
    uint32_t object = CurrentTask;
    uint16_t x;
    do {
        charge(0x82CC, 20);
        uint32_t random = RandomNext();
        charge(0x82D0, 40);
        x = (uint16_t)((random & 0xC0) + 0x20);
    } while (x == rd16(object + B_LAST_X));
    charge(0x82DE, -4 + 64);
    wr16(object + OBJ_X, x);
    wr16(object + B_LAST_X, x);
    clear_flags(1);
    if (x < 0x80) {
        charge(0x82F2, -4 + 20);
        set_flags(1);
    }
    charge(0x82F8, 44);
    wr16(object + OBJ_Y, 0x118);
    uint16_t rise = (uint16_t)(rd16(BossRise) - 1);
    if (rise & 0x8000) {
        charge(0x8306, -4 + 4);
        rise = 4;
    }
    charge(0x8308, 100);
    wr16(BossRise, rise);
    wr16(object + E_TIMER, (uint16_t)(0x90 - 16 * rise));
    wr8(BossMiddle, 0);
    if (x > 0x40) {
        charge(0x8326, -4 + 20);
        if (x < 0xC0) {
            charge(0x832C, -4 + 28);
            if (!(rd16(RandomSeed) & 7)) {
                charge(0x8334, -4 + 36);
                wr8(BossMiddle, 0xFF);
                clear_flags(1);
            }
        }
    }
    charge(0x833E, 32);
    wr16(object + E_STATE, 1);
}

/* $82A8: now and then, it goes down. If it's down already, it comes up again. */
static bool Boss17Move(void)
{
    charge(0x82A8, 32);
    if (obj_y() >= 0xE0) {
        boss17_comes_up();
        return true;
    }
    charge(0x82B2, -4 + 20);
    uint32_t random = RandomNext();
    charge(0x82B6, 20);
    if (random & 0x7F) {
        charge(0x8346, 20);
        return false;
    }
    charge(0x82BE, 48);
    set_state(2, 0x90);
    return true;
}

/* $834A */
static void BossPartsOut(void)
{
    charge(0x834A, 24);
    if (!rd8(BossMiddle)) {
        charge(0x8350, -4 + 28);
        uint32_t part = ObjectSpawnChildRetry(0x8380); /* TaskBossPart */
        charge(0x8358, 40);
        wr8(part + OBJ_FLAGS, rd8(CurrentTask + OBJ_FLAGS));
        return;
    }
    charge(0x8362, 28);
    ObjectSpawnChildRetry(0x8380); /* its flags are 0, so it's the one to the left */
    charge(0x836A, 48);
    uint32_t part = ObjectSpawnChildRetry(0x8380);
    charge(0x8378, 36);
    wr8(part + OBJ_FLAGS, 1);
}

/* $8454 */
static void BossSpoutOut(void)
{
    charge(0x8454, 24);
    if (rd8(BossMiddle)) {
        charge(0x8474, 28);
        ObjectSpawnChildRetry(0x847E); /* TaskBossSpout */
        charge(0x847C, 16);
        return;
    }
    charge(0x845A, -4 + 28);
    uint32_t spout = ObjectSpawnChildRetry(0x847E);
    charge(0x8462, 32);
    int16_t d = turned(0x846C, false, 0x18);
    charge(0x846E, 32);
    wr16(spout + OBJ_X, (uint16_t)(rd16(spout + OBJ_X) + d));
}

/* A tick of the next three, in which it's drawn as it moves. True if there was none left. */
static bool boss17_time_up(uint32_t at)
{
    ObjectReappear();
    frame_set(at, 0, rd8(BossMiddle) & 1, 56);
    return time_up();
}

static void boss_at_set(void)
{
    wr16(BossAt, (uint16_t)obj_x());
    wr16(BossAt + 2, (uint16_t)obj_y());
}

/* $8268: state 1. It comes up, and then its parts and the spout come out. */
static void boss17_rises(void)
{
    charge(0x8268, 20);
    if (boss17_time_up(0x826C)) {
        charge(0x8292, 20);
        BossPartsOut();
        charge(0x8296, 20);
        BossSpoutOut();
        charge(0x829A, 48);
        set_state(11, 50);
        return;
    }
    charge(0x8280, -4 + 72);
    wr16(CurrentTask + OBJ_Y, (uint16_t)(obj_y() - 1));
    boss_at_set();
}

/* $81E4: state 2. It goes down. */
static void boss17_sinks(void)
{
    charge(0x81E4, 36);
    wr8(BossPartHit, 0);
    if (boss17_time_up(0x81EC)) {
        charge(0x8212, 48);
        set_state(11, 50);
        return;
    }
    charge(0x8200, -4 + 72);
    wr16(CurrentTask + OBJ_Y, (uint16_t)(obj_y() + 1));
    boss_at_set();
}

/* $8220: state 9. It's beaten, and shakes on its way down. */
static void boss17_leaves(void)
{
    uint32_t object = CurrentTask;
    int16_t d = 3;
    charge(0x8220, 36);
    wr8(BossPartHit, 0);
    if (boss17_time_up(0x8228)) {
        charge(0x8262, 20);
        ObjectExpire();
        charge(0x8266, 16);
        return;
    }
    charge(0x823C, -4 + 32);
    if (rd16(object + E_TIMER) & 2) {
        charge(0x8246, -4 + 4);
        d = -3;
    }
    charge(0x8248, 104);
    move_x(d);
    wr32(object + OBJ_Y, rd32(object + OBJ_Y) + 0x8000);
    boss_at_set();
}

/* $81BE: state 11. It stands there, in the background. After a while it can be hit, or goes. */
static void boss17_stands(void)
{
    uint16_t left = (uint16_t)(rd16(CurrentTask + E_TIMER) - 1);
    int before = 0;
    charge(0x81BE, 28);
    wr16(CurrentTask + E_TIMER, left);
    if (left & 0x8000) {
        charge(0x81C4, -4 + 20);
        bool is = Boss17Hit();
        charge(0x81C8, 12);
        if (!is) {
            charge(0x81CA, -4 + 20);
            is = Boss17Move();
            charge(0x81CE, 12);
        }
        if (is) {
            charge(0x81E2, 16);
            return;
        }
        before = -4;
    }
    frame_set(0x81D0, before, rd8(BossMiddle) & 1, 48);
    ObjectVanish();
    charge(0x81E2, 16);
}

/* $8198: a tick of it, by E_STATE */
static void Boss17Think(void)
{
    static const uint8_t states[] = {11, 1, 2, 9};
    if (!state_in(0x8198, states, sizeof states))
        return;
    switch (rd16(CurrentTask + E_STATE)) {
    case 1:
        boss17_rises();
        break;
    case 2:
        boss17_sinks();
        break;
    case 9:
        boss17_leaves();
        break;
    default: /* 11 */
        boss17_stands();
    }
}

/* $8122 */
void TaskBoss17(void)
{
    uint32_t object = CurrentTask;
    boss_waits(0x8122);
    charge(0x8134, -4 + 64);
    set_flags(2);
    wr16(object + TASK_PRIO, 0xFFFE);
    WaitTicks(150);
    charge(0x8148, 180);
    wr16(object + OBJ_X, 0xE0);
    wr16(object + B_LAST_X, 0xE0);
    wr16(object + B_REST, 0);
    wr16(object + OBJ_Y, 0x118);
    wr16(object + E_HITS, 20);
    wr16(BossRise, 4);
    wr8(BossMiddle, 0);
    wr8(BossPartHit, 0);
    wr8(BossBeaten, 0);
    set_state(1, 80);
    boss_runs(0x8182, Boss17Think);
}

/* $8416: a tick beside the boss, on the side that it faces */
static bool BossPartStep(void)
{
    uint16_t x = rd16(BossAt), y = rd16(BossAt + 2);
    bool right = rd8(CurrentTask + OBJ_FLAGS) & 1;
    charge(0x8416, 48);
    if (rd8(BossMiddle)) {
        charge(0x8436, 40);
        x += 0x29;
        y += 3;
        if (!right) {
            charge(0x8444, -4 + 8);
            x -= 0x52;
        }
    } else {
        charge(0x8422, -4 + 40);
        x += 0x30;
        y += 8;
        if (!right) {
            charge(0x8430, -4 + 20);
            x -= 0x60;
        }
    }
    charge(0x8448, 36);
    wr16(CurrentTask + OBJ_X, x);
    wr16(CurrentTask + OBJ_Y, y);
    return ObjectStep();
}

/* $8380: a part of it, until that's under the floor */
void TaskBossPart(void)
{
    uint32_t object = CurrentTask, anim = 0x83FC;
    uint8_t frame = 2;
    charge(0x8380, 72);
    set_flags(2);
    wr16(object + TASK_PRIO, 0xFFFF);
    if (rd8(BossMiddle)) {
        charge(0x8398, -4 + 12);
        anim = 0x83E2;
        frame = 8;
    }
    charge(0x839E, 44);
    wr8(object + OBJ_FRAME + 1, frame);
    wr32(object + PART_ANIM, anim);
    wr8(object + PART_BEATEN, frame + 2);
    for (;;) {
        charge(0x83AC, 24);
        if (rd8(BossBeaten)) {
            frame_set(0x83B2, -4, rd8(object + PART_BEATEN), 32);
        } else {
            charge(0x83BE, 24);
            if (rd8(BossPartHit)) {
                charge(0x83C4, -4 + 40);
                ObjectAnim(rd32(object + PART_ANIM), 4);
            }
        }
        charge(0x83CE, 20);
        bool expired = BossPartStep();
        charge(0x83D2, 12);
        if (expired) {
            charge(0x83DE, 12);
            break;
        }
        charge(0x83D4, -4 + 32);
        if ((int16_t)rd16(BossAt + 2) > 0xE0) {
            charge(0x83DE, -4 + 12);
            break;
        }
    }
    ObjectExit();
}

/* $84EA: a tick above the boss. It turns around all the time. */
static bool boss_spout_step(void)
{
    uint32_t object = CurrentTask;
    charge(0x84EA, 28);
    if (!(rd16(FrameCount + 2) & 4)) {
        charge(0x84F2, -4 + 20);
        wr8(object + OBJ_FLAGS, rd8(object + OBJ_FLAGS) ^ 1);
    }
    charge(0x84F8, 52);
    wr16(object + OBJ_Y, (uint16_t)(rd16(BossAt + 2) - 0x57));
    return ObjectStep();
}

/* $847E: it lets a minion out every 15 ticks while there are fewer than eight. */
void TaskBossSpout(void)
{
    uint32_t object = CurrentTask;
    charge(0x847E, 88);
    set_flags(2);
    wr16(object + TASK_PRIO, 0xFFFF);
    wr16(object + SPOUT_Y, rd16(BossAt + 2));
    ObjectAnim(0x84E4, 5);
    charge(0x849A, 16);
    wr16(object + SPOUT_TICKS, 15);
    for (;;) {
        charge(0x84A0, 28);
        if ((int16_t)rd16(BossMinions) < 8) {
            uint16_t ticks = (uint16_t)(rd16(object + SPOUT_TICKS) - 1);
            charge(0x84A8, -4 + 28);
            wr16(object + SPOUT_TICKS, ticks);
            if (!ticks) {
                charge(0x84AE, -4 + 44);
                wr16(object + SPOUT_TICKS, 15);
                uint32_t minion = ObjectSpawnChild(0x8926); /* TaskBossMinion */
                charge(0x84BC, 12);
                charge(0x84BE, -4 + 20);
                uint32_t random = RandomNext();
                charge(0x84C2, 20);
                wr8(minion + OBJ_FLAGS, random & 1);
            }
        }
        charge(0x84CA, 20);
        bool over = boss_spout_step();
        charge(0x84CE, 12);
        if (!over) {
            charge(0x84D0, -4 + 24);
            over = rd8(BossBeaten);
        }
        if (over) {
            charge(0x84E0, 12);
            break;
        }
        charge(0x84D6, -4 + 36);
        if (rd16(BossAt + 2) != rd16(object + SPOUT_Y)) {
            charge(0x84E0, -4 + 12);
            break;
        }
    }
    ObjectExit();
}

/* --- The third stage's boss --- */

/* It comes down from the top, and then goes up and down and from side to side. Now and then it
   stays where it is, and drops to the floor. Its two arms, its eyes and its mouth go with it, and
   the mouth lets minions out. */
#define B_PULL 0x170 /* what its DX gets more by in each tick: 16.16 */
#define ARM_DX 0x16C /* how far an arm is from the middle */

static void add_long(uint32_t field, uint32_t d)
{
    wr32(CurrentTask + field, rd32(CurrentTask + field) + d);
}

/* A shift to the right with the sign */
static uint32_t shifted(uint32_t v, int bits) { return (uint32_t)((int32_t)v >> bits); }

/* One of its two frames, by the ticks. The block at is the one after ObjectAnimStop. */
static void boss18_blinks(uint32_t at, int cycles, int bit)
{
    ObjectAnimStop();
    charge(at, cycles);
    wr8(CurrentTask + OBJ_FRAME + 1, rd16(FrameCount + 2) >> bit & 1);
}

/* $C5B8: when it lands. In the Amiga version the picture shakes then, and here there's only the
   rts. */
static void Quake(void) { charge(0xC5B8, 16); }

/* How a state of a boss starts in which it can be hit: a player who touches it dies (touch is
   where that is), and was_hit sees whether a rod hits it. True after the last hit, and end is the
   rts for that. */
static bool boss_beaten(uint32_t at, uint32_t end, uint32_t touch, uint16_t reach_to, hit *was_hit)
{
    charge(at, 20);
    BossTouch(touch, reach_to, reach_to);
    charge(at + 0x4, 20);
    bool is = was_hit();
    charge(at + 0x8, 12);
    if (is)
        charge(end, 16);
    return is;
}

/* $80DC */
static void Boss18RodCheck(void) { boss_rod_check(0x80DC, 0x30, 0x30, HIT_PARTS); }

/* $80AC */
static bool Boss18Hit(void) { return boss_hit(0x80AC, Boss18RodCheck, 100, true); }

static bool boss18_beaten(uint32_t at, uint32_t end)
{
    return boss_beaten(at, end, 0x810E, 0x30, Boss18Hit);
}

/* $7E1C: from side to side. Near one, it's pulled back to the other. */
static void Boss18Swing(void)
{
    uint32_t object = CurrentTask;
    int16_t x = obj_x();
    charge(0x7E1C, 32);
    if (x < 0x40) {
        charge(0x7E26, -4 + 24);
        wr32(object + B_PULL, 0x800);
    }
    charge(0x7E2E, 20);
    if (x > 0xC0) {
        charge(0x7E34, -4 + 24);
        wr32(object + B_PULL, (uint32_t)-0x800);
    }
    charge(0x7E3C, 60);
    int32_t dx = (int32_t)(rd32(object + B_PULL) + rd32(object + OBJ_DX)), most = 0x10000;
    if (dx > most) {
        charge(0x7E4C, 4);
        dx = most;
    }
    charge(0x7E4E, 24);
    if (dx < -most) {
        charge(0x7E54, 4);
        dx = -most;
    }
    charge(0x7E56, 56);
    wr32(object + OBJ_DX, (uint32_t)dx);
    add_long(OBJ_X, (uint32_t)dx);
}

/* $7E60: after a while, it stays where it is, if it's on its way up in the upper half, and slow. */
static bool Boss18HoverCheck(void)
{
    uint32_t object = CurrentTask;
    uint16_t left = rd16(object + E_TIMER);
    charge(0x7E60, 24);
    if (left) {
        charge(0x7E66, -4 + 28);
        wr16(object + E_TIMER, (uint16_t)(left - 1));
    } else {
        charge(0x7E6C, 28);
        if (rd16(object + OBJ_DY) == 0xFFFF) {
            charge(0x7E74, -4 + 32);
            if (obj_y() > 0x30) {
                charge(0x7E7E, -4 + 20);
                if (obj_y() < 0x60) {
                    charge(0x7E84, -4 + 48);
                    set_state(11, 100);
                    return true;
                }
            }
        }
    }
    charge(0x7E92, 20);
    return false;
}

/* $7C04: state 14. It comes down from above the picture. */
static void boss18_comes_in(void)
{
    charge(0x7C04, 64);
    add_long(OBJ_Y, 0x8000);
    if (obj_y() >= 0x70) {
        charge(0x7C2A, 48);
        set_state(1, 300);
        return;
    }
    charge(0x7C16, -4 + 20);
    boss18_blinks(0x7C1A, 60, 3);
}

/* $7C38: state 2. It falls, from $50 on up again, and sometimes before that. */
static void boss18_falls(void)
{
    uint32_t object = CurrentTask;
    if (boss18_beaten(0x7C38, 0x7C82))
        return;
    charge(0x7C42, -4 + 20);
    Boss18Swing();
    charge(0x7C46, 104);
    add_long(OBJ_DY, 0x1000);
    add_long(OBJ_Y, rd32(object + OBJ_DY));
    bool turns = obj_y() >= 0x50;
    if (!turns) {
        int before = 0;
        charge(0x7C60, -4 + 20);
        if (obj_y() > 0x20) {
            charge(0x7C66, -4 + 20);
            uint32_t random = RandomNext();
            charge(0x7C6A, 20);
            turns = !(random & 0x1F);
            before = -4;
        }
        if (!turns) {
            charge(0x7C70, before + 20);
            boss18_blinks(0x7C74, 44, 3);
            charge(0x7C82, 16);
            return;
        }
    }
    charge(0x7C84, 28);
    if (!rd32(object + OBJ_DX)) {
        charge(0x7C8A, -4 + 20);
        uint32_t random = RandomNext();
        charge(0x7C8E, 24);
        wr16(object + OBJ_DX, (uint16_t)((random & 2) - 1));
    }
    charge(0x7C98, 76);
    wr32(object + OBJ_DY, shifted(rd32(object + OBJ_DY), 1));
    wr16(object + E_STATE, 1);
}

/* $7CAA: state 11. It comes to a stop. */
static void boss18_hovers(void)
{
    uint32_t object = CurrentTask;
    if (boss18_beaten(0x7CAA, 0x7CF4))
        return;
    charge(0x7CB4, -4 + 44);
    wr8(BossHover, 0xFF);
    if (time_up()) {
        charge(0x7CF6, 48);
        set_state(7, 100);
        return;
    }
    charge(0x7CBE, -4 + 212);
    add_long(OBJ_DX, -shifted(rd32(object + OBJ_DX), 4));
    add_long(OBJ_X, rd32(object + OBJ_DX));
    add_long(OBJ_DY, -shifted(rd32(object + OBJ_DY), 4));
    add_long(OBJ_Y, rd32(object + OBJ_DY));
    boss18_blinks(0x7CE6, 44, 2);
    charge(0x7CF4, 16);
}

/* $7D04: state 7. It drops to the floor, and stays there for a while. */
static void boss18_drops(void)
{
    uint32_t object = CurrentTask;
    if (boss18_beaten(0x7D04, 0x7D4E))
        return;
    frame_set(0x7D0E, -4, 1, 120);
    add_long(OBJ_DY, 0x2000);
    add_long(OBJ_Y, rd32(object + OBJ_DY));
    if (obj_y() < 0x99) {
        charge(0x7D4E, 16);
        return;
    }
    charge(0x7D32, -4 + 36);
    wr16(object + OBJ_Y, 0x99);
    if (rd16(object + OBJ_DY)) {
        charge(0x7D3C, -4 + 20);
        Quake();
    }
    charge(0x7D40, 68);
    wr32(object + OBJ_DY, 0);
    wr8(object + OBJ_FRAME + 1, 0);
    if (!time_up()) {
        charge(0x7D4E, -4 + 16);
        return;
    }
    charge(0x7D50, 120);
    wr32(object + OBJ_DX, 0);
    wr32(object + OBJ_DY, 0);
    wr32(object + B_PULL, 0);
    set_state(1, 300);
}

/* $7D6A: state 1. It rises, and falls once it's at the top. */
static void boss18_rises(void)
{
    uint32_t object = CurrentTask;
    if (boss18_beaten(0x7D6A, 0x7DAE))
        return;
    charge(0x7D74, -4 + 36);
    wr8(BossHover, 0);
    Boss18Swing();
    charge(0x7D7C, 20);
    bool hovers = Boss18HoverCheck();
    charge(0x7D80, 12);
    if (hovers) {
        charge(0x7DAE, 16);
        return;
    }
    charge(0x7D82, -4 + 104);
    add_long(OBJ_DY, (uint32_t)-0x800);
    add_long(OBJ_Y, rd32(object + OBJ_DY));
    if (obj_y() > 0x18) {
        charge(0x7D9C, -4 + 20);
        boss18_blinks(0x7DA0, 44, 2);
        charge(0x7DAE, 16);
        return;
    }
    charge(0x7DB0, 20);
    uint32_t random = RandomNext();
    charge(0x7DB4, 16);
    if (random & 0x80) {
        charge(0x7DB8, -4 + 24);
        wr32(object + B_PULL, -rd32(object + B_PULL));
    }
    charge(0x7DBC, 76);
    wr32(object + OBJ_DY, shifted(rd32(object + OBJ_DY), 1));
    wr16(object + E_STATE, 2);
}

/* $7DCE: state 9. It's beaten: it goes up slowly, and then falls out of the picture. */
static void boss18_leaves(void)
{
    uint32_t object = CurrentTask;
    uint16_t left = rd16(object + E_TIMER);
    charge(0x7DCE, 24);
    if (left) {
        charge(0x7DD4, -4 + 80);
        wr16(object + E_TIMER, (uint16_t)(left - 1));
        wr32(object + OBJ_DY, 0);
        wr16(object + OBJ_Y, (uint16_t)(obj_y() - 1));
        if (obj_y() >= 0) {
            charge(0x7DE6, -4 + 32);
            wr8(object + OBJ_FRAME + 1, 0);
            return;
        }
    }
    charge(0x7DEC, 120);
    wr8(BossFalling, 0xFF);
    add_long(OBJ_DY, 0x5000);
    add_long(OBJ_Y, rd32(object + OBJ_DY));
    if (obj_y() < 500) {
        charge(0x7E0A, -4 + 32);
        wr8(object + OBJ_FRAME + 1, 1);
        return;
    }
    charge(0x7E12, 20);
    Quake();
    charge(0x7E16, 20);
    ObjectExpire();
    charge(0x7E1A, 16);
}

/* $7BCE: a tick of it, by E_STATE */
static void Boss18Think(void)
{
    static const uint8_t states[] = {2, 1, 11, 7, 9, 14};
    if (!state_in(0x7BCE, states, sizeof states))
        return;
    switch (rd16(CurrentTask + E_STATE)) {
    case 1:
        boss18_rises();
        break;
    case 2:
        boss18_falls();
        break;
    case 7:
        boss18_drops();
        break;
    case 9:
        boss18_leaves();
        break;
    case 11:
        boss18_hovers();
        break;
    default: /* 14 */
        boss18_comes_in();
    }
}

/* $7E96 */
static void BossArmsOut(void)
{
    charge(0x7E96, 28);
    uint32_t arm = ObjectSpawnChildRetry(0x7EB4); /* TaskBoss18Arm */
    charge(0x7E9E, 44);
    wr16(arm + ARM_DX, 0x24);
    arm = ObjectSpawnChildRetry(0x7EB4);
    charge(0x7EAC, 32);
    wr16(arm + ARM_DX, (uint16_t)-0x25);
}

/* $7B02 */
void TaskBoss18(void)
{
    /* what lets each of the others out, and its task: the eyes and the mouth */
    static const uint16_t others[][2] = {{0x7F98, 0x7FA0}, {0x801E, 0x8026}, {0x7EF2, 0x7EFC}};
    uint32_t object = CurrentTask;
    bool expired;
    charge(0x7B02, 48);
    wr8(BossHalfRate, 0xFF);
    wr8(BossFalling, 0);
    wr8(BossHover, 0);
    boss_waits(0x7B0E);
    charge(0x7B20, -4 + 84);
    clear_flags(1);
    set_flags(2);
    wr16(object + TASK_PRIO, 0xFF);
    WaitTicks(150);
    charge(0x7B3A, 204);
    wr16(object + OBJ_X, 0x80);
    wr16(object + B_REST, 0);
    wr32(object + B_PULL, 0);
    wr16(object + OBJ_Y, (uint16_t)-56);
    wr16(object + E_HITS, 30);
    wr8(BossPartHit, 0);
    wr8(BossBeaten, 0);
    wr16(object + E_STATE, 14);
    wr32(object + OBJ_DX, 0);
    wr32(object + OBJ_DY, 0);
    BossArmsOut();
    for (uint32_t i = 0; i < 3; i++) {
        charge(0x7B6E + 4 * i, 20);
        charge(others[i][0], 20);
        ObjectSpawnChildRetry(others[i][1]);
    }
    do {
        charge(0x7B7A, 20);
        Boss18Think();
        charge(0x7B7E, 104);
        uint16_t y = rd16(object + OBJ_Y);
        wr16(object + OBJ_Y, (uint16_t)(y - rd16(QuakeY)));
        boss_at_set();
        ObjectStep();
        charge(0x7B9A, 36);
        wr16(object + OBJ_Y, y);
        expired = ObjectExpired();
        charge(0x7BA2, 12);
    } while (!expired);
    charge(0x7BA4, -4 + 28);
    uint16_t enemies = (uint16_t)(rd16(EnemiesLeft) - 1);
    wr16(EnemiesLeft, enemies);
    if (!enemies) {
        charge(0x7BAA, -4 + 40);
        wr16(ShotEpoch, (uint16_t)(rd16(ShotEpoch) + 1));
        WaitTicks(100);
        charge(0x7BB4, 24);
        if (!rd16(EnemiesLeft)) {
            charge(0x7BBA, -4 + 16);
            wr8(LevelOver, 0xFF);
        }
    }
    charge(0x7BBE, 60);
    wr8(BossBusy, 0);
    wr8(BossHalfRate, 0);
    wr16(EnemiesLeft, (uint16_t)(rd16(EnemiesLeft) - 1)); /* once more */
    ObjectExit();
}

/* The start of an arm, an eye or the mouth */
static void boss18_part_starts(uint8_t frame)
{
    wr8(CurrentTask + OBJ_FRAME + 1, frame);
    set_flags(2);
    wr16(CurrentTask + TASK_PRIO, 0x100);
}

/* The place of something that goes with a boss, so far from it */
static void boss_part_at(int16_t dx, int16_t dy)
{
    wr16(CurrentTask + OBJ_X, (uint16_t)(rd16(BossAt) + dx));
    wr16(CurrentTask + OBJ_Y, (uint16_t)(rd16(BossAt + 2) + dy));
}

/* $7EB4 */
void TaskBoss18Arm(void)
{
    uint32_t object = CurrentTask;
    bool expired;
    charge(0x7EB4, 52);
    boss18_part_starts(14);
    do {
        charge(0x7EC6, 92);
        boss_part_at((int16_t)rd16(object + ARM_DX), -0x75);
        if (rd8(BossFalling)) {
            charge(0x7EE2, -4 + 16);
            wr8(object + OBJ_FRAME + 1, 15);
        }
        charge(0x7EE8, 20);
        expired = ObjectStep();
        charge(0x7EEC, 12);
    } while (!expired);
    charge(0x7EEE, -4 + 12);
    ObjectExit();
}

/* $7F2E: whether the mouth is open. That's for the last 19 ticks of its time. */
static bool boss18_mouth_opens(void)
{
    uint16_t left = (uint16_t)(rd16(CurrentTask + E_TIMER) - 1);
    charge(0x7F2E, -4 + 28);
    wr16(CurrentTask + E_TIMER, left);
    if (!left) {
        charge(0x7F34, -4 + 20);
        uint32_t random = RandomNext();
        charge(0x7F38, 40);
        wr16(CurrentTask + E_TIMER, (uint16_t)((random & 0x3F) + 30));
        return false;
    }
    charge(0x7F46, 32);
    return (int16_t)left < 20;
}

/* $7EFC: lets out two minions each time that it opens, one to each side. */
void TaskBoss18Mouth(void)
{
    uint32_t object = CurrentTask;
    bool expired;
    charge(0x7EFC, 68);
    boss18_part_starts(2);
    wr16(object + E_TIMER, 500);
    do {
        charge(0x7F14, 72);
        boss_part_at(0, 0);
        bool open = !rd8(BossHover);
        if (open) {
            charge(0x7F28, -4 + 24);
            open = !rd8(BossBeaten) && boss18_mouth_opens();
        }
        if (open) {
            uint16_t left = rd16(object + E_TIMER);
            charge(0x7F50, -4 + 60);
            wr8(BossBusy, 0xFF);
            clear_flags(4);
            if (left != 5)
                charge(0x7F62, -4 + 24);
            if (left == 5 || left == 15) {
                charge(0x7F6A, (left == 5 ? 0 : -4) + 36);
                uint32_t minion = ObjectSpawnChild(0x8926); /* TaskBossMinion */
                charge(0x7F74, 12);
                charge(0x7F76, -4 + 40);
                wr16(minion + OBJ_Y, (uint16_t)(rd16(minion + OBJ_Y) + 0x20));
                wr8(minion + OBJ_FLAGS, left == 5);
            }
            charge(0x7F82, 12);
        } else {
            charge(0x7F84, 36);
            wr8(BossBusy, 0);
            set_flags(4);
        }
        charge(0x7F8E, 20);
        expired = ObjectStep();
        charge(0x7F92, 12);
    } while (!expired);
    charge(0x7F94, -4 + 12);
    ObjectExit();
}

/* What an eye does while the boss isn't hit: nothing any more if it's beaten, and else it moves now
   and then. anim is where the original calls ObjectAnim. */
static void boss18_eye_idles(uint32_t at, uint8_t beaten, uint32_t anim, uint32_t moves,
                             uint16_t ticks)
{
    charge(at, -4 + 24);
    if (rd8(BossBeaten)) {
        frame_set(at + 0x1E, 0, beaten, 28);
        return;
    }
    charge(at + 0x6, -4 + 24);
    if (rd16(CurrentTask + OBJ_ANIM_TICKS))
        return;
    charge(at + 0xC, -4 + 20);
    uint32_t random = RandomNext();
    charge(at + 0x10, 20);
    if (random & 0x7F)
        return;
    charge(at + 0x16, -4 + 24);
    charge(anim, 20);
    ObjectAnim(moves, ticks);
}

/* Both of them. The upper one also moves while the mouth is open. */
static void boss18_eye(bool upper)
{
    uint32_t at = upper ? 0x8038 : 0x7FB2, anim = upper ? 0x808E : 0x7FFA;
    bool expired;
    charge(upper ? 0x8026 : 0x7FA0, 52);
    boss18_part_starts(upper ? 3 : 8);
    do {
        charge(at, 80);
        boss_part_at(0, upper ? -0x20 : -0x11);
        if (rd8(BossPartHit)) {
            charge(anim - 0x6, 12);
            charge(anim, 20);
            ObjectAnim(upper ? 0x80A6 : 0x8008, upper ? 20 : 6);
        } else if (upper) {
            charge(0x8050, -4 + 24);
            if (rd8(BossBusy)) {
                charge(0x8080, 24);
                charge(anim, 20);
                ObjectAnim(0x809C, 6);
            } else {
                boss18_eye_idles(0x8056, 6, anim, 0x80A9, 10);
            }
        } else {
            boss18_eye_idles(0x7FCA, 9, anim, 0x8016, 6);
        }
        charge(anim + 0x4, 20);
        expired = ObjectStep();
        charge(anim + 0x8, 12);
    } while (!expired);
    charge(anim + 0xA, -4 + 12);
    ObjectExit();
}

/* $7FA0 and $8026 */
void TaskBoss18EyeLow(void) { boss18_eye(false); }
void TaskBoss18EyeHigh(void) { boss18_eye(true); }

/* --- The last stage's boss --- */

/* It has four forms, and lets out the next one each time that it's beaten. Four parts show it
   changing then. The first form jumps on the floor, always to a player. The second one flies, and
   goes up and down over them. The third one stays in one place for a while, and then in another,
   with a halo and two hands that shoot. The fourth one is a face in the background. Its mouth spits
   fireballs, and with its eyes it lets drops fall. */
#define PART_FRAMES 0x16C /* a part's: a byte for each BossPose. With bit 7, it isn't drawn */
#define FALL_POSES 0x16C  /* bits of BossPose that change */
#define B_DX_SET 0x16C    /* the second form has chosen a side in this state */
#define PART_TICKS 0x16C  /* a hand's or the mouth's, until it starts again */
#define SHOT_TICKS 0x16C  /* a drop's or a fireball's until it comes out, and a fireball's since */

/* $6D40 */
static void Boss19RodCheck(void) { boss_rod_check(0x6D40, 0x18, 0xC, HIT_ONLY); }

/* $6D14 */
static bool Boss19Hit(void) { return boss_hit(0x6D14, Boss19RodCheck, 100, false); }

static bool boss19_beaten(uint32_t at, uint32_t end)
{
    return boss_beaten(at, end, 0x6EDA, 0x18, Boss19Hit);
}

/* $6D64: it stays in the level. */
static void Boss19Move(void)
{
    uint32_t object = CurrentTask;
    charge(0x6D64, 112);
    add_long(OBJ_Y, rd32(object + OBJ_DY));
    add_long(OBJ_X, rd32(object + OBJ_DX));
    int16_t x = obj_x();
    if (x < 8) {
        charge(0x6D7E, -4 + 16);
        wr16(object + OBJ_X, 8);
    }
    charge(0x6D84, 20);
    if (x > 0xF8) {
        charge(0x6D8A, -4 + 16);
        wr16(object + OBJ_X, 0xF8);
    }
    charge(0x6D90, 16);
}

/* $6C9C and $6D04: its frame, or the one for a while after a hit */
static void boss19_frame(uint32_t at, uint8_t frame)
{
    if (rd16(CurrentTask + B_REST)) {
        charge(at, -4 + 4);
        frame = 2;
    }
    charge(at + 0x2, 12);
    wr8(CurrentTask + OBJ_FRAME + 1, frame);
    charge(at + 0x6, 16);
}

/* $6C18: state 14. It blinks where it comes in. */
static void boss19_comes_in(void)
{
    uint32_t object = CurrentTask;
    charge(0x6C18, 28);
    if (time_up()) {
        charge(0x6C34, 32);
        wr16(object + E_STATE, 2);
        return;
    }
    charge(0x6C1E, -4 + 24);
    if (!rd8(FrameSkip)) {
        charge(0x6C24, -4 + 20);
        wr8(object + OBJ_FLAGS, rd8(object + OBJ_FLAGS) ^ 4);
    }
    frame_set(0x6C2A, 0, 0, 32);
}

/* $6C56: state 2. It falls, and jumps from the floor. */
static void boss19_falls(void)
{
    uint32_t object = CurrentTask;
    if (boss19_beaten(0x6C56, 0x6CA2))
        return;
    charge(0x6C60, -4 + 68);
    add_long(OBJ_DY, 0x6000);
    if ((int32_t)rd32(object + OBJ_DY) > 0x40000) {
        charge(0x6C72, -4 + 24);
        wr32(object + OBJ_DY, 0x40000);
    }
    charge(0x6C7A, 20);
    Boss19Move();
    charge(0x6C7E, 28);
    if (obj_y() < 0xC0) {
        uint8_t frame = 1;
        charge(0x6C86, -4 + 20);
        ObjectAnimStop();
        charge(0x6C8A, 32);
        if ((int16_t)rd16(object + OBJ_DY) < 2) {
            charge(0x6C94, -4 + 4);
            frame = 0;
        }
        charge(0x6C96, 24);
        boss19_frame(0x6C9C, frame);
        return;
    }
    charge(0x6CA4, 20);
    uint32_t player = PlayerPick(), dx = 0x10000;
    charge(0x6CA8, 60);
    wr32(object + E_TARGET, player);
    if ((int16_t)(rd16(player + P_X) - obj_x()) < 0) {
        charge(0x6CBA, -4 + 12);
        dx = -dx;
    }
    charge(0x6CBE, 36);
    wr32(object + OBJ_DX, dx);
    uint32_t random = RandomNext();
    charge(0x6CC6, 92);
    wr32(object + OBJ_DY, -(((random & 3) + 5) << 16));
    set_state(1, 10);
}

/* $6CE4: state 1. It goes up. */
static void boss19_jumps(void)
{
    if (boss19_beaten(0x6CE4, 0x6D0A))
        return;
    charge(0x6CEE, -4 + 20);
    Boss19Move();
    charge(0x6CF2, 28);
    if (time_up()) {
        charge(0x6D0C, 32);
        wr16(CurrentTask + E_STATE, 2);
        return;
    }
    charge(0x6CF8, -4 + 20);
    ObjectAnimStop();
    charge(0x6CFC, 28);
    boss19_frame(0x6D04, 0);
}

/* $6E38 */
void Boss19Parts(void)
{
    if (ORIGINAL(0x6E38))
        return;
    charge(0x6E38, 20);
    for (uint32_t i = 0; i < 4; i++) {
        charge(0x6E40, 40);
        uint32_t part = ObjectSpawnChildRetry(0x6E9C); /* TaskBoss19Part */
        charge(0x6E4A, 60);
        wr32(part + PART_FRAMES, 0x6E5C + 16 * i);
    }
    charge(0x6E58, -4 + 24);
}

/* $6E9C: it goes with the boss until that has changed. */
void TaskBoss19Part(void)
{
    uint32_t object = CurrentTask;
    bool expired = false;
    charge(0x6E9C, 20);
    ObjectAnimStop();
    do {
        charge(0x6EA0, 92);
        boss_part_at(0, 0);
        clear_flags(4);
        uint16_t pose = rd16(BossPose);
        if (!pose)
            break;
        charge(0x6EBA, -4 + 52);
        uint8_t frame = rd8(rd32(object + PART_FRAMES) + pose);
        wr8(object + OBJ_FRAME + 1, frame);
        if (frame & 0x80) {
            charge(0x6EC6, -4 + 20);
            set_flags(4);
        }
        charge(0x6ECC, 20);
        expired = ObjectStep();
        charge(0x6ED0, 12);
    } while (!expired);
    charge(0x6ED2, expired ? -4 + 20 : 20);
    ObjectStep();
    charge(0x6ED6, 12);
    ObjectExit();
}

/* State 9. The form is beaten, and lets out next, while its parts show it changing. at is the block
   after the one that does that, which the caller has charged. */
static void boss19_changes(uint32_t at, uint32_t next, uint16_t pose)
{
    ObjectSpawnChildRetry(next);
    charge(at, 52);
    wr16(EnemiesLeft, (uint16_t)(rd16(EnemiesLeft) + 1));
    wr16(BossPose, pose);
    Boss19Parts();
    charge(at + 0xE, 12);
    ObjectExpire();
}

/* $6BF2: a tick of it, by E_STATE */
static void Boss19Think(void)
{
    static const uint8_t states[] = {14, 1, 2, 9};
    if (!state_in(0x6BF2, states, sizeof states))
        return;
    switch (rd16(CurrentTask + E_STATE)) {
    case 1:
        boss19_jumps();
        break;
    case 2:
        boss19_falls();
        break;
    case 9:
        charge(0x6C3C, 28);
        boss19_changes(0x6C44, 0x6EEE, 9); /* TaskBoss19B */
        break;
    default: /* 14 */
        boss19_comes_in();
    }
}

/* How each form goes on, up to its end */
static void boss19_runs(uint32_t at, void (*think)(void))
{
    bool expired;
    do {
        charge(at, 20);
        think();
        charge(at + 0x4, 60);
        boss_at_set();
        expired = ObjectStep();
        charge(at + 0x14, 12);
    } while (!expired);
    charge(at + 0x16, -4 + 60);
    wr8(BossBusy, 0);
    wr8(BossHalfRate, 0);
    wr16(EnemiesLeft, (uint16_t)(rd16(EnemiesLeft) - 1));
    ObjectExit();
}

/* $6B5C */
void TaskBoss19(void)
{
    uint32_t object = CurrentTask;
    boss_waits(0x6B5C);
    charge(0x6B6E, -4 + 100);
    clear_flags(1);
    set_flags(2);
    wr16(object + TASK_PRIO, 0);
    wr16(BossPose, 1);
    WaitTicks(150);
    charge(0x6B8C, 20);
    uint32_t player = PlayerPick();
    charge(0x6B90, 208);
    wr32(object + E_TARGET, player);
    wr16(object + B_REST, 0);
    wr16(object + 0x16C, 0x80); /* only its next forms use that */
    wr16(object + OBJ_X, 0x88);
    wr16(object + OBJ_Y, 0x20);
    wr16(object + E_HITS, 15);
    wr8(BossPartHit, 0);
    wr8(BossBeaten, 0);
    set_state(14, 100);
    wr32(object + OBJ_DX, 0);
    wr32(object + OBJ_DY, 0);
    boss19_runs(0x6BCC, Boss19Think);
}

/* How each of the next forms starts. cycles are those of the block after PlayerPick. */
static void boss19_form_starts(uint32_t at, uint16_t hits, uint8_t frame, int cycles)
{
    uint32_t object = CurrentTask;
    charge(at, 28);
    ObjectWatch(EnemyEpoch);
    charge(at + 0x8, 168);
    set_flags(2);
    wr16(object + TASK_PRIO, 0);
    wr16(object + B_REST, 0);
    wr16(object + E_HITS, hits);
    wr8(BossPartHit, 0);
    wr8(BossBeaten, 0);
    set_state(14, 200);
    wr8(object + OBJ_FRAME + 1, frame);
    uint32_t player = PlayerPick();
    charge(at + 0x3A, cycles);
    wr32(object + E_TARGET, player);
    wr32(object + OBJ_DX, 0);
    wr32(object + OBJ_DY, 0);
}

/* A pixel to there, for its X or its Y. at is where the original goes on if it isn't there yet. */
static void pixel_to(uint32_t at, uint32_t field, uint16_t to)
{
    int16_t from = (int16_t)rd16(CurrentTask + field);
    if (from == (int16_t)to)
        return;
    charge(at, -4 + 12);
    bool up = from < (int16_t)to;
    charge(at + (up ? 0x8 : 0x2), up ? 16 : -4 + 28);
    wr16(CurrentTask + field, (uint16_t)(from + (up ? 1 : -1)));
}

/* State 14 of the next forms. It isn't drawn, and goes to its place. Near the end, its parts change
   between two poses. Then it's there, in that frame and that state. */
static void boss19_form_comes(uint32_t at, uint16_t x, uint16_t y, uint16_t poses, uint8_t frame,
                              uint16_t state)
{
    uint32_t object = CurrentTask;
    charge(at, 28);
    if (time_up()) {
        charge(at + 0x4C, 116);
        wr16(BossPose, 0);
        clear_flags(4);
        wr8(object + OBJ_FRAME + 1, frame);
        wr8(object + B_DX_SET, 0);
        set_state(state, 150);
        return;
    }
    charge(at + 0x6, -4 + 48);
    set_flags(4);
    pixel_to(at + 0x14, OBJ_Y, y);
    charge(at + 0x20, 28);
    pixel_to(at + 0x28, OBJ_X, x);
    charge(at + 0x34, 28);
    uint16_t left = rd16(object + E_TIMER);
    if (left <= 0x60) {
        charge(at + 0x3C, -4 + 28);
        if (!(left & 7)) {
            charge(at + 0x44, -4 + 20);
            wr16(BossPose, rd16(BossPose) ^ poses);
        }
    }
    charge(at + 0x4A, 16);
}

/* $7188 */
static void Boss19BRodCheck(void) { boss_rod_check(0x7188, 0x18, 0x18, HIT_SPARK); }

/* $715C */
static bool Boss19BHit(void) { return boss_hit(0x715C, Boss19BRodCheck, 100, false); }

/* $71B4: where the second form is hit */
void TaskBoss19Spark(void)
{
    uint32_t object = CurrentTask;
    bool expired;
    int left = 20;
    charge(0x71B4, 64);
    set_flags(2);
    wr16(object + TASK_PRIO, 0);
    wr8(object + OBJ_FRAME + 1, 11);
    do {
        charge(0x71C8, 68);
        boss_part_at(0, 0);
        expired = ObjectStep();
        charge(0x71DA, 12);
        if (expired)
            break;
        charge(0x71DC, -4 + 24);
    } while (--left);
    charge(0x71E0, expired ? 20 : -4 + 20);
    ObjectExit();
}

/* $71E6: it moves, and near a side, it's pulled back. */
static void Boss19Drift(void)
{
    uint32_t object = CurrentTask;
    charge(0x71E6, 112);
    add_long(OBJ_Y, rd32(object + OBJ_DY));
    add_long(OBJ_X, rd32(object + OBJ_DX));
    int16_t x = obj_x();
    if (x < 8) {
        charge(0x7200, -4 + 32);
        add_long(OBJ_DX, 0x2000);
    }
    charge(0x7208, 20);
    if (x > 0xF8) {
        charge(0x720E, -4 + 32);
        add_long(OBJ_DX, (uint32_t)-0x2000);
    }
    charge(0x7216, 16);
}

/* $7084 and $711A: it flaps, unless it falls fast. */
static void boss19_flies(uint32_t at, uint32_t anim)
{
    uint32_t object = CurrentTask;
    charge(at, 20);
    Boss19Drift();
    charge(at + 0x4, 28);
    if ((int16_t)rd16(object + OBJ_DY) > 1) {
        frame_set(at + 0xC, -4, 10, 28);
    } else {
        charge(at + 0x18, 40);
        if (rd32(object + OBJ_ANIM_START) != anim) {
            charge(at + 0x24, 20);
            ObjectAnim(anim, 8);
        }
    }
    charge(at + 0x28, 16);
}

/* $70AE: it goes up, and comes down again after a while. */
static void boss19_turns_up(void)
{
    uint32_t object = CurrentTask;
    charge(0x70AE, 112);
    wr32(object + OBJ_DX, 0);
    wr32(object + OBJ_DY, (uint32_t)-0x40000);
    wr8(object + B_DX_SET, 0);
    set_state(2, 75);
}

/* $7008: state 1. It's high up, and flies to the other player. Once it's over that one, or after a
   while, it turns up. */
static void boss19_flies_high(void)
{
    uint32_t object = CurrentTask, player;
    charge(0x7008, 20);
    BossTouch(0x7218, 0x18, 0x20);
    charge(0x700C, 28);
    if (time_up()) {
        boss19_turns_up();
        return;
    }
    charge(0x7014, 28);
    if (rd16(object + E_TIMER) <= 330) {
        charge(0x701C, -4 + 52);
        player = rd32(object + E_TARGET);
        cpu_set_a4(player);
        uint16_t off = distance(0x702A, rd16(player + P_X), (uint16_t)obj_x());
        charge(0x702C, 16);
        if (off <= 4) {
            boss19_turns_up();
            return;
        }
        charge(0x7030, -4 + 20);
    } else {
        charge(0x7030, 20);
    }
    bool beaten = Boss19BHit();
    charge(0x7034, 12);
    if (beaten) {
        charge(0x70AC, 16);
        return;
    }
    charge(0x7036, -4 + 28);
    if (obj_y() >= 0x50) {
        charge(0x707C, 32);
        add_long(OBJ_DY, (uint32_t)-0x1000);
    } else {
        charge(0x703E, -4 + 56);
        add_long(OBJ_DY, 0x4000);
        if ((int16_t)rd16(object + OBJ_DY) >= 0) {
            charge(0x704C, -4 + 24);
            wr32(object + OBJ_DY, 0);
        }
        charge(0x7050, 24);
        if (!rd8(object + B_DX_SET)) {
            uint32_t dx = 0x10000;
            charge(0x7056, -4 + 52);
            wr8(object + B_DX_SET, 0xFF);
            player = rd32(object + E_TARGET);
            cpu_set_a4(player);
            player = PlayerOther(player);
            charge(0x7062, 60);
            wr32(object + E_TARGET, player);
            if ((int16_t)rd16(player + P_X) < obj_x()) {
                charge(0x7074, -4 + 8);
                dx = -dx;
            }
            charge(0x7076, 28);
            wr32(object + OBJ_DX, dx);
        }
    }
    boss19_flies(0x7084, 0x70CC);
}

/* $70D2: state 2. It comes down, and flies over the floor to the side that's farther away. */
static void boss19_flies_low(void)
{
    uint32_t object = CurrentTask;
    charge(0x70D2, 20);
    BossTouch(0x7218, 0x18, 0x20);
    charge(0x70D6, 28);
    if (time_up()) {
        charge(0x7144, 64);
        wr8(object + B_DX_SET, 0);
        set_state(1, 400);
        return;
    }
    charge(0x70DE, 20);
    bool beaten = Boss19BHit();
    charge(0x70E2, 12);
    if (beaten) {
        charge(0x7142, 16);
        return;
    }
    charge(0x70E6, 28);
    if (obj_y() <= 0xAA) {
        charge(0x7112, 32);
        add_long(OBJ_DY, 0x3000);
    } else {
        charge(0x70EE, -4 + 48);
        wr32(object + OBJ_DY, 0);
        if (!rd8(object + B_DX_SET)) {
            uint32_t dx = 0x18000;
            charge(0x70F8, -4 + 56);
            wr8(object + B_DX_SET, 0xFF);
            if (obj_x() > 0x80) {
                charge(0x710A, -4 + 8);
                dx = -dx;
            }
            charge(0x710C, 28);
            wr32(object + OBJ_DX, dx);
        }
    }
    boss19_flies(0x711A, 0x7156);
}

/* $6F5A: a tick of the second form, by E_STATE */
static void Boss19BThink(void)
{
    static const uint8_t states[] = {14, 1, 2, 9};
    if (!state_in(0x6F5A, states, sizeof states))
        return;
    switch (rd16(CurrentTask + E_STATE)) {
    case 1:
        boss19_flies_high();
        break;
    case 2:
        boss19_flies_low();
        break;
    case 9:
        charge(0x6FEE, 28);
        boss19_changes(0x6FF6, 0x722C, 10); /* TaskBoss19C */
        break;
    default: /* 14 */
        boss19_form_comes(0x6F80, 0x88, 0x20, 11, 7, 2);
    }
}

/* $6EEE */
void TaskBoss19B(void)
{
    boss19_form_starts(0x6EEE, 8, 2, 64);
    boss19_runs(0x6F34, Boss19BThink);
}

/* $73CA: now and then, it picks a place that isn't close. In state 12 it goes there. */
static void Boss19Jump(void)
{
    uint32_t object = CurrentTask;
    uint16_t x, y;
    charge(0x73CA, 20);
    uint32_t random = RandomNext();
    charge(0x73CE, 20);
    if (random & 0x3F) {
        charge(0x7436, 16);
        return;
    }
    for (int before = -4;; before = 0) {
        charge(0x73D4, before + 20);
        random = RandomNext();
        charge(0x73D8, 44);
        x = random >> 16 & 0xFF;
        uint16_t up = random & 0x3F;
        if (up <= 16) {
            charge(0x73EA, -4 + 4);
            up = 0;
        }
        charge(0x73EC, 32);
        y = (uint16_t)(0x90 - up);
        if (x <= 0x28)
            continue;
        charge(0x73F8, -4 + 20);
        if (x >= 0xD8)
            continue;
        charge(0x73FE, -4 + 28);
        uint16_t off = distance(0x7406, x, (uint16_t)obj_x());
        charge(0x7408, 28);
        off = (uint16_t)(off + distance(0x7410, y, (uint16_t)obj_y()));
        charge(0x7412, 24);
        if (off >= 0x60)
            break;
    }
    charge(0x741A, -4 + 80);
    wr16(object + OBJ_DX, x); /* the place where it's seen next */
    wr16(object + OBJ_DY, y);
    wr16(object + OBJ_DX + 2, x); /* and where it ends up */
    wr16(object + OBJ_DY + 2, y);
    set_state(12, 80);
    charge(0x7436, 16);
}

/* $7464 */
static void Boss19CRodCheck(void) { boss_rod_check(0x7464, 0x18, 0x40, HIT_PARTS_FIRST); }

/* $7438 */
static bool Boss19CHit(void) { return boss_hit(0x7438, Boss19CRodCheck, 100, false); }

/* $7356: state 11. It stays there, and its hands are at work. */
static void boss19_stays(void)
{
    uint32_t object = CurrentTask;
    charge(0x7356, 20);
    BossTouch(0x768C, 0x20, 0x40);
    charge(0x735A, 36);
    wr8(BossBusy, 0xFF);
    Boss19CHit();
    charge(0x7362, 28);
    int16_t left = (int16_t)(rd16(object + E_TIMER) - 1);
    wr16(object + E_TIMER, (uint16_t)left);
    if (left < 0) {
        charge(0x7368, -4 + 20);
        Boss19Jump();
    }
    frame_set(0x736C, 0, 12, 32);
}

/* The upper words of two fields change places. */
static void swap_words(uint32_t a, uint32_t b)
{
    uint16_t was = rd16(a);
    wr16(a, rd16(b));
    wr16(b, was);
}

/* $7378: state 12. It's here and there by turns, and then only there. */
static void boss19_goes_there(void)
{
    uint32_t object = CurrentTask;
    charge(0x7378, 44);
    wr8(BossBusy, 0);
    uint16_t left = (uint16_t)(rd16(object + E_TIMER) - 1);
    wr16(object + E_TIMER, left);
    if (!left) {
        charge(0x73B0, 88);
        wr16(object + OBJ_X, rd16(object + OBJ_DX + 2));
        wr16(object + OBJ_Y, rd16(object + OBJ_DY + 2));
        set_state(11, 250);
        return;
    }
    frame_set(0x7382, -4, 12, 40);
    if (!rd8(FrameSkip)) {
        charge(0x7392, -4 + 88);
        swap_words(object + OBJ_X, object + OBJ_DX);
        swap_words(object + OBJ_Y, object + OBJ_DY);
    }
    charge(0x73AE, 16);
}

/* $72A4: a tick of the third form, by E_STATE */
static void Boss19CThink(void)
{
    static const uint8_t states[] = {14, 11, 12, 9};
    if (!state_in(0x72A4, states, sizeof states))
        return;
    switch (rd16(CurrentTask + E_STATE)) {
    case 9: /* its shots end, too */
        charge(0x7338, 44);
        wr16(ShotEpoch, (uint16_t)(rd16(ShotEpoch) + 1));
        boss19_changes(0x7344, 0x76A0, 11); /* TaskBoss19D */
        break;
    case 11:
        boss19_stays();
        break;
    case 12:
        boss19_goes_there();
        break;
    default: /* 14 */
        boss19_form_comes(0x72CA, 0x80, 0x90, 9, 12, 11);
    }
}

/* $75C4: what goes with a form waits until that has changed. */
static void Boss19WaitPose(void)
{
    do {
        charge(0x75C4, 20);
        WaitFrame();
        charge(0x75C8, 24);
    } while (rd16(BossPose));
    charge(0x75CE, -4 + 16);
}

/* How something starts that goes with a form, and a tick of it where that is. It's over once that
   returns false: the form changes. */
static void boss19_part_starts(uint32_t at, int cycles)
{
    Boss19WaitPose();
    charge(at, cycles);
    set_flags(2);
    wr16(CurrentTask + TASK_PRIO, 0);
}
static bool boss19_part_goes(uint32_t at)
{
    charge(at, 72);
    boss_part_at(0, 0);
    return !rd16(BossPose);
}

/* $7494: the third form's halo */
void TaskBoss19Halo(void)
{
    uint32_t object = CurrentTask;
    bool expired = false;
    charge(0x7494, 20);
    boss19_part_starts(0x7498, 36);
    do {
        if (!boss19_part_goes(0x74A2))
            break;
        charge(0x74B6, -4 + 40);
        if (rd32(object + OBJ_ANIM_START) != 0x74D0) {
            charge(0x74C2, 20);
            ObjectAnim(0x74D0, 15);
        }
        charge(0x74C6, 20);
        expired = ObjectStep();
        charge(0x74CA, 12);
    } while (!expired);
    charge(0x74CC, expired ? -4 + 12 : 12);
    ObjectExit();
}

/* $756E: five minions of bank 27 out of a hand, so far from it. They fly apart. */
static void Boss19Shots(int16_t dx, int16_t dy, uint8_t flags)
{
    uint16_t angle = 0x28;
    charge(0x756E, 44);
    for (int left = 5; left; left--) {
        charge(0x757A, 28);
        uint32_t shot = ObjectSpawnChild(0x8926); /* TaskBossMinion */
        charge(0x7582, 12);
        charge(0x7584, -4 + 72);
        circle_point speed = CirclePoint(angle, 0x100);
        angle += 12;
        charge(0x7598, 136);
        wr32(shot + OBJ_DX, speed.x);
        wr32(shot + OBJ_DY, speed.y);
        wr16(shot + OBJ_X, (uint16_t)(rd16(shot + OBJ_X) + dx));
        wr16(shot + OBJ_Y, (uint16_t)(rd16(shot + OBJ_Y) + dy));
        wr8(shot + OBJ_FLAGS, rd8(shot + OBJ_FLAGS) | flags);
        wr8(shot + OBJ_FRAME, 27);
        charge(0x75BA, 24);
    }
    charge(0x75BE, -4 + 24);
}

/* A hand of the third form. While that stays in a place, it shoots every 200 ticks. */
static void boss19_hand(bool right)
{
    uint32_t object = CurrentTask, at = right ? 0x75E8 : 0x74FE, step = right ? 0x7648 : 0x755C,
             shoots = right ? 0x7652 : 0x7566;
    bool expired = false;
    charge(right ? 0x75D8 : 0x74EC, 20);
    boss19_part_starts(at - 0xE, 52);
    wr16(object + PART_TICKS, 0);
    do {
        if (!boss19_part_goes(at))
            break;
        charge(at + 0x14, -4 + 24);
        uint16_t left = rd16(object + PART_TICKS);
        if (!rd8(BossBusy)) {
            charge(at + 0x28, 36);
            wr16(object + PART_TICKS, 0);
            ObjectAnimStop();
            charge(at + 0x30, 28);
            wr8(object + OBJ_FRAME + 1, right ? 16 : 19);
        } else {
            charge(at + 0x1A, -4 + 24);
            if (!left) {
                charge(at + 0x20, -4 + 28);
                wr16(object + PART_TICKS, 200);
            } else {
                charge(at + 0x38, 44);
                wr16(object + PART_TICKS, --left);
                if (left == 70) {
                    charge(at + 0x44, -4 + 32);
                    ObjectAnim(shoots, 10);
                }
                charge(at + 0x4E, 28);
                if (left == 30) {
                    charge(at + 0x56, -4 + 32);
                    Boss19Shots(right ? 0x1C : -0x10, right ? -0x1A : -2, right);
                }
            }
        }
        charge(step, 20);
        expired = ObjectStep();
        charge(step + 0x4, 12);
    } while (!expired);
    charge(step + 0x6, expired ? -4 + 12 : 12);
    ObjectExit();
}

/* $74EC and $75D8 */
void TaskBoss19HandL(void) { boss19_hand(false); }
void TaskBoss19HandR(void) { boss19_hand(true); }

/* What starts something that goes with a form. Its task is right behind that. */
static void boss19_lets_out(uint32_t at)
{
    charge(at, 20);
    ObjectSpawnChildRetry(at + 0x8);
}

/* $722C */
void TaskBoss19C(void)
{
    boss19_form_starts(0x722C, 15, 7, 84);
    boss19_lets_out(0x748C); /* TaskBoss19Halo */
    charge(0x7276, 20);
    boss19_lets_out(0x74E4); /* TaskBoss19HandL */
    charge(0x727A, 20);
    boss19_lets_out(0x75D0); /* TaskBoss19HandR */
    boss19_runs(0x727E, Boss19CThink);
}

/* $6D92 */
void Boss19Beaten(void)
{
    if (ORIGINAL(0x6D92))
        return;
    charge(0x6D92, 52);
    wr8(GameWon, 0xFF);
    wr16(EnemiesLeft, (uint16_t)(rd16(EnemiesLeft) + 1));
    ObjectSpawnChildRetry(0x6DA2); /* TaskBoss19Fall */
}

/* $6E14: its parts change between two poses. */
static void Boss19Flicker(uint16_t poses)
{
    uint32_t object = CurrentTask;
    charge(0x6E14, 24);
    wr16(object + FALL_POSES, poses);
    for (int i = 0; i < 11; i++) {
        charge(0x6E1C, 24);
        WaitTicks(8);
        charge(0x6E22, 52);
        wr16(BossPose, rd16(BossPose) ^ rd16(object + FALL_POSES));
    }
    charge(0x6E2E, -4 + 24);
}

/* $6DA2: the last form is beaten. It's its first one again, which falls to the floor and lies
   there. */
void TaskBoss19Fall(void)
{
    uint32_t object = CurrentTask;
    bool expired;
    charge(0x6DA2, 36);
    wr16(SongRequest, 0);
    Boss19Parts();
    charge(0x6DAA, 40);
    wr16(BossPose, 12);
    Boss19Flicker(7);
    charge(0x6DB4, 24);
    Boss19Flicker(1);
    charge(0x6DB8, 24);
    Boss19Flicker(3);
    charge(0x6DBC, 56);
    wr16(BossPose, 0);
    wr8(object + OBJ_FRAME + 1, 1);
    wr32(object + OBJ_DY, 0);
    do {
        charge(0x6DCA, 20);
        expired = ObjectStep();
        charge(0x6DCE, 12);
        if (expired)
            break;
        charge(0x6DD0, -4 + 100);
        add_long(OBJ_DY, 0x2000);
        add_long(OBJ_Y, rd32(object + OBJ_DY));
    } while (obj_y() < 0xC0);
    if (!expired) {
        charge(0x6DE8, -4 + 56);
        wr16(object + OBJ_Y, 0xC0);
        wr8(object + OBJ_FRAME + 1, 3);
        ObjectSteps(100);
        charge(0x6DFA, 32);
        ObjectAnim(0x6E32, 10);
        charge(0x6E04, 28);
        ObjectSteps(200);
    }
    charge(0x6E0C, 28);
    wr16(EnemiesLeft, (uint16_t)(rd16(EnemiesLeft) - 1));
    ObjectExit();
}

/* $77F8 */
static void Boss19DRodCheck(void) { boss_rod_check(0x77F8, 0x20, 0x60, HIT_PARTS_FIRST); }

/* $77CC */
static bool Boss19DHit(void) { return boss_hit(0x77CC, Boss19DRodCheck, 100, false); }

/* $7714: a tick of the fourth form, by E_STATE */
static void Boss19DThink(void)
{
    static const uint8_t states[] = {14, 11, 9};
    if (!state_in(0x7714, states, sizeof states))
        return;
    switch (rd16(CurrentTask + E_STATE)) {
    case 9: /* its shots end, too, and the game is won */
        charge(0x77A0, 36);
        wr16(ShotEpoch, (uint16_t)(rd16(ShotEpoch) + 1));
        ObjectReappear();
        charge(0x77A8, 20);
        Boss19Beaten();
        charge(0x77AC, 28);
        WaitTicks(500);
        charge(0x77B4, 12);
        ObjectExpire();
        break;
    case 11:
        charge(0x77B8, 20);
        Boss19DHit();
        frame_set(0x77BC, 0, 22, 36);
        ObjectVanish();
        charge(0x77CA, 16);
        break;
    default: /* 14 */
        boss19_form_comes(0x7732, 0x80, 0x70, 15, 22, 11);
    }
}

/* $7A5A: a fireball comes out of the mouth. It flies to the floor, and along that to a side. */
void TaskBoss19Fireball(void)
{
    uint32_t object = CurrentTask;
    bool expired;
    charge(0x7A5A, 28);
    ObjectWatch(ShotEpoch);
    charge(0x7A62, 52);
    wr16(object + OBJ_Y, (uint16_t)(obj_y() - 0x3C));
    WaitTicks((int16_t)rd16(object + SHOT_TICKS));
    charge(0x7A70, 68);
    wr8(object + OBJ_FRAME, 27);
    set_flags(2);
    wr16(object + TASK_PRIO, 0xFF);
    wr16(object + SHOT_TICKS, 0);
    do {
        charge(0x7A86, 60);
        uint16_t ticks = (uint16_t)(rd16(object + SHOT_TICKS) + 1), frame = ticks >> 3;
        wr16(object + SHOT_TICKS, ticks);
        if (frame >= 3) { /* it's as large as it gets, and flickers */
            int before = -4;
            do {
                charge(0x7A96, before + 20);
                frame = RandomNext() & 3;
                charge(0x7A9A, 20);
                before = 0;
            } while (!frame);
            charge(0x7AA0, -4 + 4);
            frame += 2;
        }
        charge(0x7AA2, 40);
        wr8(object + OBJ_FRAME + 1, (uint8_t)(frame + 3));
        if (!rd8(FrameSkip)) {
            charge(0x7AAE, -4 + 20);
            wr8(object + OBJ_FLAGS, rd8(object + OBJ_FLAGS) ^ 1);
        }
        charge(0x7AB4, 108);
        add_long(OBJ_X, rd32(object + OBJ_DX));
        add_long(OBJ_Y, rd32(object + OBJ_DY));
        deadly(0x7ACA, 16);
        charge(0x7AD0, 20);
        expired = ObjectStep();
        charge(0x7AD4, 12);
        if (expired)
            break;
        charge(0x7AD6, -4 + 28);
        if (obj_y() > 0xC8) {
            uint32_t dx = 0x10000;
            charge(0x7ADE, -4 + 32);
            if ((int16_t)rd16(object + OBJ_DX) < 0) {
                charge(0x7AE8, -4 + 8);
                dx = -dx;
            }
            charge(0x7AEA, 40);
            wr32(object + OBJ_DX, dx);
            wr32(object + OBJ_DY, 0);
        }
        charge(0x7AF2, 28);
    } while (rd16(object + OBJ_X) < 0x100);
    charge(0x7AFA, expired ? 12 : -4 + 12);
    ObjectExit();
}

/* $79FE: six fireballs to the mouth's player, one after the other. The next ones go to the other
   player. */
static void Boss19Fire(void)
{
    uint32_t object = CurrentTask;
    charge(0x79FE, 120);
    wr16(object + OBJ_DY, 1);
    uint32_t player = rd32(object + E_TARGET);
    wr32(object + OBJ_DX, (uint32_t)(int16_t)(rd16(player + P_X) - obj_x()) << 9);
    for (uint16_t left = 6; left; left--) {
        charge(0x7A1E, 28);
        uint32_t ball = ObjectSpawnChild(0x7A5A); /* TaskBoss19Fireball */
        charge(0x7A26, 12);
        charge(0x7A28, -4 + 108 + mulu_cycles(12, 4));
        wr32(ball + E_TARGET, rd32(object + E_TARGET));
        wr32(ball + OBJ_DX, rd32(object + OBJ_DX));
        wr32(ball + OBJ_DY, rd32(object + OBJ_DY));
        wr16(ball + SHOT_TICKS, (uint16_t)(left * 12 + 1));
        charge(0x7A46, 24);
    }
    charge(0x7A4A, -4 + 44);
    player = PlayerOther(rd32(object + E_TARGET));
    charge(0x7A54, 32);
    wr32(object + E_TARGET, player);
}

/* $7828: the fourth form's mouth opens, and fires before it shuts. */
void TaskBoss19Mouth(void)
{
    static const uint8_t opens[] = {140, 110, 80}; /* the ticks left for each frame */
    uint32_t object = CurrentTask;
    bool expired = false;
    charge(0x7828, 36);
    wr16(object + PART_TICKS, 200);
    boss19_part_starts(0x7832, 36);
    do {
        if (!boss19_part_goes(0x783C))
            break;
        charge(0x7850, -4 + 72);
        uint16_t left = (rd16(object + PART_TICKS) - 1) & 0xFF;
        wr16(object + PART_TICKS, left);
        uint8_t n = 0;
        for (; n < 3 && left <= opens[n]; n++)
            charge(0x7866 + 8u * n, -4 + 24);
        if (left == 70) {
            charge(0x787E, -4 + 20);
            Boss19Fire();
            charge(0x7882, 4);
        }
        charge(0x7884, 32);
        wr8(object + OBJ_FRAME + 1, 23 + n);
        expired = ObjectStep();
        charge(0x788C, 12);
    } while (!expired);
    charge(0x788E, expired ? -4 + 12 : 12);
    ObjectExit();
}

/* $796E: a drop falls from the top, anywhere. */
void TaskBoss19Drop(void)
{
    uint32_t object = CurrentTask;
    bool expired;
    charge(0x796E, 28);
    ObjectWatch(ShotEpoch);
    charge(0x7976, 32);
    WaitTicks((int16_t)rd16(object + SHOT_TICKS));
    charge(0x797E, 72);
    wr8(object + OBJ_FRAME, 27);
    set_flags(2);
    wr16(object + TASK_PRIO, 0xFF);
    uint32_t random = RandomNext();
    charge(0x7994, 16);
    if (random & 0x80) {
        charge(0x7998, -4 + 20);
        set_flags(1);
    }
    charge(0x799E, 32);
    ObjectAnim(0x79FA, 5);
    charge(0x79A8, 20);
    random = RandomNext();
    charge(0x79AC, 60);
    wr16(object + OBJ_X, random & 0xFF);
    wr16(object + OBJ_Y, (uint16_t)-8);
    wr32(object + OBJ_DY, 0);
    do {
        charge(0x79BE, 56);
        uint32_t dy = rd32(object + OBJ_DY) + 0x2000;
        if ((int32_t)dy > 0x40000) {
            charge(0x79D0, 4);
            dy = 0x40000;
        }
        charge(0x79D2, 68);
        wr32(object + OBJ_DY, dy);
        add_long(OBJ_Y, dy);
        deadly(0x79E2, 20);
        charge(0x79E8, 20);
        expired = ObjectStep();
        charge(0x79EC, 12);
        if (expired)
            break;
        charge(0x79EE, -4 + 28);
    } while (obj_y() <= 0xF0);
    charge(0x79F6, expired ? 12 : -4 + 12);
    ObjectExit();
}

/* $794C: eight drops, one after the other */
static void Boss19Rain(void)
{
    charge(0x794C, 12);
    for (uint16_t left = 8; left; left--) {
        charge(0x7950, 28);
        uint32_t drop = ObjectSpawnChild(0x796E); /* TaskBoss19Drop */
        charge(0x7958, 12);
        charge(0x795A, -4 + 24 + mulu_cycles(10, 4));
        wr16(drop + SHOT_TICKS, (uint16_t)(left * 10 + 1));
        charge(0x7966, 24);
    }
    charge(0x796A, -4 + 24);
}

/* $789A: the fourth form's eyes. They shut before each rain, and are in the background as long as
   they look the same. */
void TaskBoss19Eyes(void)
{
    uint32_t object = CurrentTask;
    bool expired = false;
    charge(0x789A, 20);
    boss19_part_starts(0x789E, 68);
    wr16(object + E_TIMER, 200);
    wr8(object + OBJ_FRAME + 1, 27);
    do {
        if (!boss19_part_goes(0x78B4))
            break;
        charge(0x78C8, -4 + 28);
        uint16_t left = (uint16_t)(rd16(object + E_TIMER) - 1);
        wr16(object + E_TIMER, left);
        if (!left) {
            charge(0x78CE, -4 + 20);
            Boss19Rain();
            charge(0x78D2, 20);
            Quake();
            charge(0x78D6, 16);
            left = 300;
            wr16(object + E_TIMER, left);
        }
        charge(0x78DC, 40);
        uint8_t frame = 29;
        left = (uint16_t)(left - 3);
        if (left >= 20) {
            charge(0x78EA, -4 + 24);
            frame = 28;
            if (left >= 30) {
                charge(0x78F2, -4 + 4);
                frame = 27;
            }
        }
        charge(0x78F4, 24);
        if (frame != rd8(object + OBJ_FRAME + 1)) {
            charge(0x78FA, -4 + 28);
            ObjectReappear();
            charge(0x7900, 32);
            wr8(object + OBJ_FRAME + 1, frame);
        } else {
            charge(0x7908, 20);
            ObjectVanish();
        }
        charge(0x790C, 20);
        expired = ObjectStep();
        charge(0x7910, 12);
    } while (!expired);
    charge(0x7912, expired ? -4 + 20 : 20);
    ObjectReappear();
    charge(0x7916, 12);
    ObjectExit();
}

/* $76A0 */
void TaskBoss19D(void)
{
    boss19_form_starts(0x76A0, 40, 12, 84);
    boss19_lets_out(0x7820); /* TaskBoss19Mouth */
    charge(0x76EA, 20);
    boss19_lets_out(0x7892); /* TaskBoss19Eyes */
    boss19_runs(0x76EE, Boss19DThink);
}
