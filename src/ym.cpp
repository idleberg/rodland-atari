/* ymfm's YM2149 behind ym.h, and the little that the Atari has after it. */
#include "ym.h"

#include "ymfm_misc.h"

namespace
{
const int ChipCycles = 32; /* one of the chip's own samples: 8 of its cycles */
const int Average = YM_CYCLES / ChipCycles;
const int Size = 4096;

/* In siemens. A voice's pin is held up by Up and by what its volume lets through, at most Loudest,
   and down by Down. The Atari ties the three pins together and has a resistor to ground there,
   Load. The resistances are MAME's (src/devices/sound/ay8910.cpp), Load being its default, and
   ymfm's levels come from there too. */
const float Up = 1 / 630.0f, Down = 1 / 801.0f, Load = 1 / 1000.0f, Loudest = 1 / 251.0f;
const float LoudestLevel = 16382;

const float HighPass = 0.9995f; /* at 5 Hz: the Atari's output passes no steady level */

ymfm::ymfm_interface Host;
ymfm::ym2149 Chip(Host);
int64_t Now;         /* where the chip is, in CPU cycles */
float Sum;           /* of the chip's samples so far, for the next one of ours... */
int Summed;          /* ...and how many those are */
float Before, After; /* the last sample before and after the high-pass filter */
float Samples[Size];
int Count;

/* What a voice lets through at one of ymfm's levels. A level is the voltage of a pin by itself,
   from 0 to LoudestLevel. */
float voice(int32_t level)
{
    const float silent = Up / (Up + Down + Load),
                loudest = (Up + Loudest) / (Up + Down + Load + Loudest),
                volts = silent + (float)level / LoudestLevel * (loudest - silent);
    return (volts * (Up + Down + Load) - Up) / (1 - volts);
}

/* The voltage where the pins are tied together. */
float tied(float voices) { return (3 * Up + voices) / (3 * Up + 3 * Down + Load + voices); }

void put(float level)
{
    After = level - Before + HighPass * After;
    Before = level;
    if (Count < Size)
        Samples[Count++] = After;
}

void run_to(int64_t now)
{
    const float silent = tied(0), range = tied(3 * Loudest) - silent;
    for (; Now + ChipCycles <= now; Now += ChipCycles) {
        ymfm::ym2149::output_data s;
        Chip.generate(&s);
        Sum += (tied(voice(s.data[0]) + voice(s.data[1]) + voice(s.data[2])) - silent) / range;
        if (++Summed == Average) {
            put(Sum / Average);
            Sum = 0, Summed = 0;
        }
    }
}
} // namespace

void ym_reset(void)
{
    Chip.reset();
    Now = 0;
    Sum = Before = After = 0;
    Summed = Count = 0;
}

void ym_write(unsigned reg, uint8_t value, int64_t now)
{
    run_to(now);
    Chip.write_address((uint8_t)reg);
    Chip.write_data(value);
}

int ym_render(int64_t now, const float **out)
{
    run_to(now);
    int n = Count;
    Count = 0;
    *out = Samples;
    return n;
}
