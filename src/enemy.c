/* The enemies, from the Amiga port's src/enemy.c. */
#include "game.h"

/* An enemy's fields, past an object's. */
#define E_SPEED 0x132  /* sixteenths of a pixel a frame */
#define E_STATE 0x134  /* what EnemyThink does with it. 4: it's on a player's rod */
#define E_TIMER 0x136  /* frames until it looks where to go */
#define E_CHARGE 0x138 /* and until it may get faster */
#define E_WAIT 0x13A
#define E_DIR 0x13C    /* 0: left, 1: up, 2: right, 3: down */
#define E_HITS 0x140   /* how many smashes it still takes */
#define E_TARGET 0x160 /* the player that it's after */
#define E_KIND 0x16A   /* its bank, when it's as it should be */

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

/* $8D2A. In a game with two players, it goes for the other one every 256 frames. */
void TaskEnemy(void)
{
    uint32_t object = CurrentTask;
    uint8_t kind = rd8(object + OBJ_FRAME);
    charge(0x8D2A, 44);
    wr8(object + E_KIND, kind);
    if (kind == 0x16)
        EnemyBoss(0x859A);
    charge(0x8D3A, 20);
    if (kind == 0x17)
        EnemyBoss(0x8122);
    charge(0x8D42, 20);
    if (kind == 0x18)
        EnemyBoss(0x7B02);
    charge(0x8D4A, 20);
    if (kind == 0x19)
        EnemyBoss(0x6B5C);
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
                target = PlayerOther(rd32(object + E_TARGET));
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
