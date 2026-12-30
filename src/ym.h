#ifndef YM_H
#define YM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The Atari's sound chip, a YM2149 (ymfm), as it comes out of the Atari: one channel. It runs at a
   quarter of the CPU's clock, and every now is in the CPU's cycles since the reset. Calls come in
   order. */
#define YM_CYCLES 128 /* one of ym_render's samples */

void ym_reset(void);
/* Writes one of the chip's registers. */
void ym_write(unsigned reg, uint8_t value, int64_t now);
/* The samples from the last call up to now, each from -1 to 1. Returns how many. They're there
   until the next call of any of these. If there are more than 3 frames' worth, the rest is lost. */
int ym_render(int64_t now, const float **out);

#ifdef __cplusplus
}
#endif

#endif
