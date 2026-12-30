#ifndef TIMING_H
#define TIMING_H

/* 68000 cycles (ADR 0008): Musashi's, corrected for the instructions that it counts wrong, and
   rounded up as the Atari does. The waits for its hardware are in hybrid.c. Never shipped. */

#include <stdbool.h>

/* The last instruction left 2 cycles over (timing.c). */
extern bool TimingLeftOver;

/* Initialises Musashi as a 68000 and corrects its cycle table. */
void timing_init(void);

/* Runs one instruction on Musashi and returns its cycles. */
int timing_step(void);

#endif
