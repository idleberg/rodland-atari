#ifndef HYBRID_H
#define HYBRID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hw.h"
#include "video.h"

/* The hybrid dev build (ADR 0005): the original runs on Musashi from the entry point, over the
   port's ram, with the little of the Atari's hardware that it uses. Traps by address hand it to C:
   what's translated (traps.h), and DiskIo. Everything is timed on one clock, in CPU cycles since
   the entry point (ADR 0008). Never shipped. */

#define CPU_HZ 8021247 /* an STE's, for 50 Hz */

/* The start of frame n, which is the first of 313 lines, as Hatari counts them. Frame 1 has begun
   before the entry point, and at 60 Hz, so it isn't a whole one (bootstrap ticket 04). */
#define FRAME_CYCLES 160256
static inline int64_t frame_start(long n)
{
    return n < 2 ? -13028 : 121524 + (int64_t)(n - 2) * FRAME_CYCLES;
}

/* DiskIo is one trap (hybrid.c), and what a reference has inside it is the wait for a load. */
#define DISK_IO 0x00F518u
#define DISK_IO_END 0x00FA22u

/* Where a reference has something come to the original, for parity (ADR 0008). */
typedef struct {
    enum { EVENT_KEYBOARD, EVENT_LOADED, EVENT_VBL } what;
    uint8_t byte;      /* EVENT_KEYBOARD: from the keyboard controller */
    uint32_t pc, sp;   /* what it interrupted. EVENT_LOADED: where DiskIo returns to */
    int64_t cycle;     /* at the handler's first instruction. EVENT_LOADED: at DiskIo's rts */
    bool exact;        /* it interrupted these too: */
    uint32_t regs[16]; /* D0-D7, A0-A6 and SR */
} hybrid_event;

/* What the reference has from here to the start of the next frame, in order, with that frame's
   EVENT_VBL last. VblHook sets it. Without any, the port's own clock decides. */
typedef struct {
    const hybrid_event *events;
    size_t count;
    /* Whether the original's tasks are where the reference has them at the EVENT_VBL. The registers
       can't tell that: a list of tasks that wait looks the same each time around. */
    bool (*tasks_there)(void);
    /* Called with the original where the port's own clock would have had the EVENT_VBL, to look at
       it. Or NULL. */
    void (*own_vbl)(void);
    const uint8_t *memory; /* the reference's at the EVENT_VBL. Or NULL */
} hybrid_sync;

/* How far the port's own clock was off at the reference's last VBL (ADR 0008). */
typedef struct {
    bool known;  /* not in a load, which has no code, and not if the VBL couldn't be found */
    bool missed; /* a model miss: it would have come at another instruction */
    int64_t off; /* the port's cycle at the reference's place, less the reference's */
} hybrid_own_vbl;

/* A load that's going on. The original's part of it isn't run, so what DiskIo has on its stack and
   in the buffer meanwhile isn't there. */
typedef struct {
    bool on;
    uint32_t sp;       /* where the return address is */
    uint32_t to, size; /* the buffer that's read to */
} hybrid_load;

extern hybrid_sync Sync;
extern hybrid_load Load;
extern hybrid_own_vbl OwnVbl;
extern long Frame; /* the last one whose VBL handler has started, from 1 */
extern int64_t Clock;
extern long Misplaced[3];     /* events that couldn't come where the reference has them, by what */
extern void (*VblHook)(void); /* called when a frame's VBL handler is about to start, or NULL */
extern void (*TaskExitHook)(uint32_t task); /* called when a task ends, with its block, or NULL */
/* Called when a load starts, for the cycle at which it's over. NULL: at the port's own rate. */
extern int64_t (*LoadEndHook)(void);
/* Called when the game writes one of the sound chip's registers, at Clock, or NULL. */
extern void (*PsgHook)(unsigned reg, uint8_t value);
/* Where Musashi first ran an instruction of the original, and the C frontier: the last frame before
   that. While it hasn't run any, pc is 0. */
typedef struct {
    uint32_t pc;
    long frame;
} hybrid_frontier;
extern hybrid_frontier Frontier;
/* The address of a routine or task that is in C, and runs on Musashi all the same. Or EVERYTHING,
   or 0. Set it before host_init. */
#define EVERYTHING 1
extern uint32_t LeftOut;
extern uint8_t Joystick[2]; /* the bytes for port 0 and port 1, on the port's own clock */
extern uint8_t Key;         /* and one from the keyboard, which is 0 again once it's in */

#define IO_START 0xFF8000u
#define IO_SIZE 0x8000u
extern uint8_t Io[IO_SIZE]; /* the hardware's registers (hw.h), as last written */
extern uint8_t Psg[16];     /* the sound chip's own */
/* What the frame that has just ended showed, at the start of each VBL handler. Frame 1 isn't a
   whole one and shows nothing. */
extern video_line Picture[SCREEN_H];

/* Whether the byte at a is something that C left in a register, and the original has saved on a
   stack: the reference has something else there, which isn't used either. */
bool host_garbage(uint32_t a);

/* At the entry point, with the entry image that's in ram (disk.h). */
void host_init(void);

/* Runs up to the start of frame last. False if the original has gone where it has no code or asked
   for something that isn't there, with the reason in err. */
bool host_run(long last, char *err, size_t errlen);

#endif
