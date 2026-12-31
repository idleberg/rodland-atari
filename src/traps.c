/* Between the original on Musashi and the translated game: how each routine gets its parameters
   from the registers, and C's way to the routines that are still the original's. Never shipped. */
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
static void task_list_sort(uint32_t *r) { TaskListSort(r[A0]); }
static void channel_stop(uint32_t *r) { ChannelStop(r[A1]); }
static void big_glyph(uint32_t *r) { BigGlyph((uint8_t)r[D0], (uint16_t)r[D2], (uint16_t)r[D3]); }
static void hud_glyph(uint32_t *r) { HudGlyph((uint8_t)r[D0], (uint16_t)r[D2], (uint16_t)r[D3]); }
static void print_string(uint32_t *r) { PrintString(r[A0]); }
static void print_char(uint32_t *r) { PrintChar((uint8_t)r[D0]); }
static void voice_update(uint32_t *r) { VoiceUpdate(r[A0]); }
static void music_cmd_end(uint32_t *r) { MusicCmdEnd(r[A0]); }
static void player_read_input(uint32_t *r) { r[D0] = PlayerReadInput(r[A4]); }
static void sprite_draw_32(uint32_t *r)
{
    SpriteDraw32((int16_t)r[D0], (int16_t)r[D4], (uint16_t)r[D7], r[A1], r[A2], r[A3], r[A4]);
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
static void bank_frame(uint32_t *r)
{
    r[A0] = r[D0] = BankFrame((uint16_t)r[D0]);
    r[SR] = (r[SR] & ~Z) | (r[A0] ? 0 : Z);
}
static void bank_mirror(uint32_t *r) { BankMirror((uint16_t)r[D0]); }
static void frame_interleave(uint32_t *r) { FrameInterleave(r[A0]); }
static void frame_mirror_get(uint32_t *r) { r[A0] = FrameMirrorGet(r[A0]); }
static void any_player_active(uint32_t *r) { r[SR] = (r[SR] & ~Z) | (AnyPlayerActive() ? 0 : Z); }

const trap Traps[] = {
    {0x4EB4, 0x4EFE, TRAP_TASK, MainInit, NULL},
    {0x4EFE, 0x4F04, TRAP_TASK, MainLoop, NULL},
    {0x4F04, 0x4FAE, TRAP_TASK, TaskGameFlow, NULL},
    {0x4FAE, 0x501A, TRAP_ROUTINE, Attract, NULL},
    {0x5122, 0x5132, TRAP_ROUTINE, NULL, any_player_active},
    {0x551E, 0x5556, TRAP_TASK, TaskRender, NULL},
    {0x5556, 0x5586, TRAP_TASK, TaskCopperSwap, NULL},
    {0x5718, 0x5746, TRAP_ROUTINE, TitleScreen, NULL},
    {0x59FA, 0x5A12, TRAP_ROUTINE, MemInit, NULL},
    {0x5A56, 0x5A74, TRAP_ROUTINE, NULL, alloc_mem_clear},
    {0x5A74, 0x5ACC, TRAP_ROUTINE, NULL, alloc_mem_wait},
    {0x5ACC, 0x5B24, TRAP_ROUTINE, NULL, free_mem},
    {0x5B24, 0x5B5A, TRAP_ROUTINE, NULL, mem_largest},
    {0x5B5A, 0x5B70, TRAP_ROUTINE, NULL, mem_add_region},
    {0x5B70, 0x5B7C, TRAP_ROUTINE, FreeListsInit, NULL},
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
    {0x5914, 0x598C, TRAP_TASK, TaskLoading, NULL},
    {0x6906, 0x693E, TRAP_ROUTINE, TileMasksBuild, NULL},
    {0xA50C, 0xA552, TRAP_TASK, TaskHurry, NULL},
    {0xB978, 0xBCAE, TRAP_TASK, TaskHud, NULL},
    {0xBCAE, 0xBD4E, TRAP_ROUTINE, PlayersInit, NULL},
    {0xBD4E, 0xBD76, TRAP_TASK, TaskPlayer, NULL},
    {0xBE9E, 0xBEEA, TRAP_ROUTINE, NULL, player_read_input},
    {0xBF16, 0xBF38, TRAP_ROUTINE, NULL, bank_frame},
    {0xBF38, 0xBF44, TRAP_ROUTINE, NULL, bank_ref},
    {0xBF76, 0xBFBC, TRAP_ROUTINE, BankFreeUnused, NULL},
    {0xBFBC, 0xC12C, TRAP_ROUTINE, BankLoadPending, NULL},
    {0xC12C, 0xC148, TRAP_ROUTINE, NULL, bank_mirror},
    {0xC306, 0xC39A, TRAP_PART, NULL, NULL},
    {0xC148, 0xC206, TRAP_ROUTINE, NULL, frame_mirror_get},
    {0xC45A, 0xC518, TRAP_INTERRUPT, KeyboardInt, NULL},
    {0xC528, 0xC55A, TRAP_ROUTINE, KeyboardInit, NULL},
    {0xC55A, 0xC56A, TRAP_ROUTINE, NULL, keyboard_send},
    {0xC56A, 0xC5B8, TRAP_ROUTINE, ReadJoysticks, NULL},
    {0xC648, 0xC676, TRAP_ROUTINE, CopperInit, NULL},
    {0xC676, 0xC6A2, TRAP_ROUTINE, NULL, screen_init},
    {0xC6CA, 0xC6FC, TRAP_ROUTINE, NULL, palette_set},
    {0xC704, 0xC736, TRAP_ROUTINE, ScreenClear, NULL},
    {0xC77A, 0xC782, TRAP_ROUTINE, PaletteRefresh, NULL},
    {0xC782, 0xC796, TRAP_ROUTINE, FadeIn, NULL},
    {0xC796, 0xC7A2, TRAP_ROUTINE, NULL, color_tint},
    {0xC7A2, 0xC7CA, TRAP_ROUTINE, NULL, color_scale},
    {0xC7CA, 0xC7FC, TRAP_ROUTINE, NULL, blit_queue_add},
    {0xC7FC, 0xC818, TRAP_ROUTINE, BlitQueueWait, NULL},
    {0xC820, 0xC8C2, TRAP_INTERRUPT, VblHandler, NULL},
    {0xC8C2, 0xC8D4, TRAP_ROUTINE, InstallVblHandler, NULL},
    {0xC8D4, 0xC940, TRAP_ROUTINE, VblKeyCommands, NULL},
    {0xCBFC, 0xCC90, TRAP_ROUTINE, NULL, frame_interleave},
    {0xCD06, 0xCD08, TRAP_PART, NULL, NULL},
    {0xD08C, 0xD4A6, TRAP_ROUTINE, NULL, sprite_draw_32},
    {0xD710, 0xD752, TRAP_PART, NULL, NULL},
    {0xD752, 0xD780, TRAP_ROUTINE, NULL, block_copy},
    {0xD780, 0xD7A8, TRAP_ROUTINE, NULL, blit_queue_run},
    {0xD7A8, 0xD7B4, TRAP_ROUTINE, NULL, queue_init},
    {0xD830, 0xD842, TRAP_ROUTINE, TextInit, NULL},
    {0xD8DC, 0xD8EC, TRAP_ROUTINE, NULL, big_glyph},
    {0xD8EC, 0xD972, TRAP_ROUTINE, NULL, hud_glyph},
    {0xD972, 0xD986, TRAP_ROUTINE, TextToLists, NULL},
    {0xD9FC, 0xDA1E, TRAP_ROUTINE, NULL, print_string},
    {0xDA20, 0xDA68, TRAP_ROUTINE, NULL, print_char}, /* with ToUpper */
    {0xDB9C, 0xDBEE, TRAP_PART, NULL, NULL},
    {0xDA6C, 0xDAD8, TRAP_ROUTINE, HiScoreInit, NULL},
    {0xE522, 0xE554, TRAP_ROUTINE, TitlePictureLoad, NULL},
    {0xE652, 0xE66C, TRAP_ROUTINE, ColorCycle, NULL},
    {0xEDBC, 0xEDF6, TRAP_ROUTINE, VblPalette, NULL},
    {0xEF80, 0xEFDE, TRAP_ROUTINE, AudioInit, NULL},
    {0xEFDE, 0xEFF2, TRAP_ROUTINE, NULL, channel_stop},
    {0xF4DA, 0xF4EA, TRAP_ROUTINE, DiskInit, NULL},
    {0xF4EA, 0xF4FE, TRAP_ROUTINE, NULL, disk_read_retry},
    {0xF4FE, 0xF518, TRAP_ROUTINE, DiskMotorOff, NULL},
    {0xFA22, 0xFB8C, TRAP_ROUTINE, NULL, unpack},
    {0xFB8E, 0xFBA2, TRAP_ROUTINE, NULL, pack_lookup},
    {0xFD0A, 0xFF6A, TRAP_TASK, TaskMusic, NULL},
    {0xFFCC, 0x10070, TRAP_ROUTINE, NULL, voice_update},
    {0x101A6, 0x101C2, TRAP_ROUTINE, NULL, music_cmd_end},
    {0x10222, 0x10224, TRAP_ROUTINE, MusicCmdNone, NULL},
    {0x10224, 0x1022C, TRAP_ROUTINE, MusicCmdGreen, NULL},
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

void VblKeyEnd(uint32_t at, uint16_t key)
{
    set(D0, key);
    call_original(at);
}

void PlayerGame(void) { call_original(0xBD76); }

void ChannelNoteSet(uint32_t channel, uint16_t note)
{
    set(D0, note);
    set(A1, channel);
    call_original(0xF078);
}

void ChannelVolumeSet(uint32_t channel, uint8_t volume)
{
    set(D0, volume);
    set(A1, channel);
    call_original(0xF210);
}

void VoiceNoteOn(uint32_t voice)
{
    set(A0, voice);
    call_original(0xFF6A);
}

uint32_t MusicCmd(uint32_t command, uint32_t voice, uint32_t at, uint8_t arg)
{
    set(A3, at);
    if (command == 0x101A6) {
        MusicCmdEnd(voice);
        return at;
    }
    set(A0, voice);
    set(D0, arg);
    m68k_set_reg(M68K_REG_SR, (cpu_reg(SR) & ~Z) | (arg ? 0 : Z)); /* from its move */
    call_original(command);
    return cpu_reg(A3);
}

void FlowersAnimate(void) { call_original(0xCA04); }

void ColorRotate(uint32_t last)
{
    set(A0, last);
    call_original(0xE66C);
}

void BankFree(uint16_t bank, uint32_t at)
{
    set(D0, bank);
    set(A0, at);
    call_original(0xC3E4);
}

void MirrorPlaneWide(uint32_t frame, uint32_t from, uint32_t to)
{
    set(A0, frame);
    set(A2, from);
    set(A3, to);
    call_original(0xC39A);
}

void BankUnref(uint16_t bank)
{
    set(D0, bank);
    call_original(0xBF44);
}

void BankFreeAll(void) { call_original(0xBF50); }
void HiScoreSave(void) { call_original(0xDB2A); }
void HiScoreShow(void) { call_original(0xDAD8); }
void AttractTitle(void) { call_original(0xE560); }
void TitlePictureFree(void) { call_original(0xE554); }

void PictureLoad(uint16_t picture)
{
    set(D0, picture);
    call_original(0xE6BE);
}

void PictureShow(void) { call_original(0xE73A); }
void PictureFree(void) { call_original(0xE72A); }
void RunDemo(void) { call_original(0x501A); }
void PlayGame(void) { call_original(0x508A); }
void GameOver(void) { call_original(0xDBEE); }

bool FireEdge(void)
{
    call_original(0x5592);
    return !(cpu_reg(SR) & Z);
}

void TextNumber(uint32_t value, uint16_t digits)
{
    set(D0, value);
    set(D1, digits);
    call_original(0xD7D6);
}

void TextPrint(uint32_t text)
{
    set(A0, text);
    call_original(0xD7F0);
}

void ObjectWatch(uint32_t word)
{
    set(A0, word);
    call_original(0x5BA2);
}

bool ObjectExpired(void)
{
    call_original(0x5B7C);
    return (uint16_t)cpu_reg(D0) != 0;
}

void ObjectAnim(uint32_t anim, uint16_t ticks)
{
    set(A0, anim);
    set(D0, ticks);
    call_original(0x606A);
}

bool ObjectStep(void)
{
    call_original(0x5F10);
    return (uint16_t)cpu_reg(D0) != 0;
}

void ObjectExit(void) { call_original(0x5ECA); }
