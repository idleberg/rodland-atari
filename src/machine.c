/* The Atari around the CPU, for both hosts, with ADR 0008's clock. */
#include "machine.h"

#include <stdio.h>
#include <string.h>

#include "disk.h"
#include "game.h"
#include "mem.h"
#include "scheduler.h"

#define RTS 16 /* cycles */

/* The picture: 200 lines of 512 cycles, after 63 without one. Timer B counts the end of each, and
   its handler starts 468 cycles into the line, as measured in Hatari. */
#define LINE_END (63 * LINE + 468 - IRQ_ENTRY)

/* On the port's own clock (ADR 0008), all measured in Hatari. */
#define KEYBOARD_BYTE 10240      /* 10 bits at 7,812.5 a second, both ways. One more can wait */
#define VBL_AT (128 - IRQ_ENTRY) /* after a frame's start */
#define ASK_JOYSTICKS 0x16
#define REPLY 0xFDu    /* its first byte, before port 0's and port 1's */
#define REPLY_AT 27200 /* after the question: 25,600 to 28,700, and it's never the same */

/* DiskIo's own clock, from the 21 loads in 5,500 frames of the attract mode. The disk turns 5 times
   a second with 10 sectors on a track, and it takes about 6 frames to get to the first. With
   DISK_MOTOR_OFF, it also waits for 800,000 turns of a loop at $FA14.
   ponytail: no wait for the motor to get to speed, which is another 60 frames after such a load */
#define LOAD_SECTOR 160425
#define LOAD_SEEK (6 * FRAME_CYCLES)
#define LOAD_MOTOR_OFF 16000000
#define DRIVE_ON 1000 /* about, from its first instruction until it selects the drive */

machine Machine;
machine_load Load;
bool LookingAhead;
char Stop[200];
long Frame;
int64_t Clock;
void (*VblHook)(void);
int64_t (*LoadEndHook)(void);
void (*PsgHook)(unsigned reg, uint8_t value);
uint8_t Joystick[2], Key, Io[IO_SIZE], Psg[16];
video_line Picture[SCREEN_H];

static long Last; /* host_run's */

/* --- The registers --- */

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

uint8_t io_read(uint32_t a)
{
    Machine.wait += wait_states(a);
    if (a == ACIA_CTRL)
        return (uint8_t)(Machine.keyboard | (Clock >= Machine.sent_at - KEYBOARD_BYTE) << 1);
    if (a == ACIA_DATA) {
        Machine.keyboard = false;
        return Machine.received;
    }
    if (a == ACIA_MIDI_DATA) /* never in a game, but a test puts a byte there */
        Io[ACIA_MIDI_CTRL] &= 0x7F;
    return Io[a];
}

void io_write(uint32_t a, uint8_t v)
{
    Machine.wait += wait_states(a);
    if (a == MFP_ISRA || a == MFP_ISRB)
        v &= Io[a]; /* a handler clears its bit, and nothing can set one */
    Io[a] = v;
    if (a == MFP_TBDR && !Io[MFP_TBCR])
        Machine.timer_b_count = v;
    else if (a == MFP_IERA && !(v & TIMER_B))
        Machine.timer_b = false;
    else if (a == PSG_WRITE) {
        Psg[Io[PSG_SELECT] & 15] = v;
        if (PsgHook && !LookingAhead)
            PsgHook(Io[PSG_SELECT] & 15, v);
    } else if (a == ACIA_DATA) {
        Machine.sent_at = (Machine.sent_at > Clock ? Machine.sent_at : Clock) + KEYBOARD_BYTE;
        if (v == ASK_JOYSTICKS)
            Machine.next_reply = Clock + REPLY_AT, Machine.reply_left = 3;
    }
}

/* C's instructions with the hardware come after their charge, but the original's before theirs. */
static void start_access(void) { Clock -= Machine.charged, Machine.wait = 0; }
static void end_access(void) { Clock += Machine.charged + ((Machine.wait + 3) & ~3); }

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

/* --- Interrupts --- */

uint32_t interrupt_due(unsigned sr)
{
    unsigned mask = sr >> 8 & 7;
    if (mask < 6 && !(Io[MFP_ISRA] & TIMER_B)) {
        if (Machine.timer_b && Io[MFP_IMRA] & TIMER_B)
            return VEC_TIMER_B;
        if (Machine.keyboard && Io[MFP_IERB] & Io[MFP_IMRB] & ~Io[MFP_ISRB] & KEYBOARD)
            return VEC_KEYBOARD;
    }
    return mask < 4 && Machine.vbl ? VEC_VBL : 0;
}

unsigned interrupt_sr(uint32_t vector, unsigned sr)
{
    return (sr & 0xFF) | (vector == VEC_VBL ? 0x2400 : 0x2600);
}

void interrupt_taken(uint32_t vector)
{
    Clock += IRQ_ENTRY;
    if (vector == VEC_TIMER_B) {
        Machine.timer_b = false;
        Io[MFP_ISRA] |= TIMER_B;
    } else if (vector == VEC_KEYBOARD) {
        Io[MFP_ISRB] |= KEYBOARD;
    } else {
        Machine.vbl = false;
        Frame++;
        Machine.screen = (uint32_t)Io[IO_SCREEN_HIGH] << 16 | (uint32_t)Io[IO_SCREEN_MID] << 8;
        if (VblHook)
            sched_outside(VblHook);
        while (Frame >= Last)
            sched_outside(NULL);
    }
}

void receive(uint8_t byte)
{
    Machine.received = byte;
    Machine.keyboard = true;
}

/* Keeps the line that has just been shown. */
static void show_line(void)
{
    video_line *l = &Picture[Machine.line];
    for (unsigned i = 0; i < sizeof l->planes; i++)
        l->planes[i] = rd8(Machine.screen + (unsigned)Machine.line * sizeof l->planes + i);
    memcpy(l->palette, Io + IO_PALETTE, sizeof l->palette);
}

void count_lines(void)
{
    while (Clock >= Machine.line_end) {
        if (!LookingAhead)
            show_line();
        if (Io[MFP_TBCR] == 8 && !--Machine.timer_b_count) {
            Machine.timer_b_count = Io[MFP_TBDR];
            Machine.timer_b = Io[MFP_IERA] & TIMER_B;
        }
        Machine.line_end += LINE;
        if (++Machine.line == SCREEN_H)
            Machine.line = 0, Machine.line_end += FRAME_CYCLES - SCREEN_H * LINE;
    }
}

void schedule(void)
{
    if (Clock >= Machine.next_vbl) { /* the first has been pending since before the entry point */
        Machine.vbl = true;
        Machine.next_vbl = Machine.next_vbl ? Machine.next_vbl + FRAME_CYCLES : own_vbl_cycle(2);
    }
    if (Machine.reply_left && Clock >= Machine.next_reply) {
        receive(Machine.reply_left == 3 ? REPLY : Joystick[2 - Machine.reply_left]);
        Machine.reply_left--;
        Machine.next_reply += KEYBOARD_BYTE;
    } else if (Key && !Machine.reply_left && !Machine.keyboard) {
        receive(Key);
        Key = 0;
    }
}

int64_t own_vbl_cycle(long n) { return n < 2 ? 0 : frame_start(n) + VBL_AT; }

/* --- DiskIo --- */

/* All of it is on side 0. */
void load_start(uint16_t first, uint16_t count, uint16_t flags, uint32_t at)
{
    unsigned op = flags & 0xFF, size = count * SECTOR_SIZE;
    if (op > 1 || first + count > DISK_SIZE / SECTOR_SIZE / 2 || at > RAM_SIZE ||
        size > RAM_SIZE - at) {
        stop("DiskIo can't do %X with %u sectors from %u on, at $%06X", op, count, first,
             (unsigned)at);
    }
    Load.on = true;
    Load.sp = cpu_sp();
    Load.from = first * SECTOR_SIZE, Load.to = at, Load.size = op ? 0 : size;
    Load.head = (uint16_t)((first + (count ? count - 1 : 0)) / 10 * 2);
    /* A write is on the disk from the start, and not from the end, which is two seconds later: the
       shell saves the high scores from there, and the player may quit before. */
    if (op)
        memcpy(disk + Load.from, ram + at, size);
    Load.end = Clock + LOAD_SEEK + (int64_t)count * LOAD_SECTOR +
               (flags & DISK_MOTOR_OFF ? LOAD_MOTOR_OFF : 0);
    if (LoadEndHook)
        Load.end = LoadEndHook();
    wr8(DiskDriveInUse, 0xFF);
    Load.drive_on = Clock + DRIVE_ON;
}

void load_select_drive(bool over)
{
    Psg[14] = (Psg[14] & 0xF8) | (Clock >= Load.drive_on && !over ? 5 : 7);
}

uint32_t load_finish(uint32_t *regs)
{
    memcpy(ram + Load.to, disk + Load.from, Load.size);
    wr16(0xFA1A, Load.head);
    Psg[14] |= 7;
    Clock += RTS;
    Load.on = false;
    regs[D0] = 0; /* it always finds the disk */
    regs[A1] = rd32(DiskTrackBuf);
    regs[SR] = (regs[SR] & 0xFF00) | Z;
    cpu_set_sp(Load.sp + 4);
    return rd32(Load.sp);
}

/* --- The host --- */

void machine_init(void)
{
    memset(Io, 0, sizeof Io);
    Io[IO_SCREEN_HIGH] = 0x07, Io[IO_SCREEN_MID] = 0x80;
    Io[MFP_IERB] = Io[MFP_IMRB] = KEYBOARD;
    memset(Psg, 0, sizeof Psg);
    Psg[7] = 0xC0, Psg[14] = 0x27;
    Clock = 0;
    Frame = 0;
    Machine = (machine){.line_end = frame_start(2) + LINE_END};
    Load.on = false;
    Stop[0] = 0;
}

void stop_reason(const char *format, va_list args) { vsnprintf(Stop, sizeof Stop, format, args); }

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
