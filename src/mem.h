#ifndef MEM_H
#define MEM_H

#include <stdint.h>

/* The Atari's memory, each byte at its original address (ADR 0003). */
#define RAM_SIZE 0x80000u
extern uint8_t ram[RAM_SIZE];

/* The CPU has 24 address lines. Past the end of memory there's nothing: a write there does
   nothing, which the game relies on, and a read gives 0. The hardware's registers are up there
   too, but C doesn't reach them this way (ADR 0004). */
static inline uint8_t rd8(uint32_t a)
{
    a &= 0xFFFFFF;
    return a < RAM_SIZE ? ram[a] : 0;
}

static inline void wr8(uint32_t a, uint8_t v)
{
    a &= 0xFFFFFF;
    if (a < RAM_SIZE)
        ram[a] = v;
}

/* Words and longs are big-endian. */
static inline uint16_t rd16(uint32_t a) { return (uint16_t)(rd8(a) << 8 | rd8(a + 1)); }

static inline void wr16(uint32_t a, uint16_t v)
{
    wr8(a, (uint8_t)(v >> 8));
    wr8(a + 1, (uint8_t)v);
}

static inline uint32_t rd32(uint32_t a) { return (uint32_t)rd16(a) << 16 | rd16(a + 2); }

static inline void wr32(uint32_t a, uint32_t v)
{
    wr16(a, (uint16_t)(v >> 16));
    wr16(a + 2, (uint16_t)v);
}

#endif
