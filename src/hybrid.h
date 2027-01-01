#ifndef HYBRID_H
#define HYBRID_H

#include "host.h"

/* The hybrid dev build (ADR 0005): the original runs on Musashi from the entry point, over the
   port's ram, with the little of the Atari's hardware that it uses. Traps by address hand it to C:
   what's translated (traps.h), and DiskIo. Never shipped. */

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

extern hybrid_sync Sync;
extern hybrid_own_vbl OwnVbl;
extern long Misplaced[3]; /* events that couldn't come where the reference has them, by what */
extern void (*TaskExitHook)(uint32_t task); /* called when a task ends, with its block, or NULL */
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

/* Whether the byte at a is something that C left in a register, and the original has saved on a
   stack: the reference has something else there, which isn't used either. */
bool host_garbage(uint32_t a);

#endif
