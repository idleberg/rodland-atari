/* The hybrid dev build (ADR 0005), with ADR 0008's clock and sync, from the arcade port's
   src/hybrid.c. Never shipped. */
#include "hybrid.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "disk.h"
#include "game.h"
#include "m68k.h"
#include "mem.h"
#include "scheduler.h"
#include "timing.h"
#include "traps.h"

#define ENTRY_POINT 0x004EB4u
#define PROGRAM 0x001000u /* no code is below it */

#define TASK_EXIT 0x005BD0u

#define IRQ_ENTRY 56 /* from an interrupt to its handler's first instruction */
#define RTS 16       /* cycles */
#define RTE 0x4E73   /* the instruction */

/* The picture: 200 lines of 512 cycles, after 63 without one. Timer B counts the end of each, and
   its handler starts 468 cycles into the line, as measured in Hatari. */
#define LINE 512
#define LINE_END (63 * LINE + 468 - IRQ_ENTRY)

/* On the port's own clock (ADR 0008), all measured in Hatari. */
#define KEYBOARD_BYTE 10240      /* 10 bits at 7,812.5 a second, both ways. One more can wait */
#define VBL_AT (128 - IRQ_ENTRY) /* after a frame's start */
#define ASK_JOYSTICKS 0x16
#define REPLY 0xFDu    /* its first byte, before port 0's and port 1's */
#define REPLY_AT 27200 /* after the question: 25,600 to 28,700, and it's never the same */

/* DiskIo's own clock, from the 21 loads in 5,500 frames of the attract mode. The disk turns 5 times
   a second with 10 sectors on a track, and it takes about 6 frames to get to the first. With bit 15
   of D3 set, it also waits for 800,000 turns of a loop at $FA14.
   ponytail: no wait for the motor to get to speed, which is another 60 frames after such a load */
#define LOAD_SECTOR 160425
#define LOAD_SEEK (6 * FRAME_CYCLES)
#define LOAD_MOTOR_OFF 16000000
#define DRIVE_ON 1000 /* about, from its first instruction until it selects the drive */

/* How far from the reference's cycle an event is looked for: what the port's clock can be off by.
   A VBL's place is told by all of the registers and stacks, so it can't be mistaken for another. A
   byte's is told by the PC and SP only. */
#define VBL_WINDOW 4000
#define KEYBOARD_WINDOW 1000
#define NOT_YET -1
#define NOWHERE INT64_MAX
#define WAIT_STEP 16 /* the clock's step while DiskIo waits */
#define NO_BLOCK -1  /* cycles, for an instruction of the original's */

hybrid_sync Sync;
hybrid_load Load;
hybrid_own_vbl OwnVbl;
long Frame, Misplaced[3];
int64_t Clock;
void (*VblHook)(void);
void (*TaskExitHook)(uint32_t task);
int64_t (*LoadEndHook)(void);
void (*PsgHook)(unsigned reg, uint8_t value);
uint32_t LeftOut;
hybrid_frontier Frontier;
uint8_t Joystick[2], Key, Io[IO_SIZE], Psg[16];
video_line Picture[SCREEN_H];

static bool VblPending, TimerBPending, KeyboardPending;
static int Wait;          /* the cycles that the hardware has added to an instruction */
static uint8_t Received;  /* the keyboard controller's last byte */
static long Last;         /* host_run's */
static size_t Next;       /* of Sync.events */
static bool AtNext;       /* and that comes right before the next instruction */
static bool LookingAhead; /* nothing that happens now counts */
static int64_t VblThere; /* where Sync's EVENT_VBL comes on the port's clock. NOT_YET: not looked */
static int64_t OwnThere; /* where the port's own clock has it. The same */
static int64_t Nearest;  /* how far VblThere is from the reference's cycle */
static int64_t NextVbl;  /* on the port's own clock, like the next three */
static int64_t NextReply;   /* the reply's next byte... */
static int ReplyLeft;       /* ...and how many there are left */
static int64_t LoadEnd;     /* when the load is over */
static int64_t DriveOn;     /* when the drive is selected for it */
static int64_t SentAt;      /* when the last byte to the keyboard controller is out */
static int64_t LineEnd;     /* the next end of a line of the picture... */
static int Line;            /* ...and which one that is */
static uint32_t ScreenAt;   /* the frame's screen address */
static uint8_t TimerBCount; /* lines to go */
static char Stop[200];      /* why host_run can't go on */
/* What C left in D0-A6 (leave_garbage). A register is garbage while bit r of regs is set, and as
   far as it still has the value in was. */
typedef struct {
    unsigned was[15], regs;
} garbage;
static garbage Garbage;
#define MAX_NESTED 8
static garbage Interrupted[MAX_NESTED]; /* what it was when each of the handlers at work came */
static int Nested;
static unsigned LoadRegs[15];     /* what DiskIo found in D0-A6... */
static garbage LoadGarbage;       /* ...and in Garbage */
static uint16_t Pushed[RAM_SIZE]; /* garbage on a stack: the byte, and $100 */
#define MAX_PUSHED 0x4000
static uint32_t PushedAt[MAX_PUSHED]; /* where that's set */
static int PushedCount;
static int Charged;                      /* the last charge */
static const trap *TrapAt[RAM_SIZE / 2]; /* by address */
static const trap *CodeOf[RAM_SIZE / 2]; /* the one with the instruction there */

static bool Ran[RAM_SIZE / 2]; /* the blocks that C has charged in this process */

static unsigned reg(int r) { return m68k_get_reg(NULL, (m68k_register_t)r); }
static void set_reg(int r, unsigned v) { m68k_set_reg((m68k_register_t)r, v); }

/* --- The bus --- */

/* The cycles that a byte of the hardware's keeps the CPU waiting, as measured in Hatari. The
   keyboard controller has a clock of its own, so there it's 8 to 12. clr is 4 short here: on a
   68000 it reads first. */
static int wait_states(uint32_t a)
{
    if (a >= MFP_START && a < MFP_END)
        return 4;
    if (a >= ACIA_CTRL && a < ACIA_END)
        return 12;
    return a == PSG_SELECT || a == PSG_WRITE ? 2 : 0; /* movep.w has two of them */
}

static uint8_t io_read(uint32_t a)
{
    Wait += wait_states(a);
    if (a == ACIA_CTRL)
        return (uint8_t)(KeyboardPending | (Clock >= SentAt - KEYBOARD_BYTE) << 1);
    if (a == ACIA_DATA) {
        KeyboardPending = false;
        return Received;
    }
    if (a == ACIA_MIDI_DATA) /* never in a game, but a test puts a byte there */
        Io[ACIA_MIDI_CTRL] &= 0x7F;
    return Io[a];
}

static void io_write(uint32_t a, uint8_t v)
{
    Wait += wait_states(a);
    if (a == MFP_ISRA || a == MFP_ISRB)
        v &= Io[a]; /* a handler clears its bit, and nothing can set one */
    Io[a] = v;
    if (a == MFP_TBDR && !Io[MFP_TBCR])
        TimerBCount = v;
    else if (a == MFP_IERA && !(v & TIMER_B))
        TimerBPending = false;
    else if (a == PSG_WRITE) {
        Psg[Io[PSG_SELECT] & 15] = v;
        if (PsgHook && !LookingAhead)
            PsgHook(Io[PSG_SELECT] & 15, v);
    } else if (a == ACIA_DATA) {
        SentAt = (SentAt > Clock ? SentAt : Clock) + KEYBOARD_BYTE;
        if (v == ASK_JOYSTICKS)
            NextReply = Clock + REPLY_AT, ReplyLeft = 3;
    }
}

static unsigned bus_read(uint32_t a, int n)
{
    unsigned v = 0;
    for (int i = 0; i < n; i++) {
        uint32_t b = (a + (unsigned)i) & 0xFFFFFF;
        v = v << 8 | (b >= IO_START ? io_read(b - IO_START) : rd8(b));
    }
    return v;
}

static void bus_write(uint32_t a, unsigned v, int n)
{
    for (int i = 0; i < n; i++) {
        uint32_t b = (a + (unsigned)i) & 0xFFFFFF;
        uint8_t byte = (uint8_t)(v >> 8 * (n - 1 - i));
        if (b >= IO_START)
            io_write(b - IO_START, byte);
        else
            wr8(b, byte);
    }
}

unsigned int m68k_read_memory_8(unsigned int a) { return bus_read(a, 1); }
unsigned int m68k_read_memory_16(unsigned int a) { return bus_read(a, 2); }
unsigned int m68k_read_memory_32(unsigned int a) { return bus_read(a, 4); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { bus_write(a, v, 1); }
void m68k_write_memory_16(unsigned int a, unsigned int v) { bus_write(a, v, 2); }
void m68k_write_memory_32(unsigned int a, unsigned int v) { bus_write(a, v, 4); }
/* timing_count's */
unsigned int m68k_read_disassembler_16(unsigned int a) { return rd16(a); }
unsigned int m68k_read_disassembler_32(unsigned int a) { return rd32(a); }

/* --- DiskIo --- */

/* DiskIo, at its first instruction: D1 is the first sector, D2 how many there are, and A0 where
   they go to or come from. D3's low byte says what to do: 0 reads and 1 writes. All of it is on
   side 0. It's over when the reference has it so, or at LoadEnd, and until then the PC stays in
   DiskIo and the interrupts go on. */
static void disk_io(void)
{
    unsigned count = reg(M68K_REG_D2) & 0xFFFF, first = reg(M68K_REG_D1) & 0xFFFF;
    uint32_t to = reg(M68K_REG_A0) & 0xFFFFFF, op = reg(M68K_REG_D3) & 0xFF;
    if (op > 1 || first + count > DISK_SIZE / SECTOR_SIZE / 2 || to > RAM_SIZE ||
        count * SECTOR_SIZE > RAM_SIZE - to) {
        stop("DiskIo can't do %X with %u sectors from %u on, at $%06X", (unsigned)op, count, first,
             (unsigned)to);
    }
    for (int r = 0; r < 15; r++)
        LoadRegs[r] = reg(M68K_REG_D0 + r);
    LoadGarbage = Garbage;
    Load.on = true;
    Load.sp = reg(M68K_REG_A7);
    Load.to = to, Load.size = op ? 0 : count * SECTOR_SIZE;
    LoadEnd = Clock + LOAD_SEEK + (int64_t)count * LOAD_SECTOR +
              (reg(M68K_REG_D3) & 0x8000 ? LOAD_MOTOR_OFF : 0);
    if (LoadEndHook)
        LoadEnd = LoadEndHook();
    wr8(Vars + 0x6A, 0xFF);
    DriveOn = Clock + DRIVE_ON;
}

/* Drive A while DiskIo has it, and none before and after. At $F92C it lets go of the drive, and the
   reference's PC may be in what's left then: the end of $F904, of $F52E and of DiskIo itself. */
static void select_drive(void)
{
    uint32_t pc = reg(M68K_REG_PC);
    bool over = (pc >= 0xF930 && pc < 0xF93C) || (pc >= 0xF630 && pc < 0xF63A) ||
                (pc >= 0xF528 && pc < 0xF52E);
    Psg[14] = (Psg[14] & 0xF8) | (Clock >= DriveOn && !over ? 5 : 7);
}

/* The end of DiskIo. It always finds the disk, so it returns 0. */
static void disk_io_end(void)
{
    unsigned count = LoadRegs[M68K_REG_D2] & 0xFFFF, first = LoadRegs[M68K_REG_D1] & 0xFFFF;
    uint8_t *sectors = disk + first * SECTOR_SIZE,
            *memory = ram + (LoadRegs[M68K_REG_A0] & 0xFFFFFF);
    if (LoadRegs[M68K_REG_D3] & 0xFF)
        memcpy(sectors, memory, count * SECTOR_SIZE);
    else
        memcpy(memory, sectors, count * SECTOR_SIZE);
    wr16(0xFA1A, (uint16_t)((first + (count ? count - 1 : 0)) / 10 * 2)); /* where the head is */
    Psg[14] |= 7;
    LoadRegs[M68K_REG_D0] = 0;
    LoadRegs[M68K_REG_A1] = rd32(DiskTrackBuf);
    for (int r = 0; r < 15; r++)
        set_reg(M68K_REG_D0 + r, LoadRegs[r]);
    Garbage = LoadGarbage;
    set_reg(M68K_REG_SR, (reg(M68K_REG_SR) & 0xFF00) | 4);
    set_reg(M68K_REG_PC, rd32(Load.sp));
    set_reg(M68K_REG_A7, Load.sp + 4);
    Clock += RTS;
    Load.on = false;
}

/* --- Interrupts --- */

/* The register that a hybrid_event's regs[r] is of. */
static int event_reg(int r) { return r < 15 ? M68K_REG_D0 + r : M68K_REG_SR; }

static void push(unsigned v, int n)
{
    unsigned sp = reg(M68K_REG_A7) - (unsigned)n;
    bus_write(sp, v, n);
    set_reg(M68K_REG_A7, sp);
}

/* The vector of the interrupt that comes next, or 0. */
static uint32_t deliverable(void)
{
    unsigned mask = reg(M68K_REG_SR) >> 8 & 7;
    if (mask < 6 && !(Io[MFP_ISRA] & TIMER_B)) {
        if (TimerBPending && Io[MFP_IMRA] & TIMER_B)
            return VEC_TIMER_B;
        if (KeyboardPending && Io[MFP_IERB] & Io[MFP_IMRB] & ~Io[MFP_ISRB] & KEYBOARD)
            return VEC_KEYBOARD;
    }
    return mask < 4 && VblPending ? VEC_VBL : 0;
}

/* Takes an interrupt as the 68000 does: here and not through Musashi, so a handler in C is entered
   as any other trap. */
static void take(uint32_t vector)
{
    unsigned sr = reg(M68K_REG_SR);
    if (Nested == MAX_NESTED)
        stop("more than %d interrupts at once", MAX_NESTED);
    Interrupted[Nested++] = Garbage;
    push(reg(M68K_REG_PC), 4);
    push(sr, 2);
    set_reg(M68K_REG_SR, (sr & 0xFF) | (vector == VEC_VBL ? 0x2400 : 0x2600));
    set_reg(M68K_REG_PC, rd32(vector));
    Clock += IRQ_ENTRY;
    if (vector == VEC_TIMER_B) {
        TimerBPending = false;
        Io[MFP_ISRA] |= TIMER_B;
    } else if (vector == VEC_KEYBOARD) {
        Io[MFP_ISRB] |= KEYBOARD;
    } else {
        VblPending = false;
        Frame++;
        Next = 0;
        VblThere = NOT_YET;
        ScreenAt = (uint32_t)Io[IO_SCREEN_HIGH] << 16 | (uint32_t)Io[IO_SCREEN_MID] << 8;
        if (VblHook)
            sched_outside(VblHook);
        while (Frame >= Last)
            sched_outside(NULL);
    }
}

/* After its rte. The registers are as they were before, so what's garbage is, too. */
static void handler_over(void)
{
    if (Nested)
        Garbage = Interrupted[--Nested];
}

static void receive(uint8_t byte)
{
    Received = byte;
    KeyboardPending = true;
}

/* Keeps the line that has just been shown. */
static void show_line(void)
{
    video_line *l = &Picture[Line];
    for (unsigned i = 0; i < sizeof l->planes; i++)
        l->planes[i] = rd8(ScreenAt + (unsigned)Line * sizeof l->planes + i);
    memcpy(l->palette, Io + IO_PALETTE, sizeof l->palette);
}

/* The ends of the picture's lines up to now, which Timer B counts. */
static void count_lines(void)
{
    while (Clock >= LineEnd) {
        if (!LookingAhead)
            show_line();
        if (Io[MFP_TBCR] == 8 && !--TimerBCount) {
            TimerBCount = Io[MFP_TBDR];
            TimerBPending = Io[MFP_IERA] & TIMER_B;
        }
        LineEnd += LINE;
        if (++Line == SCREEN_H)
            Line = 0, LineEnd += FRAME_CYCLES - SCREEN_H * LINE;
    }
}

/* What the port's own clock has come here. */
static void schedule(bool waiting)
{
    if (Clock >= NextVbl) { /* the first has been pending since before the entry point */
        VblPending = true;
        NextVbl = NextVbl ? NextVbl + FRAME_CYCLES : frame_start(2) + VBL_AT;
    }
    if (ReplyLeft && Clock >= NextReply) {
        receive(ReplyLeft == 3 ? REPLY : Joystick[2 - ReplyLeft]);
        ReplyLeft--;
        NextReply += KEYBOARD_BYTE;
    } else if (Key && !ReplyLeft && !KeyboardPending) {
        receive(Key);
        Key = 0;
    }
    if (waiting && Clock >= LoadEnd)
        disk_io_end();
}

static bool in_disk_io(uint32_t pc) { return pc >= DISK_IO && pc < DISK_IO_END; }

/* --- What C leaves behind --- */

/* When C hands over to the original, the registers have other things in them than the reference's.
   The original doesn't use those (but for A3 and A4 in two places, ADR 0005), but it saves them on
   the stack with the ones that it needs, and takes them back. They don't tell one place from
   another, and they're replaced with what the reference has at each VBL (set_place). */
void leave_garbage(void)
{
    for (int r = 0; r < 15; r++)
        Garbage.was[r] = reg(M68K_REG_D0 + r);
    Garbage.regs = 0x7FFF & ~(1u << 13); /* A5 is the task in C, too */
}

/* Which bytes of D0-A6, by number, are garbage, as a mask. One that has another value since is the
   original's own. */
static unsigned garbage_in(int r)
{
    unsigned differs = reg(M68K_REG_D0 + r) ^ Garbage.was[r], mask = 0;
    for (unsigned byte = 0xFF; Garbage.regs >> r & 1 && byte; byte <<= 8)
        if (!(differs & byte))
            mask |= byte;
    return mask;
}

/* Byte 0 is the lowest. */
static bool is_garbage(int r, int byte) { return garbage_in(r) >> 8 * byte & 1; }

/* The data register in which an instruction changes what was there, such as bclr #1,D7, or -1. One
   that's loaded has nothing left of that. */
static int changes(unsigned op)
{
    int low = op & 7, high = op >> 9 & 7;
    bool data = !(op & 0x38); /* the operand is Dn */
    switch (op >> 12) {
    case 0x0: /* andi, bset... */
        return data ? low : -1;
    case 0x4: /* neg, ext, swap..., and clr loads */
        return data && (op & 0xFF00) != 0x4200 ? low : -1;
    case 0x5: /* addq, subq, dbra, and Scc loads */
        return (op & 0xF8) == 0xC8 || (data && (op & 0xC0) != 0xC0) ? low : -1;
    case 0xE: /* shifts, but not memory's */
        return (op & 0xC0) != 0xC0 ? low : -1;
    case 0x8:
    case 0x9:
    case 0xB:
    case 0xC:
    case 0xD: /* or, sub, eor, and, add..., both ways */
        return !(op & 0x100) || (op & 0xC0) == 0xC0 ? high : data ? low : -1;
    default:
        return -1;
    }
}

bool host_garbage(uint32_t a) { return Pushed[a] == (0x100 | ram[a]); }

/* What's on a stack at a is garbage. */
static bool mark_garbage(uint32_t a)
{
    if (!Pushed[a] && PushedCount == MAX_PUSHED)
        return false;
    if (!Pushed[a])
        PushedAt[PushedCount++] = a;
    Pushed[a] = 0x100 | ram[a];
    return true;
}

/* After an instruction that pushes registers or pulls them, with A7 at before until then. */
static void follow_garbage(unsigned op, unsigned list, uint32_t before)
{
    unsigned regs, size = 4;
    bool pull = false;
    if ((op & 0xEFF0) == 0x2F00) { /* move Rn,-(A7) */
        regs = 1u << (op & 15);
        size = op & 0x1000 ? 2 : 4;
    } else if ((op & 0xE1BF) == 0x201F) { /* move (A7)+,Rn */
        regs = 1u << ((op >> 9 & 7) + (op & 0x40 ? 8 : 0));
        size = op & 0x1000 ? 2 : 4;
        pull = true;
    } else if ((op & 0xFFBF) == 0x48A7) { /* movem list,-(A7), which has it from A7 to D0 */
        regs = 0;
        for (int r = 0; r < 16; r++)
            regs |= (list >> (15 - r) & 1) << r;
        size = op & 0x40 ? 4 : 2;
    } else if ((op & 0xFFBF) == 0x4C9F) { /* movem (A7)+,list */
        regs = list;
        size = op & 0x40 ? 4 : 2;
        pull = true;
    } else {
        /* move.b x,-(A7) takes two bytes to keep A7 even, and only writes the first. The other one
           is from what was on the stack before, where C hasn't been putting what the original has.
         */
        uint32_t next = reg(M68K_REG_A7) + 1;
        if ((op & 0xFFC0) == 0x1F00 && next < RAM_SIZE)
            mark_garbage(next);
        return;
    }
    uint32_t a = pull ? before : reg(M68K_REG_A7);
    for (int r = 0; r < 15; r++) {
        if (!(regs >> r & 1))
            continue;
        bool any = false;
        for (int byte = (int)size - 1; byte >= 0; byte--, a++) {
            if (a >= RAM_SIZE)
                return;
            if (pull) {
                any |= host_garbage(a);
            } else if (is_garbage(r, byte) && !mark_garbage(a)) {
                return;
            }
        }
        if (any)
            Garbage.regs |= 1u << r, Garbage.was[r] = reg(M68K_REG_D0 + r);
    }
}

/* Below where C took over, the stack isn't as the reference has it. */
static void replace_garbage(void)
{
    int kept = 0;
    for (int i = 0; i < PushedCount; i++) {
        uint32_t a = PushedAt[i];
        if (sched_c_stack(a)) {
            PushedAt[kept++] = a;
            continue;
        }
        if (host_garbage(a) && Sync.memory)
            ram[a] = Sync.memory[a];
        Pushed[a] = 0;
    }
    PushedCount = kept;
    Garbage.regs = 0;
}

/* --- Where the reference has something come --- */

static bool left_out(const trap *t)
{
    return LeftOut == trap_whole(t)->addr || LeftOut == EVERYTHING;
}

/* The one that has the original's instruction at pc in C, or NULL. */
static const trap *translated(uint32_t pc)
{
    const trap *t = CodeOf[pc % RAM_SIZE / 2];
    return t && !left_out(t) ? t : NULL;
}

/* Whether D0-A6, by number, is as the reference has it. */
static bool same_reg(int r, unsigned ref)
{
    unsigned differs = reg(M68K_REG_D0 + r) ^ ref;
    return !differs || !(differs & ~garbage_in(r));
}

/* How many cycles the original takes from pc, the start of C's next block, to an instruction there.
   Or -1 if it isn't in that block. After a branch that isn't taken, C charges 4 cycles less than
   the block takes, so its last instruction can be right at the end.
   ponytail: a rol.l D5 counts as one by 0, so in a sprite's row this can be up to 160 cycles short.
   The next VBL's cycle corrects the clock again. */
static int into_block(uint32_t pc, int cycles, uint32_t there)
{
    bool left_over = false;
    int into = 0;
    if (there < pc || there - pc >= LINE / 2) /* 2 bytes take 4 cycles or more */
        return -1;
    while (pc < there) {
        timing_insn in = timing_count(pc, &left_over);
        if (in.ends)
            return -1;
        into += in.cycles;
        pc += in.len;
    }
    return pc == there && into <= cycles ? into : -1;
}

/* How many cycles it is from here to where the reference has event e, or -1 if it isn't here: 0 for
   the original, with NO_BLOCK, and up to so many cycles if C is about to start a block of them.
   That can be 0 too, for one instruction after a branch that isn't taken. C's own stack and
   registers don't tell anything. */
static int cycles_to(const hybrid_event *e, uint32_t pc, int cycles)
{
    bool block = cycles != NO_BLOCK, c = block && Coroutines[Current].c_stack;
    int into = block ? into_block(pc, cycles, e->pc) : pc == e->pc ? 0 : -1;
    if (into < 0 || (reg(M68K_REG_SR) >> 8 & 7) >= (e->what == EVENT_VBL ? 4u : 6u))
        return -1;
    uint32_t sp = reg(M68K_REG_A7), stack = sched_c_stack(sp);
    if (sp != e->sp && !(stack && stack == sched_c_stack(e->sp))) /* C doesn't push the same */
        return -1;
    if (!e->exact)
        return into;
    for (int r = c ? 13 : 0; r < (c ? 14 : 15); r++) /* A5 is the task */
        if (!same_reg(r, e->regs[r]))
            return -1;
    return !Sync.tasks_there || Sync.tasks_there() ? into : -1;
}

/* Where the port's own clock has the VBL of frame n. The first has been pending since before the
   entry point. */
static int64_t own_vbl_cycle(long n) { return n < 2 ? 0 : frame_start(n) + VBL_AT; }

/* All that a step changes while LookingAhead, for look_ahead to put back, but for the coroutines. A
   variable that's missing here makes parity change what it measures. Pushed is large and mostly
   empty, so copy_state only keeps what's set in it. */
static const struct {
    void *at;
    size_t size;
} State[] = {
    {ram, sizeof ram},
    {Io, sizeof Io},
    {Psg, sizeof Psg},
    {&Clock, sizeof Clock},
    {&TimerBPending, sizeof TimerBPending},
    {&KeyboardPending, sizeof KeyboardPending},
    {&NextReply, sizeof NextReply},
    {&ReplyLeft, sizeof ReplyLeft},
    {&SentAt, sizeof SentAt},
    {&LineEnd, sizeof LineEnd},
    {&Line, sizeof Line},
    {&TimerBCount, sizeof TimerBCount},
    {&TimingLeftOver, sizeof TimingLeftOver},
    {&Garbage, sizeof Garbage},
    {Interrupted, sizeof Interrupted},
    {&Nested, sizeof Nested},
    {PushedAt, sizeof PushedAt},
    {&PushedCount, sizeof PushedCount},
    {Stop, sizeof Stop},
};
static uint8_t Saved[RAM_SIZE + IO_SIZE + sizeof PushedAt + 0x1000];

static void copy_state(bool back)
{
    static uint16_t pushed[MAX_PUSHED];
    uint8_t *p = Saved;
    for (int i = 0; i < PushedCount; i++) {
        if (!back)
            pushed[i] = Pushed[PushedAt[i]];
        else
            Pushed[PushedAt[i]] = 0;
    }
    for (size_t i = 0; i < sizeof State / sizeof *State; p += State[i++].size)
        memcpy(back ? State[i].at : p, back ? p : State[i].at, State[i].size);
    for (int i = 0; back && i < PushedCount; i++)
        Pushed[PushedAt[i]] = pushed[i];
    if (back)
        m68k_set_context(p);
    else
        m68k_get_context(p);
    sched_copy(back);
}

static void start_looking(void)
{
    LookingAhead = true;
    copy_state(false);
}

static void stop_looking(void)
{
    LookingAhead = false;
    copy_state(true);
}

/* A place on the way ahead, without e, an EVENT_VBL. */
static void look(const hybrid_event *e, uint32_t pc, int cycles)
{
    int64_t off = Clock + IRQ_ENTRY - e->cycle;
    if (off >= Nearest && OwnThere != NOT_YET)
        sched_outside(stop_looking);
    if (off < Nearest && off + cycles >= -Nearest) {
        int into = cycles_to(e, pc, cycles);
        if (into >= 0 && llabs(off + into) < Nearest) {
            VblThere = Clock + into;
            OwnVbl.off = off + into;
            Nearest = llabs(off + into);
        }
    }
    if (OwnThere == NOT_YET && Clock >= own_vbl_cycle(Frame + 1) &&
        (reg(M68K_REG_SR) >> 8 & 7) < 4) {
        OwnThere = Clock;
        if (Sync.own_vbl)
            Sync.own_vbl();
    }
    if (off >= VBL_WINDOW || pc == DISK_IO)
        sched_outside(stop_looking);
}

/* Runs on without e, an EVENT_VBL, and goes back again. That tells where the port's own clock would
   have had it, and which of the places that look like the reference's is the nearest: a loop gets
   to the same one on every turn. The way ahead goes through other tasks, so this returns at its
   start too, with LookingAhead set, and look has the rest of it. */
static void look_ahead(void)
{
    VblThere = NOWHERE;
    OwnThere = NOT_YET;
    Nearest = VBL_WINDOW;
    sched_outside(start_looking);
    if (LookingAhead)
        return;
    OwnVbl.known = VblThere != NOWHERE && OwnThere != NOT_YET;
    OwnVbl.missed = OwnVbl.known && OwnThere != VblThere;
}

/* The original's registers where the reference has e, instead of what C has in them. */
static void set_regs(const hybrid_event *e)
{
    if (!e->exact)
        return;
    for (int r = 0; r < 16; r++)
        set_reg(event_reg(r), e->regs[r]);
    replace_garbage();
}

/* The place, too. */
static void set_place(const hybrid_event *e)
{
    uint32_t sp = reg(M68K_REG_A7);
    set_regs(e);
    set_reg(M68K_REG_PC, e->pc);
    if (e->sp < sp && sched_c_stack(sp))
        set_reg(M68K_REG_A7, e->sp);
}

/* Whether a byte from the keyboard controller, or the end of a load, comes here. In C, that's the
   block with the reference's instruction, or the next one if it's right at the end. So C reads what
   the byte changes at the end of a block. */
static bool comes(const hybrid_event *e, uint32_t pc, int cycles)
{
    int into = AtNext ? 0 : cycles_to(e, pc, cycles);
    AtNext = into > 0 && into == cycles;
    return into >= 0 && !AtNext;
}

/* What the reference has come here, in place of schedule. In a load, the original is where the
   reference has it from the start. It returns how far into C's next block that is. */
static int sync(uint32_t pc, int cycles, bool waiting)
{
    const hybrid_event *e = &Sync.events[Next];
    int64_t off = Clock + IRQ_ENTRY - e->cycle;
    int window = e->what == EVENT_KEYBOARD ? KEYBOARD_WINDOW : VBL_WINDOW, into = 0;
    if (off < (waiting ? 0 : -window))
        return 0;
    if (waiting && in_disk_io(e->pc)) {
        OwnVbl.known = false;
        set_reg(M68K_REG_PC, e->pc);
        set_reg(M68K_REG_A7, e->sp);
        set_regs(e);
    } else if (e->what == EVENT_VBL) {
        if (VblThere == NOT_YET)
            look_ahead();
        if (LookingAhead) {
            look(e, pc, cycles);
            return 0;
        }
        if (VblThere == NOWHERE ? off < window : Clock + (cycles > 0 ? cycles - 1 : 0) < VblThere)
            return 0;
        if (VblThere == NOWHERE) {
            Misplaced[EVENT_VBL]++;
        } else {
            into = (int)(VblThere - Clock);
            set_place(e);
        }
    } else if (!(waiting && e->what == EVENT_LOADED) && !comes(e, pc, cycles)) {
        if (off < window)
            return 0;
        Misplaced[e->what]++;
    }
    Next++;
    if (e->what == EVENT_VBL) {
        Clock = e->cycle - IRQ_ENTRY;
        VblPending = true;
    } else if (e->what == EVENT_KEYBOARD) {
        receive(e->byte);
    } else {
        Clock = e->cycle; /* a byte may have come at another turn of the same loop */
        if (waiting)
            disk_io_end();
    }
    return into;
}

/* All that comes before the instruction at pc, or before C's block of so many cycles there. It
   returns how far into that an interrupt of the reference's comes. */
static int arrive(uint32_t pc, int cycles, bool waiting)
{
    count_lines();
    if (LookingAhead)
        look(&Sync.events[Next], pc, cycles);
    else if (Next < Sync.count)
        return sync(pc, cycles, waiting);
    else if (!Sync.count)
        schedule(waiting);
    return 0;
}

/* --- The original --- */

static void step(void);

/* Goes on until the stack is back at sp. */
static void run_until(uint32_t sp)
{
    do
        step();
    while (reg(M68K_REG_A7) < sp);
}

void jump_original(uint32_t addr, uint32_t sp)
{
    set_reg(M68K_REG_PC, addr);
    run_until(sp);
}

void call_original(uint32_t addr)
{
    uint32_t sp = reg(M68K_REG_A7);
    leave_garbage();
    push(0, 4); /* the original doesn't look at where it returns to */
    jump_original(addr, sp);
}

/* Takes the interrupt that's due, from C or from the original under it, which go on when its
   handler is through. */
static void run_handler(void)
{
    uint32_t sp = reg(M68K_REG_A7);
    take(deliverable());
    run_until(sp);
}

static void run_trap(const trap *t)
{
    coroutine *me = &Coroutines[Current];
    uint32_t regs[16], sp = reg(M68K_REG_A7), before = me->c_stack;
    for (int r = 0; r < 16; r++)
        regs[r] = reg(event_reg(r));
    if (t->kind != TRAP_EXACT && !before)
        me->c_stack = sp;
    /* It may have interrupted Unpack, which has something else there. */
    if (t->kind == TRAP_INTERRUPT)
        set_reg(M68K_REG_A6, Vars);
    if (t->with)
        t->with(regs);
    else
        t->fn();
    if (t->kind != TRAP_EXACT) {
        me->c_stack = before;
        for (int r = 0; r < 15; r++)
            if (t->kind == TRAP_INTERRUPT || (r != A3 && r != A4)) /* cpu_set_a3 */
                set_reg(event_reg(r), regs[r]);
    }
    if (t->kind == TRAP_INTERRUPT) { /* its rte */
        handler_over();
        set_reg(M68K_REG_A7, sp + 6);
        set_reg(M68K_REG_SR, rd16(sp));
        set_reg(M68K_REG_PC, rd32(sp + 2));
        return;
    }
    if (t->kind == TRAP_ROUTINE) {
        set_reg(M68K_REG_SR, (reg(M68K_REG_SR) & 0xFF00) | (regs[15] & 0xFF));
        leave_garbage();
    }
    set_reg(M68K_REG_PC, rd32(reg(M68K_REG_A7))); /* C has charged the rts */
    set_reg(M68K_REG_A7, reg(M68K_REG_A7) + 4);
}

/* One step: an interrupt, a trap, or one instruction. */
static void step(void)
{
    uint32_t pc = reg(M68K_REG_PC), sp = reg(M68K_REG_A7);
    bool waiting = Load.on && in_disk_io(pc);
    arrive(pc, NO_BLOCK, waiting);
    if (waiting && Load.on)
        select_drive();
    if (deliverable()) {
        if (sched_c_stack(sp)) {
            run_handler();
            set_reg(M68K_REG_A7, sp);
        } else {
            take(deliverable());
        }
        return;
    }
    if (waiting) {
        Clock += WAIT_STEP;
        return;
    }
    pc = reg(M68K_REG_PC);
    if (pc < PROGRAM || pc >= RAM_SIZE)
        stop("the original went on at $%06X, where it has no code", (unsigned)pc);
    if (pc == DISK_IO) {
        disk_io();
        return;
    }
    if (TrapAt[pc / 2]) {
        run_trap(TrapAt[pc / 2]);
        return;
    }
    if (!Frontier.pc && !LookingAhead)
        Frontier = (hybrid_frontier){pc, Frame > 1 ? Frame - 1 : 0};
    Wait = 0;
    if (pc == TASK_EXIT) /* left out */
        task_ends(reg(M68K_REG_A5));
    unsigned op = rd16(pc), list = rd16(pc + 2);
    int changed = Garbage.regs ? changes(op) : -1;
    unsigned garbage = changed < 0 ? 0 : garbage_in(changed);
    Clock += timing_step();
    follow_garbage(op, list, sp);
    if (op == RTE)
        handler_over();
    if (garbage)
        Garbage.was[changed] =
            (Garbage.was[changed] & ~garbage) | (reg(M68K_REG_D0 + changed) & garbage);
    Clock += (Wait + 3) & ~3;
}

/* A task of the original's, or MainLoop. */
static void run_original(void)
{
    for (;;)
        step();
}

/* --- For C --- */

void charge(uint32_t block, int cycles)
{
    uint32_t sp = reg(M68K_REG_A7), a3 = reg(M68K_REG_A3), a4 = reg(M68K_REG_A4),
             a6 = reg(M68K_REG_A6);
    if (block == LeftOut)
        stop("C doesn't leave $%06X to the original, as it should (ORIGINAL)", (unsigned)block);
    if (!CodeOf[block / 2]) /* and comes has to know that it's in C */
        stop("$%06X is in none of the traps", (unsigned)block);
    if (!LookingAhead)
        Ran[block / 2] = true;
    set_reg(M68K_REG_PC, block);
    cycles -= arrive(block, cycles, false);
    while (deliverable()) {
        run_handler();
        /* what it interrupted hasn't run yet, so the next one can come right there */
        cycles -= arrive(reg(M68K_REG_PC), cycles, false);
    }
    set_reg(M68K_REG_A7, sp);
    if (Coroutines[Current].c_stack) { /* the reference has what the original does with them here */
        set_reg(M68K_REG_A3, a3), set_reg(M68K_REG_A4, a4);
        set_reg(M68K_REG_A6, a6); /* Unpack has something else than Vars there */
    }
    Clock += cycles;
    Charged = cycles;
}

/* C's instructions with the hardware come after their charge, but Musashi's before theirs. */
static void start_access(void) { Clock -= Charged, Wait = 0; }
static void end_access(void) { Clock += Charged + ((Wait + 3) & ~3); }

uint8_t hw_rd8(uint32_t a)
{
    start_access();
    uint8_t v = io_read(a);
    end_access();
    return v;
}

void hw_wr8(uint32_t a, uint8_t v)
{
    start_access();
    io_write(a, v);
    end_access();
}

void hw_set(uint32_t a, uint8_t bits) { hw_wr8(a, hw_rd8(a) | bits); }
void hw_clear(uint32_t a, uint8_t bits) { hw_wr8(a, (uint8_t)(hw_rd8(a) & ~bits)); }

void psg_write(uint8_t r, uint8_t v)
{
    start_access();
    io_write(PSG_SELECT, r);
    io_write(PSG_WRITE, v);
    end_access();
}

bool original(const uint32_t *call, size_t n)
{
    if (call[0] != LeftOut)
        return false;
    for (size_t i = 1; i + 1 < n; i += 2)
        set_reg(event_reg((int)call[i]), call[i + 1]);
    call_original(call[0]);
    return true;
}
uint32_t cpu_reg(int r) { return reg(event_reg(r)); }

void cpu_store(uint32_t a, uint16_t regs)
{
    for (int r = 0; r < 15; r++)
        if (regs >> r & 1)
            wr32(a, cpu_reg(r)), a += 4;
}

void cpu_mask(unsigned level) { set_reg(M68K_REG_SR, (reg(M68K_REG_SR) & 0xF8FF) | level << 8); }
uint32_t cpu_sp(void) { return reg(M68K_REG_A7); }
void cpu_set_sp(uint32_t sp) { set_reg(M68K_REG_A7, sp); }
uint32_t cpu_task(void) { return reg(M68K_REG_A5); }
void cpu_set_d0(uint32_t v) { set_reg(M68K_REG_D0, v); }
void cpu_set_a0(uint32_t v) { set_reg(M68K_REG_A0, v); }
void cpu_set_a3(uint32_t v) { set_reg(M68K_REG_A3, v); }
void cpu_set_a4(uint32_t v) { set_reg(M68K_REG_A4, v); }

void cpu_push_a0_a4(void)
{
    uint32_t sp = reg(M68K_REG_A7);
    set_reg(M68K_REG_A7, sp - 8);
    wr32(sp - 8, reg(M68K_REG_A0));
    wr32(sp - 4, reg(M68K_REG_A4));
    follow_garbage(0x48E7, 0x0088, sp); /* the original's movem */
}

void cpu_pull_a0_a4(void)
{
    uint32_t sp = reg(M68K_REG_A7);
    set_reg(M68K_REG_A0, rd32(sp));
    set_reg(M68K_REG_A4, rd32(sp + 4));
    set_reg(M68K_REG_A7, sp + 8);
    follow_garbage(0x4CDF, 0x1100, sp);
}

void cpu_set_task(uint32_t task)
{
    set_reg(M68K_REG_A5, task);
    if (Coroutines[Current].c_stack)
        leave_garbage();
}

void task_ends(uint32_t task)
{
    if (TaskExitHook && !LookingAhead)
        TaskExitHook(task);
}

void go_on(uint32_t at)
{
    const trap *t = translated(at);
    bool c = t && t->kind == TRAP_TASK && t->addr == at;
    if (!c && Coroutines[Current].c_stack)
        leave_garbage();
    Coroutines[Current].c_stack = c ? reg(M68K_REG_A7) : 0;
    if (c) {
        t->fn();
        return;
    }
    set_reg(M68K_REG_PC, at);
    run_original();
}

/* From where host_init has left the PC. */
static void start(void) { go_on(reg(M68K_REG_PC)); }

void stop(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(Stop, sizeof Stop, format, args);
    va_end(args);
    if (LookingAhead)
        sched_outside(stop_looking);
    for (;;)
        sched_outside(NULL);
}

/* For tools/coverage.c: what has run, to the file that $RODLAND_COVERAGE names. */
static void save_coverage(void)
{
    const char *path = getenv("RODLAND_COVERAGE");
    FILE *f = fopen(path, "w");
    for (uint32_t a = 0; f && a < RAM_SIZE; a += 2)
        if (Ran[a / 2])
            fprintf(f, "c %04X\n", (unsigned)a);
    if (f && Frontier.pc)
        fprintf(f, "original %04X\n", (unsigned)Frontier.pc);
    if (!f || fclose(f))
        fprintf(stderr, "can't write %s\n", path);
}

void host_init(void)
{
    static bool ready;
    if (!ready) {
        timing_init();
        if (getenv("RODLAND_COVERAGE"))
            atexit(save_coverage);
    }
    ready = true;
    /* as the system ROM and the disk's loader leave it */
    memset(Io, 0, sizeof Io);
    Io[IO_SCREEN_HIGH] = 0x07, Io[IO_SCREEN_MID] = 0x80;
    Io[MFP_IERB] = Io[MFP_IMRB] = KEYBOARD;
    memset(Psg, 0, sizeof Psg);
    Psg[7] = 0xC0, Psg[14] = 0x27;

    Clock = SentAt = 0;
    Frame = 0;
    memset(Misplaced, 0, sizeof Misplaced);
    VblPending = TimerBPending = KeyboardPending = false;
    NextVbl = 0;
    LineEnd = frame_start(2) + LINE_END;
    Line = ReplyLeft = 0;
    Load.on = false;
    Frontier.pc = 0;
    Next = 0;
    AtNext = false;
    VblThere = NOT_YET;
    OwnVbl = (hybrid_own_vbl){0};
    Stop[0] = 0;
    Garbage.regs = 0;
    Nested = 0;
    memset(Pushed, 0, sizeof Pushed);
    PushedCount = 0;
    for (const trap *t = Traps; t < Traps + TrapCount; t++) {
        if (t->kind != TRAP_TASK && t->kind != TRAP_PART)
            TrapAt[t->addr / 2] = left_out(t) ? NULL : t;
        for (uint32_t a = t->addr; a < t->end; a += 2)
            CodeOf[a / 2] = t;
    }
    sched_init(start);

    m68k_pulse_reset();
    timing_step(); /* only the reset exception: no instruction runs */
    TimingLeftOver = false;
    for (int r = 0; r < 15; r++)
        set_reg(M68K_REG_D0 + r, 0);
    set_reg(M68K_REG_A6, Vars);
    set_reg(M68K_REG_A7, MainStack + 0x100); /* MainInit's, from its first instruction on */
    set_reg(M68K_REG_SR, 0x2700);
    set_reg(M68K_REG_PC, ENTRY_POINT);
}

bool host_run(long last, char *err, size_t errlen)
{
    if (Frame < last && !Stop[0]) {
        Last = last;
        sched_run();
    }
    if (Stop[0])
        snprintf(err, errlen, "frame %ld: %s", Frame, Stop);
    return !Stop[0];
}
