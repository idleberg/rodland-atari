/* Objects, from the Amiga port's src/object.c. */
#include "game.h"

/* $5BA2 */
void ObjectWatch(uint32_t word)
{
    if (ORIGINAL(0x5BA2, A0, word))
        return;
    charge(0x5BA2, 48);
    wr32(CurrentTask + OBJ_WATCH, word);
    wr16(CurrentTask + OBJ_WATCHED, rd16(word));
}

/* $5B7C */
bool ObjectExpired(void)
{
    if (ORIGINAL(0x5B7C))
        return !(cpu_reg(SR) & Z);
    charge(0x5B7C, 52);
    return rd16(CurrentTask + OBJ_WATCHED) != rd16(rd32(CurrentTask + OBJ_WATCH));
}

/* $5B88: it has expired, whatever it watches */
void ObjectExpire(void)
{
    if (ORIGINAL(0x5B88))
        return;
    charge(0x5B88, 32);
    wr16(CurrentTask + OBJ_WATCHED, (uint16_t)(rd16(CurrentTask + OBJ_WATCHED) - 1));
}

/* $5B8E: it goes on, until what it watches changes again */
void ObjectRewatch(void)
{
    if (ORIGINAL(0x5B8E))
        return;
    charge(0x5B8E, 48);
    wr16(CurrentTask + OBJ_WATCHED, rd16(rd32(CurrentTask + OBJ_WATCH)));
}

static void copy_long(uint32_t to, uint32_t from, uint32_t field)
{
    wr32(to + field, rd32(from + field));
}

/* $5E4C. A task that isn't an object is shorter than one, and what's copied from past its end is
   something else's. AllocMemWait never fails, so the way out for that, at $5EBC, isn't here. The
   same goes for the next two, at $5E3C and $5E10. */
uint32_t ObjectAlloc(int16_t prio, uint32_t entry)
{
    if (ORIGINAL(0x5E4C, D0, (uint16_t)prio, A0, entry))
        return cpu_reg(A0);
    uint32_t me = CurrentTask;
    charge(0x5E4C, 60);
    IntsOff();
    uint32_t object = SpawnTaskVbl(prio, OBJ_SIZE, entry);
    charge(0x5E5C, 12);
    charge(0x5E60, 364);
    wr32(object + OBJ_PARENT, 0);
    wr32(object + OBJ_CHILDREN, 0);
    wr32(object + OBJ_SIBLING, 0);
    wr32(object + OBJ_ANIM_START, 0);
    wr32(object + OBJ_ANIM, 0);
    wr16(object + OBJ_ANIM_TICKS, 0);
    wr16(object + OBJ_ANIM_LEFT, 0);
    copy_long(object, me, OBJ_WATCH);
    wr16(object + OBJ_WATCHED, rd16(me + OBJ_WATCHED));
    copy_long(object, me, OBJ_RECORD);
    copy_long(object, me, 0x160); /* an enemy keeps its A4 there */
    wr8(object + OBJ_FLAGS, 0);
    wr8(object + OBJ_ON_LIFT, 0);
    wr16(object + OBJ_FRAME, rd16(me + OBJ_FRAME));
    copy_long(object, me, OBJ_X);
    copy_long(object, me, OBJ_Y);
    IntsOn(0x5EAE);
    charge(0x5EB8, 24);
    return object;
}

/* $5E4A */
uint32_t ObjectSpawnChild(uint32_t entry)
{
    charge(0x5E4A, 4);
    return ObjectAlloc(0, entry);
}

/* $5E34: the original waits until there's memory for it */
uint32_t ObjectAllocRetry(int16_t prio, uint32_t entry)
{
    if (ORIGINAL(0x5E34, D0, (uint16_t)prio, A0, entry))
        return cpu_reg(A0);
    charge(0x5E34, 24);
    charge(0x5E38, 20);
    uint32_t object = ObjectAlloc(prio, entry);
    charge(0x5E3A, 12);
    charge(0x5E46, 24);
    return object;
}

/* $5E32 */
uint32_t ObjectSpawnChildRetry(uint32_t entry)
{
    charge(0x5E32, 4);
    return ObjectAllocRetry(0, entry);
}

/* $5DEE */
static void object_start(uint32_t object, int before)
{
    charge(0x5DEE, before + 88);
    wr32(object + OBJ_X, 0);
    wr32(object + OBJ_Y, 0);
    wr32(object + OBJ_WATCH, ObjectEpoch);
    wr16(object + OBJ_WATCHED, rd16(ObjectEpoch));
    IntsOn(0x5E02);
    charge(0x5E0C, 24);
}

/* $5DD2 */
uint32_t ObjectSpawn(uint32_t entry)
{
    if (ORIGINAL(0x5DD2, A0, entry))
        return cpu_reg(A0);
    charge(0x5DD2, 56);
    IntsOff();
    uint32_t object = ObjectAllocRetry(0, entry);
    charge(0x5DDE, 12);
    object_start(object, 0);
    return object;
}

/* $5DE2 */
uint32_t ObjectSpawnPrio(int16_t prio, uint32_t entry)
{
    if (ORIGINAL(0x5DE2, D0, (uint16_t)prio, A0, entry))
        return cpu_reg(A0);
    charge(0x5DE2, 52);
    IntsOff();
    uint32_t object = ObjectAlloc(prio, entry);
    charge(0x5DEC, 12);
    object_start(object, -4);
    return object;
}

/* $606A */
void ObjectAnim(uint32_t anim, uint16_t ticks)
{
    if (ORIGINAL(0x606A, A0, anim, D0, ticks))
        return;
    uint32_t object = CurrentTask;
    charge(0x606A, 76);
    wr32(object + OBJ_ANIM_START, anim);
    wr32(object + OBJ_ANIM, anim);
    wr16(object + OBJ_ANIM_TICKS, ticks);
    wr16(object + OBJ_ANIM_LEFT, 1);
}

/* $6058 */
void ObjectAnimStop(void)
{
    if (ORIGINAL(0x6058))
        return;
    uint32_t object = CurrentTask;
    charge(0x6058, 96);
    wr32(object + OBJ_ANIM_START, 0);
    wr32(object + OBJ_ANIM, 0);
    wr16(object + OBJ_ANIM_TICKS, 0);
    wr16(object + OBJ_ANIM_LEFT, 0);
}

/* $64EE */
circle_point CirclePoint(uint16_t angle, uint16_t radius)
{
    if (ORIGINAL(0x64EE, D0, angle, D1, radius))
        return (circle_point){cpu_reg(D0), cpu_reg(D1)};
    int16_t sine = (int16_t)rd16(SineTable + 2u * (angle & 0xFF)),
            cosine = (int16_t)rd16(SineTable + 2u * ((angle + 0x40) & 0xFF));
    charge(0x64EE, 76 + muls_cycles(radius) + muls_cycles((uint16_t)sine));
    return (circle_point){(uint32_t)(cosine * (int16_t)radius), (uint32_t)(sine * (int16_t)radius)};
}

/* $601C: the next frame, if it's time. After the last one, $FF starts again, $FE stops, and any
   other byte from $80 on also ends the object. */
static void ObjectAnimStep(void)
{
    uint32_t object = CurrentTask;
    uint16_t left = (uint16_t)(rd16(object + OBJ_ANIM_LEFT) - 1);
    charge(0x601C, 28);
    wr16(object + OBJ_ANIM_LEFT, left);
    if (!left) {
        charge(0x6022, -4 + 32);
        left = rd16(object + OBJ_ANIM_TICKS);
        wr16(object + OBJ_ANIM_LEFT, left);
        if (left) {
            charge(0x602A, -4 + 36);
            uint32_t at = rd32(object + OBJ_ANIM);
            uint8_t frame = rd8(at++);
            if (frame & 0x80) {
                charge(0x6032, -4 + 16);
                if (frame != 0xFF) {
                    charge(0x6036, -4 + 16);
                    if (frame != 0xFE) {
                        charge(0x603A, -4 + 20);
                        ObjectExpire();
                    }
                    charge(0x603E, 44);
                    wr16(object + OBJ_ANIM_LEFT, 0);
                    wr16(object + OBJ_ANIM_TICKS, 0);
                    charge(0x6056, 16);
                    return;
                }
                charge(0x6048, 24);
                at = rd32(object + OBJ_ANIM_START);
                frame = rd8(at++);
                charge(0x604E, 28);
            } else {
                charge(0x604E, 28);
            }
            wr8(object + OBJ_FRAME + 1, frame);
            wr32(object + OBJ_ANIM, at);
        }
    }
    charge(0x6056, 16);
}

/* The frame that's to be drawn, or 0. */
static uint32_t object_frame(uint32_t object)
{
    charge(0x5F3A, 24);
    if (rd8(FrameSkip))
        return 0;
    charge(0x5F40, -4 + 28);
    if (rd8(object + OBJ_FLAGS) & 4)
        return 0;
    charge(0x5F48, -4 + 32);
    uint32_t frame = BankFrame(rd16(object + OBJ_FRAME));
    charge(0x5F50, 12);
    if (!frame)
        return 0;
    charge(0x5F52, -4 + 28);
    if (rd8(object + OBJ_FLAGS) & 1) {
        charge(0x5F5A, -4 + 20);
        frame = FrameMirrorGet(frame);
    }
    return frame;
}

/* Makes the queue of list longer by so many bytes, and returns where they go. */
static uint32_t queue_grow(uint32_t list, uint32_t size)
{
    uint32_t end = rd32(list + SCREEN_QUEUE_END);
    wr32(list + SCREEN_QUEUE_END, end + size);
    return end;
}

/* $5F3A. With bit 5 of its flags, it's drawn into the background, too, and stays there. What that
   adds to the background's queue goes to the picture that's shown. With bit 6, the place where it's
   drawn is put back in all three. */
static void ObjectDraw(void)
{
    uint32_t object = CurrentTask, frame = object_frame(object);
    if (!frame) {
        charge(0x5F92, 16);
        return;
    }
    int16_t x = (int16_t)rd16(object + OBJ_X), y = (int16_t)rd16(object + OBJ_Y), bottom = 200;
    charge(0x5F5E, 60);
    if (rd8(BossStageOn)) {
        charge(0x5F72, -4 + 4);
        bottom = 192;
    }
    charge(0x5F74, 40);
    uint32_t drawn = rd32(CopperListOther), shown = rd32(CopperList), back = rd32(BlitSource);
    if (rd8(object + OBJ_FLAGS) & 0x20) {
        charge(0x5F94, 80);
        SpriteDraw(frame, x, y, bottom, drawn);
        charge(0x5FA2, 108);
        uint32_t from = rd32(back + SCREEN_QUEUE_END);
        SpriteDraw(frame, x, y, bottom, back);
        charge(0x5FB4, 64);
        uint32_t size = rd32(back + SCREEN_QUEUE_END) - from;
        bool any = size != 0;
        if (any) {
            charge(0x5FC2, -4 + 84);
            cpu_set_a3(shown);
            wr32(back + SCREEN_QUEUE_END, from);
            wr16(from, 0); /* before it's copied, so the shown picture's queue ends there, too */
            for (uint32_t to = queue_grow(shown, size); size; size -= 2, from += 2, to += 2) {
                charge(0x5FD4, 28);
                wr16(to, rd16(from));
            }
        }
        charge(0x5FDA, any ? -4 + 16 : 16);
        return;
    }
    charge(0x5F82, -4 + 28);
    if (rd8(object + OBJ_FLAGS) & 0x40) {
        charge(0x5FDC, 60);
        uint32_t from = rd32(drawn + SCREEN_QUEUE_END);
        SpriteDraw(frame, x, y, bottom, drawn);
        charge(0x5FE8, 64);
        uint32_t size = rd32(drawn + SCREEN_QUEUE_END) - from;
        if (!size) {
            charge(0x5FDA, 16);
            return;
        }
        charge(0x5FF6, -4 + 112);
        cpu_set_a3(back);
        uint32_t to = queue_grow(shown, size), to_back = queue_grow(back, size);
        for (; size; size -= 2, from += 2, to += 2, to_back += 2) {
            charge(0x600E, 40);
            wr16(to, rd16(from));
            wr16(to_back, rd16(from));
        }
        charge(0x6016, -4 + 40);
        wr16(to, 0);
        wr16(to_back, 0);
        return;
    }
    charge(0x5F8A, -4 + 28);
    SpriteDraw(frame, x, y, bottom, drawn);
}

/* $5F10. While ObjectsFrozen is set, it's only drawn. */
bool ObjectStep(void)
{
    uint32_t object = CurrentTask;
    if (ORIGINAL(0x5F10))
        return !(cpu_reg(SR) & Z);
    for (;;) {
        charge(0x5F10, 24);
        if (!rd8(ObjectsFrozen))
            break;
        charge(0x5F0A, 20);
        ObjectDraw();
        charge(0x5F0C, 20);
        Yield();
    }
    charge(0x5F16, -4 + 20);
    bool expired = ObjectExpired();
    charge(0x5F1A, 12);
    if (!expired) {
        charge(0x5F1C, -4 + 20);
        ObjectAnimStep();
        charge(0x5F20, 20);
        ObjectDraw();
        charge(0x5F22, 28);
        if (!(rd8(object + OBJ_FLAGS) & 2)) {
            charge(0x5F2A, -4 + 20);
            wr16(object + TASK_PRIO, rd16(object + OBJ_Y));
        }
        charge(0x5F30, 20);
        Yield();
        charge(0x5F34, 20);
        expired = ObjectExpired();
    }
    charge(0x5F38, 16);
    return expired;
}

/* $5EF2 */
bool ObjectSteps(uint16_t n)
{
    if (ORIGINAL(0x5EF2, D0, n))
        return !(cpu_reg(SR) & Z);
    charge(0x5EF2, 20);
    bool expired = false;
    int before = 0;
    for (;;) {
        charge(0x5EFA, before + 24);
        before = -4;
        if (!n--)
            break;
        charge(0x5EF6, 20);
        expired = ObjectStep();
        charge(0x5EF8, 12);
        if (expired)
            break;
    }
    charge(0x5EFE, expired ? 20 : -4 + 20);
    return ObjectExpired();
}

/* $5F04 */
void ObjectStepUntil(void)
{
    if (ORIGINAL(0x5F04))
        return;
    bool expired;
    do {
        charge(0x5F04, 20);
        expired = ObjectStep();
        charge(0x5F06, 12);
    } while (!expired);
    charge(0x5F08, -4 + 16);
}

/* $674C and $6750: frames until one isn't a catch-up tick. With step there's one at least. */
static void ObjectStepShown(bool step)
{
    for (;; step = true) {
        if (step) {
            charge(0x674C, 20);
            ObjectStep();
        }
        charge(0x6750, 24);
        if (!rd8(FrameSkip))
            break;
    }
    charge(0x6756, -4 + 16);
}

/* $670A: it's drawn into the background, and not any more after that. */
void ObjectVanish(void)
{
    if (ORIGINAL(0x670A))
        return;
    charge(0x670A, 32);
    bool was = rd8(CurrentTask + OBJ_FLAGS) & 0x10;
    set_flags(0x10);
    if (!was) {
        charge(0x6712, -4 + 20);
        ObjectStepShown(false);
        charge(0x6714, 40);
        set_flags(0x20);
        ObjectStepShown(true);
        charge(0x671C, 40);
        clear_flags(0x20);
        set_flags(4);
    }
    charge(0x6728, 16);
}

/* $672A: and it's out of there again. */
void ObjectReappear(void)
{
    if (ORIGINAL(0x672A))
        return;
    charge(0x672A, 32);
    bool was = rd8(CurrentTask + OBJ_FLAGS) & 0x10;
    clear_flags(0x10);
    if (was) {
        charge(0x6732, -4 + 20);
        ObjectStepShown(false);
        charge(0x6734, 60);
        clear_flags(4);
        set_flags(0x40);
        ObjectStepShown(true);
        charge(0x6742, 40);
        clear_flags(0x40);
        ObjectStepShown(true);
    }
    charge(0x674A, 16);
}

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

/* $5D78: takes it out of its parent's children */
static void ObjectUnlinkParent(void)
{
    uint32_t object = CurrentTask;
    charge(0x5D78, 28);
    uint32_t parent = rd32(object + OBJ_PARENT);
    if (parent) {
        charge(0x5D7E, -4 + 24);
        uint32_t link = parent + OBJ_CHILDREN;
        for (;;) {
            charge(0x5D8C, 24);
            if (rd32(link) == object)
                break;
            charge(0x5D86, 20);
            link = rd32(link) + OBJ_SIBLING;
        }
        charge(0x5D90, 72);
        wr32(link, rd32(object + OBJ_SIBLING));
        wr32(object + OBJ_PARENT, 0);
        wr32(object + OBJ_SIBLING, 0);
    }
    charge(0x5D9C, 16);
}

/* $5DBA: its children go on without a parent */
static void ObjectUnlinkChildren(void)
{
    uint32_t link = CurrentTask + OBJ_CHILDREN, child;
    charge(0x5DBA, 20);
    for (;;) {
        charge(0x5DCC, 24);
        child = rd32(link);
        if (!child)
            break;
        charge(0x5DC0, 64);
        wr32(link, 0);
        wr32(child + OBJ_PARENT, 0);
        link = child + OBJ_SIBLING;
    }
    charge(0x5DD0, -4 + 16);
}

/* $5ECA */
void ObjectExit(void)
{
    if (ORIGINAL(0x5ECA))
        return;
    charge(0x5ECA, 20);
    ObjectUnlinkChildren();
    charge(0x5ECE, 20);
    ObjectUnlinkParent();
    charge(0x5ED2, 12);
    TaskExit();
}

/* $A4EE: it's there as long as everything stands still, and three frames more */
static void flowers_message(uint16_t frame, uint16_t y)
{
    uint32_t object = CurrentTask;
    charge(0xA4EE, 84);
    wr16(object + OBJ_FRAME, frame);
    wr16(object + OBJ_Y, y);
    wr16(object + OBJ_X, 0x7F);
    set_flags(2);
    ObjectSteps(3);
    charge(0xA508, 12);
    ObjectExit();
}

/* $A4DE and $A4E6 */
void TaskFlowersMessage1(void)
{
    charge(0xA4DE, 24);
    flowers_message(0x1500, 0x50);
}
void TaskFlowersMessage2(void)
{
    charge(0xA4E6, 16);
    flowers_message(0x1501, 0x90);
}

/* $A466: the last flower is picked. If the enemies don't hurry yet, there's other music for a
   while, and enemies leave letters (HurryPaused). What they've thrown is gone at its start and its
   end. */
void TaskFlowersAll(void)
{
    charge(0xA466, 28);
    ObjectWatch(ObjectEpoch);
    charge(0xA46E, 24);
    bool starts = !rd8(HurryOn);
    if (starts) {
        charge(0xA474, -4 + 24);
        starts = rd16(EnemiesLeft);
    }
    if (starts) {
        charge(0xA47A, -4 + 36);
        ObjectSpawnPrio(500, 0xA4DE); /* TaskFlowersMessage1 */
        charge(0xA486, 36);
        ObjectSpawnPrio(500, 0xA4E6); /* TaskFlowersMessage2 */
        charge(0xA492, 56);
        wr16(SongRequest, 3);
        wr8(ObjectsFrozen, 0xFF);
        WaitTicks(40);
        charge(0xA4A2, 96);
        wr8(ObjectsFrozen, 0);
        wr8(HurryPaused, 0xFF);
        wr16(ShotEpoch, (uint16_t)(rd16(ShotEpoch) + 1));
        WaitTicks((int16_t)((70 - rd16(LevelIndex)) << 4));
        charge(0xA4BA, 20);
        bool expired = ObjectExpired();
        charge(0xA4BE, 12);
        if (!expired) {
            charge(0xA4C0, -4 + 44);
            wr16(SongRequest, rd16(SongLevel));
            WaitTicks(50);
            charge(0xA4CC, 20);
            expired = ObjectExpired();
            charge(0xA4D0, 12);
            if (!expired) {
                charge(0xA4D2, -4 + 32);
                wr8(HurryPaused, 0);
                wr16(ShotEpoch, (uint16_t)(rd16(ShotEpoch) + 1));
            }
        }
    }
    charge(0xA4DA, 12);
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

/* $A552: ends the level once the last enemy is gone, 50 frames later, or 200 if there's a bonus. A
   demo or a game that's given up ends at once. */
void TaskLevelEnd(void)
{
    charge(0xA552, 28);
    ObjectWatch(ObjectEpoch);
    charge(0xA55A, 12);
    int16_t left = 200;
    for (;;) {
        charge(0xA55E, 20);
        WaitFrame();
        charge(0xA562, 20);
        bool expired = ObjectExpired();
        charge(0xA566, 12);
        if (expired)
            break;
        charge(0xA568, -4 + 24);
        if (rd8(LevelOver))
            break;
        charge(0xA56E, -4 + 24);
        if (rd16(EnemiesLeft))
            continue;
        charge(0xA574, -4 + 24);
        bool now = rd8(DemoMode);
        if (!now) {
            charge(0xA57A, -4 + 24);
            now = rd8(GameQuit);
        }
        if (!now) {
            charge(0xA580, -4 + 24);
            bool bonus = rd16(BonusesOut);
            if (!bonus) {
                charge(0xA586, -4 + 12);
                left -= 3;
            }
            charge(0xA588, 24);
            if (--left > 0)
                continue;
        }
        charge(0xA58C, now ? 16 : -4 + 16);
        wr8(LevelOver, 0xFF);
        break;
    }
    charge(0xA590, 12);
    TaskExit();
}

/* $A662: whether the object's feet are at a lift, and then they're on it. */
static bool on_lift(uint32_t lift)
{
    uint32_t object = CurrentTask;
    cpu_set_a3(lift);
    charge(0xA662, 20);
    if (rd8(lift)) {
        charge(0xA666, -4 + 28);
        int16_t top = (int16_t)rd16(lift + 4);
        if (top > 16) {
            charge(0xA66E, -4 + 56);
            int16_t off = (int16_t)(rd16(object + OBJ_Y) + 24 - top);
            if (off < 0) {
                charge(0xA680, -4 + 4);
                off = (int16_t)-off;
            }
            charge(0xA682, 20);
            if ((uint16_t)off < 5) {
                charge(0xA688, -4 + 24);
                off = (int16_t)(rd16(object + OBJ_X) - rd16(lift + 2));
                if (off < 0) {
                    charge(0xA68E, -4 + 4);
                    off = (int16_t)-off;
                }
                charge(0xA690, 20);
                if ((uint16_t)off < 10) {
                    charge(0xA696, -4 + 60);
                    wr16(object + OBJ_Y, (uint16_t)(top - 28));
                    wr8(object + OBJ_ON_LIFT, 0xFF);
                    charge(0xA6A8, 16);
                    return true;
                }
            }
        }
    }
    charge(0xA6AA, 20);
    return false;
}

/* $A652 */
void ObjectOnLift(void)
{
    charge(0xA652, 44);
    wr8(CurrentTask + OBJ_ON_LIFT, 0);
    bool on = on_lift(Lifts);
    charge(0xA65C, 12);
    if (on) {
        charge(0xA6A8, 16);
        return;
    }
    charge(0xA65E, -4 + 8);
    on_lift(Lifts + 6);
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
