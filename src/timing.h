#ifndef TIMING_H
#define TIMING_H

/* 68000 cycles (ADR 0008): Musashi's, corrected for the instructions that it counts wrong. The
   Atari rounds each access to memory up to 4 cycles, and here that's each instruction. Never
   shipped. */

/* Initialises Musashi as a 68000 and corrects its cycle table. */
void timing_init(void);

/* Runs one instruction on Musashi and returns its cycles. */
int timing_step(void);

#endif
