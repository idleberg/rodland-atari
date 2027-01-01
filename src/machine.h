#ifndef MACHINE_H
#define MACHINE_H

#include <stdarg.h>

#include "host.h"

/* The Atari around the CPU, which both hosts have: the clock, the hardware's registers, the
   interrupts, the picture's lines, the keyboard controller and the disk. The CPU is theirs: the
   hybrid's is Musashi, and the release build's is a few registers. Besides the hosts, only tools
   and tests use this. */

#define ENTRY_POINT 0x004EB4u
#define IRQ_ENTRY 56 /* cycles from an interrupt to its handler's first instruction */

/* DiskIo isn't translated: the host does what it does. The PC is in it meanwhile. */
#define DISK_IO 0x00F518u
#define DISK_IO_END 0x00FA22u
#define WAIT_STEP 16 /* the clock's step while DiskIo waits */

#define LINE 512 /* cycles of the picture's */

/* What the hardware is doing. */
typedef struct {
    bool vbl, timer_b, keyboard; /* the interrupts that are due */
    int wait;                    /* the cycles that the hardware has added to an instruction */
    int charged;                 /* C's last charge */
    uint8_t received;            /* the keyboard controller's last byte */
    int64_t sent_at;             /* when the last byte to it is out */
    int64_t next_reply;          /* the joystick reply's next byte, on the port's own clock... */
    int reply_left;              /* ...and how many there are left */
    int64_t next_vbl;            /* on the port's own clock, too */
    int64_t line_end;            /* the next end of a line of the picture... */
    int line;                    /* ...and which one that is */
    uint32_t screen;             /* the frame's screen address */
    uint8_t timer_b_count;       /* lines to go */
} machine;
extern machine Machine;

/* A load that's going on. The original's part of it isn't run, so what DiskIo has on its stack and
   in the buffer meanwhile isn't there. */
typedef struct {
    bool on;
    uint32_t sp;       /* where the return address is */
    uint32_t to, size; /* the buffer that's read to */
    uint32_t from;     /* in disk */
    uint16_t head;     /* where the drive's head is afterwards */
    int64_t end;       /* when it's over, on the port's own clock */
    int64_t drive_on;  /* when the drive is selected for it */
} machine_load;
extern machine_load Load;

extern bool LookingAhead; /* nothing that happens now counts. Only the hybrid does that */
extern char Stop[200];    /* why host_run can't go on */

/* As the system ROM and the disk's loader leave it at the entry point, with the clock at 0. */
void machine_init(void);

/* One of the hardware's registers, counted from $FF8000. Adds to Machine.wait. */
uint8_t io_read(uint32_t a);
void io_write(uint32_t a, uint8_t v);

/* The ends of the picture's lines up to now, which Timer B counts. */
void count_lines(void);
/* The interrupts that the port's own clock has come up to now. */
void schedule(void);
/* Where it has the VBL of frame n. The first has been pending since before the entry point. */
int64_t own_vbl_cycle(long n);
void receive(uint8_t byte); /* from the keyboard controller */

/* The vector of the interrupt that comes next with this in SR, or 0. */
uint32_t interrupt_due(unsigned sr);
/* SR in its handler. */
unsigned interrupt_sr(uint32_t vector, unsigned sr);
/* It's at its handler's first instruction. With a VBL's, a frame starts, and host_run returns if
   it was for that one. */
void interrupt_taken(uint32_t vector);

/* DiskIo, at its first instruction: first is the first sector, count how many there are, and at
   where they go to or come from. flags is as the game passes it (game.h). */
void load_start(uint16_t first, uint16_t count, uint16_t flags, uint32_t at);
/* Has drive A selected from Load.drive_on on, and no drive before, or if DiskIo is over. */
void load_select_drive(bool over);
/* Its rts. It leaves in regs, which are D0-D7, A0-A6 and SR, what it gives back, and returns where
   the CPU goes on. */
uint32_t load_finish(uint32_t *regs);

/* For stop: the reason. */
void stop_reason(const char *format, va_list args);

#endif
