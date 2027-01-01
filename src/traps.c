/* Between the original on Musashi and the translated game: how each routine gets its parameters
   from the registers, and C's way to DiskIo and to a FreeMem that's left out. Never shipped. */
#include "traps.h"

#include <stddef.h>

#include "game.h"
#include "hybrid.h"
#include "m68k.h"
#include "scheduler.h"

static void set(int r, uint32_t v) { m68k_set_reg((m68k_register_t)(M68K_REG_D0 + r), v); }

/* --- C, for the original --- */

static void wait_ticks(uint32_t *r) { WaitTicks((int16_t)r[D0]); }
static void yield_n(uint32_t *r) { YieldN((uint16_t)r[D0]); }

static void spawned(uint32_t *r, uint32_t task)
{
    r[A0] = r[A1] = task;
    r[A2] = task + TASK_PRIO - 4;
    r[SR] &= ~Z;
}
static void spawn_task_main(uint32_t *r)
{
    spawned(r, SpawnTaskMain((int16_t)r[D0], (uint16_t)r[D1], r[A0]));
}
static void spawn_task_vbl(uint32_t *r)
{
    spawned(r, SpawnTaskVbl((int16_t)r[D0], (uint16_t)r[D1], r[A0]));
}
static void spawn_task_frame(uint32_t *r)
{
    spawned(r, SpawnTaskFrame((int16_t)r[D0], (uint16_t)r[D1], r[A0]));
}
static void alloc_mem_wait(uint32_t *r)
{
    r[A0] = r[D0] = AllocMemWait(r[D0]);
    r[SR] &= ~Z;
}
static void alloc_mem_clear(uint32_t *r)
{
    r[A0] = r[D0] = AllocMemClear(r[D0]);
    r[SR] &= ~Z;
}
static void random_next(uint32_t *r) { r[D0] = RandomNext(); }
static void mem_largest(uint32_t *r) { r[D1] = MemLargest(); }
static void free_mem(uint32_t *r) { FreeMem(r[A0], r[D0]); }
static void mem_add_region(uint32_t *r) { MemAddRegion(r[A0], r[D0]); }
static void keyboard_send(uint32_t *r) { KeyboardSend((uint8_t)r[D0]); }
static void spawn_task_vbl_retry(uint32_t *r)
{
    spawned(r, SpawnTaskVblRetry((int16_t)r[D0], (uint16_t)r[D1], r[A0]));
}
static void screen_init(uint32_t *r) { ScreenInit(r[A0], r[D0]); }
static void queue_init(uint32_t *r) { QueueInit(r[A0]); }
static void palette_set(uint32_t *r) { PaletteSet(r[A0]); }
static void color_tint(uint32_t *r) { r[D0] = ColorTint((uint16_t)r[D0]); }
static void color_scale(uint32_t *r) { r[D0] = ColorScale((uint16_t)r[D0]); }
static void blit_queue_add(uint32_t *r)
{
    BlitQueueAdd((uint16_t)r[D7], (uint16_t)r[D6], (uint16_t)r[D0]);
}
static void block_copy(uint32_t *r) { BlockCopy(r[A3], r[A4], (uint16_t)r[D7], (uint16_t)r[D6]); }
static void blit_queue_run(uint32_t *r) { BlitQueueRun(r[A0], r[A1]); }
static void planes_copy(uint32_t *r)
{
    PlanesCopy((uint16_t)r[D1], (uint16_t)r[D2], (uint16_t)r[D3], (uint16_t)r[D6], r[A0], r[A4]);
}
static void picture_blit(uint32_t *r)
{
    PictureBlit((uint16_t)r[D0], (uint16_t)r[D1], (uint16_t)r[D2], (uint16_t)r[A2], r[A3],
                r[A0] != 0);
}
static void lines_copy(uint32_t *r) { LinesCopy(r[A3], r[A4], (uint16_t)r[D7]); }
static void scroll_down_from(uint32_t *r) { ScrollDownFrom((uint16_t)r[D0], r[A0]); }
static void palette_splits_set(uint32_t *r) { PaletteSplitsSet(r[A0]); }
static void task_list_sort(uint32_t *r) { TaskListSort(r[A0]); }
static void channel_stop(uint32_t *r) { ChannelStop(r[A1]); }
static void channel_alloc(uint32_t *r)
{
    r[A1] = ChannelAlloc((uint16_t)r[D0], (uint16_t)r[D1]);
    r[D0] = r[A1] ? 0xFFFFFFFF : 0;
    r[SR] = (r[SR] & ~Z) | (r[A1] ? 0 : Z);
}
static void channel_note_set(uint32_t *r) { ChannelNoteSet(r[A1], (uint16_t)r[D0]); }
static void channel_volume_set(uint32_t *r) { ChannelVolumeSet(r[A1], (uint8_t)r[D0]); }
static void channel_tone_off(uint32_t *r) { ChannelToneOff(r[A1]); }
static void channel_noise_on(uint32_t *r) { ChannelNoiseOn(r[A1]); }
static void play_sfx(uint32_t *r) { r[D0] = PlaySfx((uint16_t)r[D1]); }
static void boss_hit_flash(uint32_t *r) { r[D0] = BossHitFlash(); }
static void sfx_check(uint32_t *r) { r[A1] = SfxCheck(); }
static void sfx_wait_frame(uint32_t *r) { r[A1] = SfxWaitFrame(); }
static void sfx_end(uint32_t *r) { SfxEnd(r[A1]); }
static void big_glyph(uint32_t *r) { BigGlyph((uint8_t)r[D0], (uint16_t)r[D2], (uint16_t)r[D3]); }
static void hud_glyph(uint32_t *r) { HudGlyph((uint8_t)r[D0], (uint16_t)r[D2], (uint16_t)r[D3]); }
static void print_string(uint32_t *r) { PrintString(r[A0]); }
static void print_char(uint32_t *r) { PrintChar((uint8_t)r[D0]); }
static void number_format(uint32_t *r) { r[A0] = NumberFormat(r[D0], (uint16_t)r[D1], r[A0]); }
static void print_number(uint32_t *r) { PrintNumber(r[D0], (uint16_t)r[D1]); }
static void text_print(uint32_t *r) { TextPrint(r[A0]); }
static void text_number(uint32_t *r) { TextNumber(r[D0], (uint16_t)r[D1]); }
static void voice_note_on(uint32_t *r) { VoiceNoteOn(r[A0]); }
static void voice_update(uint32_t *r) { VoiceUpdate(r[A0]); }
static void music_cmd_end(uint32_t *r) { MusicCmdEnd(r[A0]); }
static void picture_load(uint32_t *r) { PictureLoad((uint16_t)r[D0]); }
static void picture_screen(uint32_t *r) { PictureScreen((uint16_t)r[D0]); }
static void player_read_input(uint32_t *r) { r[D0] = PlayerReadInput(r[A4]); }
static void sprite_draw(uint32_t *r)
{
    SpriteDraw(r[A0], (int16_t)r[D0], (int16_t)r[D1], (int16_t)r[D3], r[A1]);
}
static void sprite_draw_32(uint32_t *r)
{
    SpriteDraw32((int16_t)r[D0], (int16_t)r[D4], (uint16_t)r[D7], r[A1], r[A2], r[A3], r[A4]);
}
static void sprite_draw_16(uint32_t *r)
{
    SpriteDraw16((int16_t)r[D0], (int16_t)r[D4], (uint16_t)r[D7], r[A1], r[A2], r[A3], r[A4]);
}
static void sprite_draw_wide(uint32_t *r)
{
    SpriteDrawWide((int16_t)r[D0], (uint16_t)r[D3], (int16_t)r[D4], (uint16_t)r[D7], r[A1], r[A2],
                   r[A3], r[A4]);
}
static void disk_read_retry(uint32_t *r)
{
    DiskReadRetry((uint16_t)r[D1], (uint16_t)r[D2], (uint16_t)r[D3], r[A0]);
    r[D0] = 0;
    r[SR] |= Z;
}
static void unpack(uint32_t *r) { r[D0] = Unpack(r[A0]); }
static void pack_lookup(uint32_t *r)
{
    pack_place place = PackLookup((uint16_t)r[D0]);
    r[D0] = place.size, r[D1] = place.sector, r[D2] = place.count;
}
static void bank_ref(uint32_t *r) { BankRef((uint16_t)r[D0]); }
static void bank_unref(uint32_t *r) { BankUnref((uint16_t)r[D0]); }
static void bank_free(uint32_t *r) { BankFree((uint16_t)r[D0], r[A0]); }
static void bank_frame(uint32_t *r)
{
    r[A0] = r[D0] = BankFrame((uint16_t)r[D0]);
    r[SR] = (r[SR] & ~Z) | (r[A0] ? 0 : Z);
}
static void bank_mirror(uint32_t *r) { BankMirror((uint16_t)r[D0]); }
static void frame_interleave(uint32_t *r) { FrameInterleave(r[A0]); }
static void frame_mirror_get(uint32_t *r) { r[A0] = FrameMirrorGet(r[A0]); }
static void answer(uint32_t *r, bool yes) { r[SR] = (r[SR] & ~Z) | (yes ? 0 : Z); }
static void any_player_active(uint32_t *r) { answer(r, AnyPlayerActive()); }
static void attract_abort_check(uint32_t *r) { answer(r, AttractAbortCheck()); }
static void fire_edge(uint32_t *r) { answer(r, FireEdge()); }
static void level_banks_ref(uint32_t *r) { LevelBanksRef(r[A0]); }
static void map_pack_request(uint32_t *r) { MapPackRequest((uint16_t)r[D0]); }
static void level_floors(uint32_t *r)
{
    LevelFloors();
    r[D0] = 0xFFFF; /* LevelFlowers divides that, with the level in its lower half */
}
static void tile_draw(uint32_t *r)
{
    TileDraw((uint16_t)r[D0], (uint16_t)r[D1], (int16_t)r[D2], (uint8_t)r[D7] != 0);
}
static void object_watch(uint32_t *r) { ObjectWatch(r[A0]); }
static void object_expired(uint32_t *r) { answer(r, ObjectExpired()); }
static void object_spawned(uint32_t *r, uint32_t object)
{
    r[A0] = object;
    r[SR] &= ~Z;
}
static void object_alloc(uint32_t *r) { object_spawned(r, ObjectAlloc((int16_t)r[D0], r[A0])); }
static void object_alloc_retry(uint32_t *r)
{
    object_spawned(r, ObjectAllocRetry((int16_t)r[D0], r[A0]));
}
static void object_spawn(uint32_t *r) { object_spawned(r, ObjectSpawn(r[A0])); }
static void object_spawn_prio(uint32_t *r)
{
    object_spawned(r, ObjectSpawnPrio((int16_t)r[D0], r[A0]));
}
static void object_step(uint32_t *r) { answer(r, ObjectStep()); }
static void object_steps(uint32_t *r) { answer(r, ObjectSteps((uint16_t)r[D0])); }
static void object_step_until(uint32_t *r)
{
    ObjectStepUntil();
    answer(r, true);
}
static void object_anim(uint32_t *r) { ObjectAnim(r[A0], (uint16_t)r[D0]); }
static void circle_point_at(uint32_t *r)
{
    circle_point p = CirclePoint((uint16_t)r[D0], (uint16_t)r[D1]);
    r[D0] = p.x, r[D1] = p.y;
}
static void player_input(uint32_t *r) /* PlayerRod looks at the sign */
{
    uint8_t in = PlayerInput();
    r[D7] = (r[D7] & ~0xFFu) | in;
    r[SR] = (r[SR] & ~0xFu) | (in & 0x80 ? 8 : 0) | (in ? 0 : Z);
}
static void player_step(uint32_t *r) { answer(r, PlayerStep()); }
static void player_terrain(uint32_t *r)
{
    r[D7] = (r[D7] & ~0xFFu) | PlayerTerrain((uint8_t)r[D7]);
}
/* These have their result in A4, and the original looks at Z after the last three. */
static void player_pick(void) { PlayerPick(); }
static void player_other(uint32_t *r) { PlayerOther(r[A4]); }
static void player_holding(uint32_t *r)
{
    answer(r, PlayerHolding((uint16_t)r[D0], (uint16_t)r[D1]) != 0);
}
static void player_touching(uint32_t *r)
{
    answer(r, PlayerTouching((uint16_t)r[D0], (uint16_t)r[D1]) != 0);
}
static void player_near(uint32_t *r)
{
    answer(r, PlayerNear((uint16_t)r[D0], (uint16_t)r[D1]) != 0);
}
static void enemy_fall(uint32_t *r) { answer(r, EnemyFall()); }
static void ladder_near(uint32_t *r) { answer(r, LadderNear((int16_t)r[D0], (int16_t)r[D1])); }
static void floor_near(uint32_t *r)
{
    answer(r, FloorNear((int16_t)r[D0], (int16_t)r[D1]));
    r[A0] = FloorMap; /* EnemyTurn writes there */
}
static void floor_ladder_near(uint32_t *r)
{
    answer(r, FloorLadderNear((int16_t)r[D0], (int16_t)r[D1]));
}
static void score_popup(uint32_t *r) { ScorePopup((uint16_t)r[D0]); }
static void extra_bonus(uint32_t *r) { ExtraBonus(r[A4]); }
static void wait_ticks_abortable(uint32_t *r) { WaitTicksAbortable((int16_t)r[D0]); }

const trap Traps[] = {
    {0x4EB4, 0x4EFE, TRAP_TASK, MainInit, NULL},
    {0x4EFE, 0x4F04, TRAP_TASK, MainLoop, NULL},
    {0x4F04, 0x4FAE, TRAP_TASK, TaskGameFlow, NULL},
    {0x4FAE, 0x501A, TRAP_ROUTINE, Attract, NULL},
    {0x501A, 0x5082, TRAP_ROUTINE, RunDemo, NULL},
    {0x508A, 0x511A, TRAP_ROUTINE, PlayGame, NULL},
    {0x511A, 0x5122, TRAP_ROUTINE, NULL, attract_abort_check},
    {0x5122, 0x5132, TRAP_ROUTINE, NULL, any_player_active},
    {0x5132, 0x5166, TRAP_ROUTINE, LevelPictures, NULL},
    {0x5166, 0x518A, TRAP_ROUTINE, NULL, picture_screen},
    {0x6758, 0x6772, TRAP_PART, NULL, NULL},
    {0x69C8, 0x69D8, TRAP_PART, NULL, NULL},
    {0xC6A2, 0xC6CA, TRAP_PART, NULL, NULL},
    {0x518A, 0x52CA, TRAP_ROUTINE, LevelAfter, NULL},
    {0x52CA, 0x52E2, TRAP_ROUTINE, NULL, level_banks_ref},
    {0x52E2, 0x52FE, TRAP_ROUTINE, LevelBanksUnref, NULL},
    {0x6772, 0x6786, TRAP_PART, NULL, NULL},
    {0x69D8, 0x6A08, TRAP_PART, NULL, NULL},
    {0xCB30, 0xCB56, TRAP_PART, NULL, NULL},
    {0x52FE, 0x549A, TRAP_ROUTINE, LevelPlay, NULL},
    {0x54A2, 0x54D6, TRAP_ROUTINE, ExtraCheck, NULL},
    {0x54D6, 0x54D8, TRAP_PART, NULL, NULL},
    {0x54D8, 0x5508, TRAP_ROUTINE, NULL, wait_ticks_abortable},
    {0x5508, 0x551E, TRAP_ROUTINE, NULL, random_next},
    {0x551E, 0x5556, TRAP_TASK, TaskRender, NULL},
    {0x5556, 0x5586, TRAP_TASK, TaskCopperSwap, NULL},
    {0x5586, 0x5592, TRAP_ROUTINE, WaitFireUp, NULL},
    {0x5592, 0x55B6, TRAP_ROUTINE, NULL, fire_edge},
    {0x55EE, 0x5696, TRAP_ROUTINE, BossClear, NULL},
    {0x5718, 0x5746, TRAP_ROUTINE, TitleScreen, NULL},
    {0x57C2, 0x5818, TRAP_ROUTINE, GameOverScreen, NULL},
    {0x59FA, 0x5A12, TRAP_ROUTINE, MemInit, NULL},
    {0x5A56, 0x5A74, TRAP_ROUTINE, NULL, alloc_mem_clear},
    {0x5A74, 0x5ACC, TRAP_ROUTINE, NULL, alloc_mem_wait},
    {0x5ACC, 0x5B24, TRAP_ROUTINE, NULL, free_mem},
    {0x5B24, 0x5B5A, TRAP_ROUTINE, NULL, mem_largest},
    {0x5B5A, 0x5B70, TRAP_ROUTINE, NULL, mem_add_region},
    {0x5B70, 0x5B7C, TRAP_ROUTINE, FreeListsInit, NULL},
    {0x5B7C, 0x5B88, TRAP_ROUTINE, NULL, object_expired},
    {0x5B88, 0x5B8E, TRAP_ROUTINE, ObjectExpire, NULL},
    {0x5B8E, 0x5B98, TRAP_ROUTINE, ObjectRewatch, NULL},
    {0x5BA2, 0x5BAC, TRAP_ROUTINE, NULL, object_watch},
    {0x5BAC, 0x5BB4, TRAP_EXACT, RunTaskListMain, NULL},
    {0x5BB4, 0x5BBC, TRAP_EXACT, RunTaskListVbl, NULL},
    {0x5BBC, 0x5BC4, TRAP_EXACT, RunTaskListFrame, NULL},
    {0x5BC4, 0x5BD0, TRAP_EXACT, Yield, NULL},
    {0x5BD0, 0x5BFA, TRAP_EXACT, TaskExit, NULL},
    {0x5BFA, 0x5BFC, TRAP_EXACT, WaitFrame, NULL},
    {0x5BFC, 0x5C12, TRAP_EXACT, NULL, wait_ticks},
    {0x5C12, 0x5C1E, TRAP_EXACT, NULL, yield_n},
    {0x5C1E, 0x5C42, TRAP_ROUTINE, TaskListsInit, NULL},
    {0x5C60, 0x5C66, TRAP_ROUTINE, NULL, spawn_task_main},
    {0x5C66, 0x5C84, TRAP_ROUTINE, NULL, spawn_task_vbl_retry},
    {0x5C84, 0x5C8A, TRAP_ROUTINE, NULL, spawn_task_vbl},
    {0x5CA8, 0x5D18, TRAP_ROUTINE, NULL, spawn_task_frame},
    {0x5D18, 0x5D5C, TRAP_ROUTINE, NULL, task_list_sort},
    {0x5DD2, 0x5DE2, TRAP_ROUTINE, NULL, object_spawn},
    {0x5DE2, 0x5E1E, TRAP_ROUTINE, NULL, object_spawn_prio},
    {0x5E32, 0x5E34, TRAP_PART, NULL, NULL},
    {0x5E34, 0x5E4C, TRAP_ROUTINE, NULL, object_alloc_retry},
    {0x5E4C, 0x5ECA, TRAP_ROUTINE, NULL, object_alloc},
    {0x5D78, 0x5D9E, TRAP_PART, NULL, NULL},
    {0x5DBA, 0x5DD2, TRAP_PART, NULL, NULL},
    {0x5ECA, 0x5ED6, TRAP_ROUTINE, ObjectExit, NULL},
    {0x5EF2, 0x5F04, TRAP_ROUTINE, NULL, object_steps},
    {0x5F04, 0x5F0A, TRAP_ROUTINE, NULL, object_step_until},
    {0x5F0A, 0x5F10, TRAP_PART, NULL, NULL},
    {0x5F10, 0x6058, TRAP_ROUTINE, NULL, object_step},
    {0x6058, 0x606A, TRAP_ROUTINE, ObjectAnimStop, NULL},
    {0x606A, 0x607E, TRAP_ROUTINE, NULL, object_anim},
    {0x58A8, 0x58E8, TRAP_ROUTINE, LoadingScreen, NULL},
    {0x5914, 0x598C, TRAP_TASK, TaskLoading, NULL},
    {0x64EE, 0x650A, TRAP_ROUTINE, NULL, circle_point_at},
    {0x670A, 0x672A, TRAP_ROUTINE, ObjectVanish, NULL},
    {0x672A, 0x6758, TRAP_ROUTINE, ObjectReappear, NULL},
    {0x6786, 0x67BE, TRAP_ROUTINE, LevelLifts, NULL},
    {0x67BE, 0x6832, TRAP_ROUTINE, LevelCellPairs, NULL},
    {0x6832, 0x686C, TRAP_ROUTINE, LevelBobbers, NULL},
    {0x686C, 0x6906, TRAP_ROUTINE, EnemiesSpawn, NULL},
    {0x6906, 0x693E, TRAP_ROUTINE, TileMasksBuild, NULL},
    {0x6A08, 0x6A0E, TRAP_ROUTINE, NULL, map_pack_request},
    {0x6A0E, 0x6A14, TRAP_ROUTINE, MapPackUnref, NULL},
    {0x6A36, 0x6A58, TRAP_PART, NULL, NULL},
    {0x6A14, 0x6A24, TRAP_ROUTINE, MapPackFreeStale, NULL},
    {0x693E, 0x69C8, TRAP_PART, NULL, NULL},
    {0x6A24, 0x6A36, TRAP_ROUTINE, MapPackLoadPending, NULL},
    {0x6A58, 0x6A74, TRAP_ROUTINE, NULL, level_floors},
    {0x6A74, 0x6AE6, TRAP_ROUTINE, LevelFlowers, NULL},
    {0x6AE6, 0x6B5C, TRAP_ROUTINE, LevelLadders, NULL},
    {0x6EDA, 0x6EEE, TRAP_PART, NULL, NULL},
    {0x6B5C, 0x6D92, TRAP_TASK, TaskBoss19, NULL},
    {0x6D92, 0x6DA2, TRAP_ROUTINE, Boss19Beaten, NULL},
    {0x6DA2, 0x6E32, TRAP_TASK, TaskBoss19Fall, NULL},
    {0x6E38, 0x6E5C, TRAP_ROUTINE, Boss19Parts, NULL},
    {0x6E9C, 0x6EDA, TRAP_TASK, TaskBoss19Part, NULL},
    {0x71E6, 0x722C, TRAP_PART, NULL, NULL},
    {0x6EEE, 0x71B4, TRAP_TASK, TaskBoss19B, NULL},
    {0x71B4, 0x71E6, TRAP_TASK, TaskBoss19Spark, NULL},
    {0x7438, 0x7494, TRAP_PART, NULL, NULL},
    {0x74E4, 0x74EC, TRAP_PART, NULL, NULL},
    {0x75D0, 0x75D8, TRAP_PART, NULL, NULL},
    {0x768C, 0x76A0, TRAP_PART, NULL, NULL},
    {0x722C, 0x7438, TRAP_TASK, TaskBoss19C, NULL},
    {0x75C4, 0x75D0, TRAP_PART, NULL, NULL},
    {0x7494, 0x74D0, TRAP_TASK, TaskBoss19Halo, NULL},
    {0x756E, 0x75C4, TRAP_PART, NULL, NULL},
    {0x74EC, 0x7566, TRAP_TASK, TaskBoss19HandL, NULL},
    {0x75D8, 0x7652, TRAP_TASK, TaskBoss19HandR, NULL},
    {0x7820, 0x7828, TRAP_PART, NULL, NULL},
    {0x7892, 0x789A, TRAP_PART, NULL, NULL},
    {0x76A0, 0x7820, TRAP_TASK, TaskBoss19D, NULL},
    {0x79FE, 0x7A5A, TRAP_PART, NULL, NULL},
    {0x7828, 0x7892, TRAP_TASK, TaskBoss19Mouth, NULL},
    {0x794C, 0x796E, TRAP_PART, NULL, NULL},
    {0x789A, 0x791A, TRAP_TASK, TaskBoss19Eyes, NULL},
    {0x796E, 0x79FA, TRAP_TASK, TaskBoss19Drop, NULL},
    {0x7A5A, 0x7AFE, TRAP_TASK, TaskBoss19Fireball, NULL},
    {0x7EF2, 0x7EFC, TRAP_PART, NULL, NULL},
    {0x7F98, 0x7FA0, TRAP_PART, NULL, NULL},
    {0x801E, 0x8026, TRAP_PART, NULL, NULL},
    {0x80AC, 0x8104, TRAP_PART, NULL, NULL},
    {0x810E, 0x8122, TRAP_PART, NULL, NULL},
    {0xC5B8, 0xC5BA, TRAP_PART, NULL, NULL},
    {0x7B02, 0x7EB4, TRAP_TASK, TaskBoss18, NULL},
    {0x7EB4, 0x7EF2, TRAP_TASK, TaskBoss18Arm, NULL},
    {0x7EFC, 0x7F98, TRAP_TASK, TaskBoss18Mouth, NULL},
    {0x7FA0, 0x8008, TRAP_TASK, TaskBoss18EyeLow, NULL},
    {0x8026, 0x809C, TRAP_TASK, TaskBoss18EyeHigh, NULL},
    {0x8104, 0x810E, TRAP_ROUTINE, NULL, boss_hit_flash},
    {0x8454, 0x847E, TRAP_PART, NULL, NULL},
    {0x8508, 0x859A, TRAP_PART, NULL, NULL},
    {0x8122, 0x8380, TRAP_TASK, TaskBoss17, NULL},
    {0x8380, 0x8454, TRAP_TASK, TaskBossPart, NULL},
    {0x847E, 0x8508, TRAP_TASK, TaskBossSpout, NULL},
    {0x859A, 0x8926, TRAP_TASK, TaskBoss16, NULL},
    {0x8926, 0x8D2A, TRAP_TASK, TaskBossMinion, NULL},
    {0x8D2A, 0x8E04, TRAP_TASK, TaskEnemy, NULL},
    {0x9670, 0x9692, TRAP_PART, NULL, NULL},
    {0x96DE, 0x97FC, TRAP_PART, NULL, NULL},
    {0x983E, 0x995C, TRAP_PART, NULL, NULL},
    {0x9A1A, 0x9F46, TRAP_PART, NULL, NULL},
    {0x9F5E, 0x9FB4, TRAP_PART, NULL, NULL},
    {0x8E04, 0x9608, TRAP_ROUTINE, EnemyThink, NULL},
    {0x9608, 0x9620, TRAP_ROUTINE, EnemyChargeTimer, NULL},
    {0x9620, 0x963E, TRAP_ROUTINE, EnemyWaitTimer, NULL},
    {0x963E, 0x9670, TRAP_ROUTINE, NULL, enemy_fall},
    {0x9692, 0x969A, TRAP_ROUTINE, NULL, ladder_near},
    {0x969A, 0x96A2, TRAP_ROUTINE, NULL, floor_near},
    {0x96A2, 0x96DE, TRAP_ROUTINE, NULL, floor_ladder_near},
    {0x97FC, 0x983E, TRAP_ROUTINE, NULL, player_holding},
    {0x995C, 0x999A, TRAP_ROUTINE, NULL, player_touching},
    {0x999A, 0x99D6, TRAP_ROUTINE, NULL, player_near},
    {0x99D6, 0x9A10, TRAP_TASK, TaskCaughtGlow, NULL},
    {0x9FB4, 0xA042, TRAP_TASK, TaskThrow, NULL},
    {0xA046, 0xA098, TRAP_TASK, TaskShotUp, NULL},
    {0xA09C, 0xA14E, TRAP_TASK, TaskBoomerang, NULL},
    {0xA154, 0xA1A0, TRAP_TASK, TaskEnemyLetOut, NULL},
    {0xA1A0, 0xA200, TRAP_TASK, TaskReachE, NULL},
    {0xA204, 0xA27C, TRAP_TASK, TaskReach7, NULL},
    {0xA27C, 0xA2B2, TRAP_TASK, TaskReachMiddle, NULL},
    {0xA2B2, 0xA2EC, TRAP_TASK, TaskFireworks, NULL},
    {0xA2EC, 0xA310, TRAP_TASK, TaskBurst, NULL},
    {0xA310, 0xA382, TRAP_TASK, TaskSpark, NULL},
    {0xA466, 0xA4DE, TRAP_TASK, TaskFlowersAll, NULL},
    {0xA4DE, 0xA4E6, TRAP_TASK, TaskFlowersMessage1, NULL},
    {0xA4E6, 0xA50C, TRAP_TASK, TaskFlowersMessage2, NULL},
    {0xA50C, 0xA552, TRAP_TASK, TaskHurry, NULL},
    {0xA552, 0xA594, TRAP_TASK, TaskLevelEnd, NULL},
    {0xA594, 0xA59E, TRAP_ROUTINE, NULL, player_input},
    {0xA59E, 0xA608, TRAP_TASK, TaskCarried, NULL},
    {0xA60C, 0xA62A, TRAP_TASK, TaskRodTip, NULL},
    {0xA630, 0xA636, TRAP_TASK, TaskSmashPieces, NULL},
    {0xA636, 0xA64E, TRAP_TASK, TaskLiftPieces, NULL},
    {0xA6AE, 0xA75C, TRAP_TASK, TaskLift, NULL},
    {0xA75C, 0xA7E0, TRAP_TASK, TaskBobber, NULL},
    {0xA7E0, 0xA800, TRAP_TASK, TaskBobberMount, NULL},
    {0xA800, 0xA87E, TRAP_TASK, TaskBonusBlast, NULL},
    {0xA87E, 0xA922, TRAP_TASK, TaskBonusBeam, NULL},
    {0xA92A, 0xAA1A, TRAP_TASK, TaskBonusBall, NULL},
    {0xAA22, 0xAAE6, TRAP_TASK, TaskBonus6, NULL},
    {0xAAE6, 0xAB48, TRAP_TASK, TaskBonusBolt, NULL},
    {0xAB48, 0xABB4, TRAP_TASK, TaskBonus4, NULL},
    {0xABB4, 0xAC9A, TRAP_TASK, TaskBonusBall4, NULL},
    {0xAD10, 0xAD4C, TRAP_PART, NULL, NULL},
    {0xACA0, 0xAD0C, TRAP_TASK, TaskBonus5, NULL},
    {0xAD4C, 0xADB0, TRAP_TASK, TaskBonusSpark, NULL},
    {0xADB0, 0xAE28, TRAP_TASK, TaskBonusSpread, NULL},
    {0xAE28, 0xAE6E, TRAP_TASK, TaskBonusHalf, NULL},
    {0xAE72, 0xAF3E, TRAP_ROUTINE, BonusOut, NULL},
    {0xAF3E, 0xB03E, TRAP_TASK, TaskBonusExtra, NULL},
    {0xB03E, 0xB0D6, TRAP_TASK, TaskBonusPoints, NULL},
    {0xB0E0, 0xB10E, TRAP_ROUTINE, NULL, score_popup},
    {0xB10E, 0xB156, TRAP_TASK, TaskScorePopup, NULL},
    {0xB180, 0xB186, TRAP_TASK, TaskLadderDown, NULL},
    {0xB186, 0xB22A, TRAP_TASK, TaskLadder, NULL},
    {0xB22A, 0xB276, TRAP_ROUTINE, EnemyAppear, NULL},
    {0xB36C, 0xB45C, TRAP_PART, NULL, NULL},
    {0xB486, 0xB4B4, TRAP_PART, NULL, NULL},
    {0xB4BC, 0xB4DC, TRAP_PART, NULL, NULL},
    {0xB4E0, 0xB690, TRAP_PART, NULL, NULL},
    {0xB6B8, 0xB748, TRAP_PART, NULL, NULL},
    {0xB836, 0xB872, TRAP_PART, NULL, NULL},
    {0xB878, 0xB91C, TRAP_PART, NULL, NULL},
    {0xB936, 0xB978, TRAP_PART, NULL, NULL},
    {0xB27A, 0xB30A, TRAP_TASK, TaskPlayerObject, NULL},
    {0xA3B8, 0xA466, TRAP_PART, NULL, NULL},
    {0xA652, 0xA6AE, TRAP_PART, NULL, NULL},
    {0xB30A, 0xB36C, TRAP_ROUTINE, NULL, player_step},
    {0xB748, 0xB836, TRAP_ROUTINE, NULL, player_terrain},
    {0xB978, 0xBCAE, TRAP_TASK, TaskHud, NULL},
    {0xBCAE, 0xBD4E, TRAP_ROUTINE, PlayersInit, NULL},
    {0xBD4E, 0xBD76, TRAP_TASK, TaskPlayer, NULL},
    {0xBD76, 0xBE9E, TRAP_ROUTINE, PlayerGame, NULL},
    {0xBE9E, 0xBEEA, TRAP_ROUTINE, NULL, player_read_input},
    {0xBEEA, 0xBF00, TRAP_ROUTINE, player_pick, NULL},
    {0xBF00, 0xBF16, TRAP_ROUTINE, NULL, player_other},
    {0xBF16, 0xBF38, TRAP_ROUTINE, NULL, bank_frame},
    {0xBF38, 0xBF44, TRAP_ROUTINE, NULL, bank_ref},
    {0xBF44, 0xBF50, TRAP_ROUTINE, NULL, bank_unref},
    {0xBF50, 0xBF76, TRAP_ROUTINE, BankFreeAll, NULL},
    {0xBF76, 0xBFBC, TRAP_ROUTINE, BankFreeUnused, NULL},
    {0xBFBC, 0xC12C, TRAP_ROUTINE, BankLoadPending, NULL},
    {0xC12C, 0xC148, TRAP_ROUTINE, NULL, bank_mirror},
    {0xC306, 0xC3E4, TRAP_PART, NULL, NULL},
    {0xC148, 0xC206, TRAP_ROUTINE, NULL, frame_mirror_get},
    {0xC3E4, 0xC45A, TRAP_ROUTINE, NULL, bank_free},
    {0xC45A, 0xC518, TRAP_INTERRUPT, KeyboardInt, NULL},
    {0xC528, 0xC55A, TRAP_ROUTINE, KeyboardInit, NULL},
    {0xC55A, 0xC56A, TRAP_ROUTINE, NULL, keyboard_send},
    {0xC56A, 0xC5B8, TRAP_ROUTINE, ReadJoysticks, NULL},
    {0xC5BA, 0xC5E8, TRAP_ROUTINE, NULL, planes_copy},
    {0xC5E8, 0xC63A, TRAP_ROUTINE, NULL, picture_blit},
    {0xC63A, 0xC648, TRAP_ROUTINE, TextErase, NULL},
    {0xC648, 0xC676, TRAP_ROUTINE, CopperInit, NULL},
    {0xC676, 0xC6A2, TRAP_ROUTINE, NULL, screen_init},
    {0xC6CA, 0xC6FC, TRAP_ROUTINE, NULL, palette_set},
    {0xC6FC, 0xC704, TRAP_ROUTINE, ScreenFill, NULL},
    {0xC704, 0xC736, TRAP_ROUTINE, ScreenClear, NULL},
    {0xC736, 0xC744, TRAP_ROUTINE, FlashSpawn, NULL},
    {0xC744, 0xC760, TRAP_TASK, TaskFlash, NULL},
    {0xC760, 0xC77A, TRAP_ROUTINE, FadeOut, NULL},
    {0xC77A, 0xC782, TRAP_ROUTINE, PaletteRefresh, NULL},
    {0xC782, 0xC796, TRAP_ROUTINE, FadeIn, NULL},
    {0xC796, 0xC7A2, TRAP_ROUTINE, NULL, color_tint},
    {0xC7A2, 0xC7CA, TRAP_ROUTINE, NULL, color_scale},
    {0xC7CA, 0xC7FC, TRAP_ROUTINE, NULL, blit_queue_add},
    {0xC7FC, 0xC818, TRAP_ROUTINE, BlitQueueWait, NULL},
    {0xC820, 0xC8C2, TRAP_INTERRUPT, VblHandler, NULL},
    {0xC8C2, 0xC8D4, TRAP_ROUTINE, InstallVblHandler, NULL},
    {0xC8D4, 0xC996, TRAP_ROUTINE, VblKeyCommands, NULL},
    {0xC996, 0xCA04, TRAP_ROUTINE, MapDraw, NULL},
    {0xCA04, 0xCA3E, TRAP_ROUTINE, FlowersAnimate, NULL},
    {0xCAE4, 0xCB30, TRAP_PART, NULL, NULL},
    {0xCA3E, 0xCAC4, TRAP_ROUTINE, NULL, tile_draw},
    {0xCB56, 0xCBA2, TRAP_TASK, TaskScrollIn, NULL},
    {0xCBA2, 0xCBD4, TRAP_ROUTINE, NULL, scroll_down_from},
    {0xCBD4, 0xCBEC, TRAP_ROUTINE, PlayAreaRestore, NULL},
    {0xCBEC, 0xCBFC, TRAP_ROUTINE, QueueClearBoth, NULL},
    {0xCBFC, 0xCC90, TRAP_ROUTINE, NULL, frame_interleave},
    {0xCC90, 0xCD08, TRAP_ROUTINE, NULL, sprite_draw},
    {0xCE98, 0xD08C, TRAP_ROUTINE, NULL, sprite_draw_wide},
    {0xD08C, 0xD4A6, TRAP_ROUTINE, NULL, sprite_draw_32},
    {0xD4A6, 0xD6D6, TRAP_ROUTINE, NULL, sprite_draw_16},
    {0xD6D6, 0xD710, TRAP_ROUTINE, NULL, lines_copy},
    {0xD710, 0xD752, TRAP_PART, NULL, NULL},
    {0xD752, 0xD780, TRAP_ROUTINE, NULL, block_copy},
    {0xD780, 0xD7A8, TRAP_ROUTINE, NULL, blit_queue_run},
    {0xD7A8, 0xD7B4, TRAP_ROUTINE, NULL, queue_init},
    {0xD7D6, 0xD7F0, TRAP_ROUTINE, NULL, text_number},
    {0xD804, 0xD830, TRAP_PART, NULL, NULL},
    {0xD866, 0xD87C, TRAP_PART, NULL, NULL},
    {0xD7F0, 0xD804, TRAP_ROUTINE, NULL, text_print},
    {0xD830, 0xD842, TRAP_ROUTINE, TextInit, NULL},
    {0xD842, 0xD866, TRAP_ROUTINE, HudPanelDraw, NULL},
    {0xD8DC, 0xD8EC, TRAP_ROUTINE, NULL, big_glyph},
    {0xD8EC, 0xD972, TRAP_ROUTINE, NULL, hud_glyph},
    {0xD972, 0xD986, TRAP_ROUTINE, TextToLists, NULL},
    {0xD986, 0xD998, TRAP_ROUTINE, TextToScreen, NULL},
    {0xD998, 0xD9F0, TRAP_ROUTINE, NULL, number_format},
    {0xD9F0, 0xD9FC, TRAP_ROUTINE, NULL, print_number},
    {0xD9FC, 0xDA1E, TRAP_ROUTINE, NULL, print_string},
    {0xDA1E, 0xDA20, TRAP_ROUTINE, PrintSpace, NULL},
    {0xDA20, 0xDA68, TRAP_ROUTINE, NULL, print_char}, /* with ToUpper */
    {0xDB9C, 0xDBEE, TRAP_PART, NULL, NULL},
    {0xDA6C, 0xDAD8, TRAP_ROUTINE, HiScoreInit, NULL},
    {0xDAD8, 0xDB2A, TRAP_ROUTINE, HiScoreShow, NULL},
    {0xDB2A, 0xDB9C, TRAP_ROUTINE, HiScoreSave, NULL},
    {0xDBEE, 0xDD1C, TRAP_ROUTINE, GameOver, NULL},
    {0xDF70, 0xDFEC, TRAP_PART, NULL, NULL},
    {0xDE64, 0xDE6A, TRAP_TASK, TaskNameEntry1, NULL},
    {0xDE6A, 0xDF34, TRAP_TASK, TaskNameEntry2, NULL},
    {0xDD9A, 0xDDE6, TRAP_PART, NULL, NULL},
    {0xDE04, 0xDE60, TRAP_PART, NULL, NULL},
    {0xDD1C, 0xDD46, TRAP_ROUTINE, HiScoreTable, NULL},
    {0xDD46, 0xDD9A, TRAP_TASK, TaskHiScoreReveal, NULL},
    {0xDFEC, 0xE032, TRAP_TASK, TaskWalkDrop, NULL},
    {0xE032, 0xE060, TRAP_TASK, TaskWalker2, NULL},
    {0xE060, 0xE08A, TRAP_TASK, TaskWalker0, NULL},
    {0xE08A, 0xE146, TRAP_TASK, TaskWalker1, NULL},
    {0xE1B6, 0xE1E8, TRAP_TASK, TaskExtraFlash, NULL},
    {0xE34C, 0xE370, TRAP_PART, NULL, NULL},
    {0xE4A0, 0xE4F4, TRAP_PART, NULL, NULL},
    {0xE514, 0xE522, TRAP_PART, NULL, NULL},
    {0xE1E8, 0xE314, TRAP_ROUTINE, NULL, extra_bonus},
    {0xE370, 0xE37A, TRAP_TASK, ExtraLetterE, NULL},
    {0xE37A, 0xE384, TRAP_TASK, ExtraLetterX, NULL},
    {0xE384, 0xE38E, TRAP_TASK, ExtraLetterT, NULL},
    {0xE38E, 0xE398, TRAP_TASK, ExtraLetterR, NULL},
    {0xE398, 0xE452, TRAP_TASK, ExtraLetterA, NULL},
    {0xE452, 0xE47E, TRAP_TASK, ExtraBadge, NULL},
    {0xE522, 0xE554, TRAP_ROUTINE, TitlePictureLoad, NULL},
    {0xE554, 0xE560, TRAP_ROUTINE, TitlePictureFree, NULL},
    {0xE69E, 0xE6AE, TRAP_PART, NULL, NULL},
    {0xE560, 0xE5BC, TRAP_ROUTINE, AttractTitle, NULL},
    {0xE5BC, 0xE5D4, TRAP_ROUTINE, TitleText, NULL},
    {0xE652, 0xE67E, TRAP_ROUTINE, ColorCycle, NULL},
    {0xE6BE, 0xE72A, TRAP_ROUTINE, NULL, picture_load},
    {0xE72A, 0xE736, TRAP_ROUTINE, PictureFree, NULL},
    {0xE6AE, 0xE6BE, TRAP_PART, NULL, NULL},
    {0xE736, 0xE73A, TRAP_PART, NULL, NULL},
    {0xE73A, 0xE81C, TRAP_ROUTINE, PictureShow, NULL},
    {0xEDA8, 0xEDB6, TRAP_ROUTINE, NULL, palette_splits_set},
    {0xEDB6, 0xEDBC, TRAP_ROUTINE, PaletteSplitsClear, NULL},
    {0xEDBC, 0xEDF6, TRAP_ROUTINE, VblPalette, NULL},
    {0xEDF6, 0xEE4C, TRAP_INTERRUPT, TimerBInt, NULL},
    {0xEEF4, 0xEF64, TRAP_ROUTINE, NULL, play_sfx},
    {0xEF64, 0xEF68, TRAP_ROUTINE, NULL, sfx_wait_frame},
    {0xEF68, 0xEF78, TRAP_ROUTINE, NULL, sfx_check},
    {0xEF78, 0xEF80, TRAP_ROUTINE, NULL, sfx_end},
    {0xEF80, 0xEFDE, TRAP_ROUTINE, AudioInit, NULL},
    {0xEFDE, 0xEFF2, TRAP_ROUTINE, NULL, channel_stop},
    {0xEFF2, 0xF05C, TRAP_ROUTINE, NULL, channel_alloc},
    {0xF05C, 0xF078, TRAP_PART, NULL, NULL},
    {0xF078, 0xF090, TRAP_ROUTINE, NULL, channel_note_set},
    {0xF210, 0xF220, TRAP_ROUTINE, NULL, channel_volume_set},
    {0xF236, 0xF24C, TRAP_ROUTINE, NULL, channel_tone_off},
    {0xF24C, 0xF262, TRAP_ROUTINE, NULL, channel_noise_on},
    {0xF278, 0xF2A4, TRAP_TASK, TaskSfxRod, NULL},
    {0xF2A4, 0xF2CC, TRAP_TASK, TaskSfxFall, NULL},
    {0xF2CC, 0xF306, TRAP_TASK, TaskSfxBonusOut, NULL},
    {0xF306, 0xF346, TRAP_TASK, TaskSfxSmash, NULL},
    {0xF346, 0xF380, TRAP_TASK, TaskSfxLastSmash, NULL},
    {0xF380, 0xF3BC, TRAP_TASK, TaskSfxBonusTaken, NULL},
    {0xF3BC, 0xF3E8, TRAP_TASK, TaskSfxLiftShot, NULL},
    {0xF3E8, 0xF41E, TRAP_TASK, TaskSfxBlast, NULL},
    {0xF41E, 0xF44C, TRAP_TASK, TaskSfxBossHit, NULL},
    {0xF44C, 0xF478, TRAP_TASK, TaskSfxRebound, NULL},
    {0xF478, 0xF4A8, TRAP_TASK, TaskSfxBounce, NULL},
    {0xF4A8, 0xF4DA, TRAP_TASK, TaskSfxLadder, NULL},
    {0xF4DA, 0xF4EA, TRAP_ROUTINE, DiskInit, NULL},
    {0xF4EA, 0xF4FE, TRAP_ROUTINE, NULL, disk_read_retry},
    {0xF4FE, 0xF518, TRAP_ROUTINE, DiskMotorOff, NULL},
    {0xFA22, 0xFB8C, TRAP_ROUTINE, NULL, unpack},
    {0xFB8E, 0xFBA2, TRAP_ROUTINE, NULL, pack_lookup},
    {0x10170, 0x101A6, TRAP_PART, NULL, NULL},
    {0x101C2, 0x1022C, TRAP_PART, NULL, NULL},
    {0xFD0A, 0xFF6A, TRAP_TASK, TaskMusic, NULL},
    {0xFF6A, 0xFFCC, TRAP_ROUTINE, NULL, voice_note_on},
    {0xFFCC, 0x10070, TRAP_ROUTINE, NULL, voice_update},
    {0x101A6, 0x101C2, TRAP_ROUTINE, NULL, music_cmd_end},
};
const int TrapCount = sizeof Traps / sizeof *Traps;

/* --- The original, for C --- */

void FreeMemOnNext(uint32_t addr, uint32_t size)
{
    uint32_t sp = cpu_sp();
    if (LeftOut != 0x5ACC) {
        coroutine *next = &Coroutines[Current];
        uint32_t before = next->c_stack;
        leave_garbage();
        if (!before) /* this runs in C on the original's stack, and an interrupt can come in it */
            next->c_stack = sp;
        FreeMem(addr, size);
        next->c_stack = before;
        return;
    }
    set(A0, addr);
    set(D0, size);
    jump_original(0x5ACC, sp + 4);
    cpu_set_sp(sp);
}

bool DiskIo(uint16_t sector, uint16_t count, uint16_t flags, uint32_t at)
{
    set(D1, sector), set(D2, count), set(D3, flags);
    set(A0, at);
    call_original(DISK_IO);
    return cpu_reg(D0) != 0;
}
