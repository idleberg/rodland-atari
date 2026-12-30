/* The hybrid dev build (ADR 0005), with ADR 0008's clock and sync, from the arcade port's
   src/hybrid.c. Never shipped. */
#include "hybrid.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "disk.h"
#include "m68k.h"
#include "mem.h"
#include "timing.h"

#define ENTRY_POINT 0x004EB4u
#define PROGRAM 0x001000u /* no code is below it */
#define VARS 0x012470u    /* the game's A6 */

#define TASK_EXIT 0x005BD0u

#define VEC_VBL 0x070u
#define VEC_KEYBOARD 0x118u
#define VEC_TIMER_B 0x120u
#define IRQ_ENTRY 56 /* from an interrupt to its handler's first instruction */
#define RTS 16

/* The hardware's registers, in Io. */
#define MFP_START 0x7A00u
#define MFP_END 0x7A40u
#define MFP_IERA 0x7A07u
#define MFP_IERB 0x7A09u
#define MFP_ISRA 0x7A0Fu
#define MFP_ISRB 0x7A11u
#define MFP_IMRA 0x7A13u
#define MFP_IMRB 0x7A15u
#define MFP_TBCR 0x7A1Bu
#define MFP_TBDR 0x7A21u
#define PSG_SELECT 0x0800u
#define PSG_WRITE 0x0802u
#define ACIA_CTRL 0x7C00u
#define ACIA_DATA 0x7C02u
#define ACIA_END 0x7C08u /* after the MIDI port's, which KeyboardInt reads too */

/* The bits of the two interrupts, in the A and the B registers above. */
#define TIMER_B 0x01u
#define KEYBOARD 0x40u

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

/* How far from the reference's cycle an event is looked for: what the port's clock can be off by.
   A VBL's place is told by all of the registers and stacks, so it can't be mistaken for another. A
   byte's is told by the PC and SP only. */
#define VBL_WINDOW 4000
#define KEYBOARD_WINDOW 1000
#define NOT_YET -1
#define NOWHERE INT64_MAX
#define WAIT_STEP 16 /* the clock's step while DiskIo waits */

hybrid_sync Sync;
hybrid_load Load;
hybrid_own_vbl OwnVbl;
long Frame, Misplaced[3];
int64_t Clock;
void (*VblHook)(void);
void (*TaskExitHook)(uint32_t task);
int64_t (*LoadEndHook)(void);
void (*PsgHook)(unsigned reg, uint8_t value);
uint8_t Joystick[2], Key, Io[IO_SIZE], Psg[16];
video_line Picture[SCREEN_H];

static bool VblPending, TimerBPending, KeyboardPending;
static int Wait;          /* the cycles that the hardware has added to an instruction */
static uint8_t Received;  /* the keyboard controller's last byte */
static size_t Next;       /* of Sync.events */
static bool LookingAhead; /* nothing that happens now counts */
static int64_t VblThere; /* where Sync's EVENT_VBL comes on the port's clock. NOT_YET: not looked */
static int64_t NextVbl;  /* on the port's own clock, like the next three */
static int64_t NextReply;     /* the reply's next byte... */
static int ReplyLeft;         /* ...and how many there are left */
static int64_t LoadEnd;       /* when the load is over */
static unsigned LoadRegs[15]; /* what DiskIo found in D0-A6 */
static int64_t SentAt;        /* when the last byte to the keyboard controller is out */
static int64_t LineEnd;       /* the next end of a line of the picture... */
static int Line;              /* ...and which one that is */
static uint32_t Screen;       /* the frame's screen address */
static uint8_t TimerBCount;   /* lines to go */
static char Stop[200];        /* why host_run can't go on */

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
        snprintf(Stop, sizeof Stop, "DiskIo can't do %X with %u sectors from %u on, at $%06X",
                 (unsigned)op, count, first, (unsigned)to);
        return;
    }
    for (int r = 0; r < 15; r++)
        LoadRegs[r] = reg(M68K_REG_D0 + r);
    Load.on = true;
    Load.sp = reg(M68K_REG_A7);
    Load.to = to, Load.size = op ? 0 : count * SECTOR_SIZE;
    LoadEnd = Clock + LOAD_SEEK + (int64_t)count * LOAD_SECTOR +
              (reg(M68K_REG_D3) & 0x8000 ? LOAD_MOTOR_OFF : 0);
    if (LoadEndHook)
        LoadEnd = LoadEndHook();
    wr8(VARS + 0x6A, 0xFF);
    Psg[14] = (Psg[14] & 0xF8) | 5; /* selects drive A */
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
    LoadRegs[M68K_REG_A1] = rd32(VARS + 0xEDE); /* DiskTrackBuf */
    for (int r = 0; r < 15; r++)
        set_reg(M68K_REG_D0 + r, LoadRegs[r]);
    set_reg(M68K_REG_SR, (reg(M68K_REG_SR) & 0xFF00) | 4);
    set_reg(M68K_REG_PC, rd32(Load.sp));
    set_reg(M68K_REG_A7, Load.sp + 4);
    Clock += RTS;
    Load.on = false;
}

/* --- Interrupts --- */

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
        Screen = (uint32_t)Io[IO_SCREEN_HIGH] << 16 | (uint32_t)Io[IO_SCREEN_MID] << 8;
        if (VblHook)
            VblHook();
    }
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
        l->planes[i] = rd8(Screen + (unsigned)Line * sizeof l->planes + i);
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

/* The register that a hybrid_event's regs[r] is of. */
static int event_reg(int r) { return r < 15 ? M68K_REG_D0 + r : M68K_REG_SR; }

/* Whether the original is where the reference has event e. */
static bool found(const hybrid_event *e, uint32_t pc)
{
    if (pc != e->pc || reg(M68K_REG_A7) != e->sp ||
        (reg(M68K_REG_SR) >> 8 & 7) >= (e->what == EVENT_VBL ? 4u : 6u))
        return false;
    for (int r = 0; e->exact && r < 16; r++)
        if (e->regs[r] != reg(event_reg(r)))
            return false;
    return !e->exact || !Sync.tasks_there || Sync.tasks_there();
}

/* Where the port's own clock has the VBL of frame n. The first has been pending since before the
   entry point. */
static int64_t own_vbl_cycle(long n) { return n < 2 ? 0 : frame_start(n) + VBL_AT; }

/* All that step changes while LookingAhead, for look_ahead to put back. A variable that's missing
   here makes parity change what it measures. */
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
    {Stop, sizeof Stop},
};
static uint8_t Saved[RAM_SIZE + IO_SIZE + 0x1000];

static void copy_state(bool back)
{
    uint8_t *p = Saved;
    for (size_t i = 0; i < sizeof State / sizeof *State; p += State[i++].size)
        memcpy(back ? State[i].at : p, back ? p : State[i].at, State[i].size);
    if (back)
        m68k_set_context(p);
    else
        m68k_get_context(p);
}

static void step(void);

/* Runs on without e, an EVENT_VBL, and goes back again. That tells where the port's own clock would
   have had it, and which of the places that look like the reference's is the nearest: a loop gets
   to the same one on every turn. */
static void look_ahead(const hybrid_event *e)
{
    int64_t own = NOT_YET, nearest = VBL_WINDOW;
    VblThere = NOWHERE;
    copy_state(false);
    LookingAhead = true;
    for (;;) {
        uint32_t pc = reg(M68K_REG_PC);
        int64_t off = Clock + IRQ_ENTRY - e->cycle, away = llabs(off);
        if (off >= nearest && own != NOT_YET)
            break;
        if (away < nearest && found(e, pc))
            VblThere = Clock, OwnVbl.off = off, nearest = away;
        if (own == NOT_YET && Clock >= own_vbl_cycle(Frame + 1) &&
            (reg(M68K_REG_SR) >> 8 & 7) < 4) {
            own = Clock;
            if (Sync.own_vbl)
                Sync.own_vbl();
        }
        if (off >= VBL_WINDOW || pc == DISK_IO || Stop[0])
            break;
        step();
    }
    LookingAhead = false;
    copy_state(true);
    OwnVbl.known = VblThere != NOWHERE && own != NOT_YET;
    OwnVbl.missed = OwnVbl.known && own != VblThere;
}

/* What the reference has come here, in place of schedule. In a load, the original is where the
   reference has it from the start. */
static void sync(uint32_t pc, bool waiting)
{
    const hybrid_event *e = &Sync.events[Next];
    int64_t off = Clock + IRQ_ENTRY - e->cycle;
    int window = e->what == EVENT_KEYBOARD ? KEYBOARD_WINDOW : VBL_WINDOW;
    if (off < (waiting ? 0 : -window))
        return;
    if (waiting && in_disk_io(e->pc)) {
        OwnVbl.known = false;
        set_reg(M68K_REG_PC, e->pc);
        set_reg(M68K_REG_A7, e->sp);
        for (int r = 0; e->exact && r < 16; r++)
            set_reg(event_reg(r), e->regs[r]);
    } else if (e->what == EVENT_VBL) {
        if (VblThere == NOT_YET)
            look_ahead(e);
        if (VblThere == NOWHERE ? off < window : Clock < VblThere)
            return;
        Misplaced[EVENT_VBL] += VblThere == NOWHERE;
    } else if (!(waiting && e->what == EVENT_LOADED) && !found(e, pc)) {
        if (off < window)
            return;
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
}

/* --- The original --- */

/* Where Musashi goes on in C: the routines that are translated, and DiskIo. */
static const struct {
    uint32_t addr;
    void (*fn)(void);
} Traps[] = {
    {DISK_IO, disk_io},
};

/* One step: an interrupt, a trap, or one instruction. */
static void step(void)
{
    uint32_t pc = reg(M68K_REG_PC), vector;
    bool waiting = Load.on && in_disk_io(pc);
    count_lines();
    if (LookingAhead)
        ;
    else if (Next < Sync.count)
        sync(pc, waiting);
    else if (!Sync.count)
        schedule(waiting);
    if ((vector = deliverable())) {
        take(vector);
        return;
    }
    if (waiting) {
        Clock += WAIT_STEP;
        return;
    }
    pc = reg(M68K_REG_PC);
    if (pc < PROGRAM || pc >= RAM_SIZE) {
        snprintf(Stop, sizeof Stop, "the original went on at $%06X, where it has no code",
                 (unsigned)pc);
        return;
    }
    for (size_t i = 0; i < sizeof Traps / sizeof *Traps; i++)
        if (pc == Traps[i].addr) {
            Traps[i].fn();
            return;
        }
    if (pc == TASK_EXIT && TaskExitHook && !LookingAhead)
        TaskExitHook(reg(M68K_REG_A5));
    Wait = 0;
    Clock += timing_step();
    Clock += (Wait + 3) & ~3;
}

void host_init(void)
{
    static bool ready;
    if (!ready)
        timing_init();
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
    Next = 0;
    VblThere = NOT_YET;
    OwnVbl = (hybrid_own_vbl){0};
    Stop[0] = 0;

    m68k_pulse_reset();
    timing_step(); /* only the reset exception: no instruction runs */
    TimingLeftOver = false;
    for (int r = 0; r < 15; r++)
        set_reg(M68K_REG_D0 + r, 0);
    set_reg(M68K_REG_A6, VARS);
    set_reg(M68K_REG_SR, 0x2700);
    set_reg(M68K_REG_PC, ENTRY_POINT);
}

bool host_run(long last, char *err, size_t errlen)
{
    while (Frame < last && !Stop[0])
        step();
    if (Stop[0])
        snprintf(err, errlen, "frame %ld: %s", Frame, Stop);
    return !Stop[0];
}
