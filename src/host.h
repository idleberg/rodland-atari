#ifndef HOST_H
#define HOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hw.h"
#include "video.h"

/* What the translated game runs on in place of the Atari. There are two, and a program has one of
   them: the hybrid (hybrid.h), which runs untranslated code on Musashi, and the release build's
   (release.c), which is all C. What the game itself calls in its host is in game.h. Everything is
   timed on one clock, in CPU cycles since the entry point (ADR 0008). */

#define CPU_HZ 8021247 /* an STE's, for 50 Hz */

/* The start of frame n, which is the first of 313 lines, as Hatari counts them. Frame 1 has begun
   before the entry point, and at 60 Hz, so it isn't a whole one (bootstrap ticket 04). */
#define FRAME_CYCLES 160256
static inline int64_t frame_start(long n)
{
    return n < 2 ? -13028 : 121524 + (int64_t)(n - 2) * FRAME_CYCLES;
}

extern long Frame; /* the last one whose VBL handler has started, from 1 */
extern int64_t Clock;
extern void (*VblHook)(void); /* called when a frame's VBL handler is about to start, or NULL */
/* Called when a load starts, for the cycle at which it's over. NULL: at the port's own rate. */
extern int64_t (*LoadEndHook)(void);
/* Called when the game writes one of the sound chip's registers, at Clock, or NULL. */
extern void (*PsgHook)(unsigned reg, uint8_t value);
extern uint8_t Joystick[2]; /* the bytes for port 0 and port 1, on the port's own clock */
extern uint8_t Key;         /* and one from the keyboard, which is 0 again once it's in */

#define IO_START 0xFF8000u
#define IO_SIZE 0x8000u
extern uint8_t Io[IO_SIZE]; /* the hardware's registers (hw.h), as last written */
extern uint8_t Psg[16];     /* the sound chip's own */
/* What the frame that has just ended showed, at the start of each VBL handler. Frame 1 isn't a
   whole one and shows nothing. */
extern video_line Picture[SCREEN_H];

/* At the entry point, with the entry image that's in ram (disk.h). */
void host_init(void);

/* Runs up to the start of frame last. False if the game has gone where there's no code or asked
   for something that isn't there, with the reason in err. */
bool host_run(long last, char *err, size_t errlen);

#endif
