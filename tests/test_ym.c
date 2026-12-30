/* The sound chip (ym.h), by its datasheet: a tone's frequency is the chip's clock, 2 MHz, divided
   by 16 times its period. */
#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>
#include <math.h>
#include <stdint.h>

#include "ym.h"

#define SECOND 8021247 /* of the CPU's cycles */
#define MIXER 7
#define TONES_ONLY 0xF8
#define VOLUME 8 /* voice A's, then B's and C's */

static const float *Out;

/* The loudest that n samples get, on either side of 0. */
static float peak(const float *s, int n)
{
    float most = 0;
    for (int i = 0; i < n; i++)
        most = fmaxf(most, fabsf(s[i]));
    return most;
}

static void test_a_tone_has_its_frequency(void)
{
    ym_reset();
    ym_write(MIXER, TONES_ONLY, 0);
    ym_write(0, 0x1C, 0); /* $11C: 440 Hz */
    ym_write(1, 0x01, 0);
    ym_write(VOLUME, 15, 0);
    int rises = 0, count = 0;
    float before = 0;
    for (int64_t now = SECOND / 50; now <= SECOND; now += SECOND / 50) {
        int n = ym_render(now, &Out);
        for (int i = 0; i < n; before = Out[i++])
            rises += before < 0 && Out[i] >= 0;
        count += n;
    }
    assert(count == SECOND / YM_CYCLES);
    assert(rises >= 438 && rises <= 443);
}

/* The music's notes and its volumes come from writes in the middle of a frame. */
static void test_a_write_is_heard_from_its_own_time_on(void)
{
    ym_reset();
    ym_write(MIXER, TONES_ONLY, 0);
    ym_write(0, 10, 0);
    ym_write(VOLUME, 15, 100 * YM_CYCLES);
    ym_write(VOLUME, 0, 200 * YM_CYCLES);
    assert(ym_render(300 * YM_CYCLES, &Out) == 300);
    assert(peak(Out, 100) < 0.001f && peak(Out + 100, 10) > 0.05f);
    float settled = Out[210];
    for (int i = 200; i < 300; i++)
        assert(fabsf(Out[i] - settled) < 0.02f);
}

/* The Atari ties the three voices' outputs together, so each adds less than the one before. */
static void test_three_voices_are_less_than_three_times_as_loud(void)
{
    float loud[4];
    for (int voices = 1; voices <= 3; voices++) {
        ym_reset();
        ym_write(MIXER, TONES_ONLY, 0);
        for (unsigned v = 0; v < (unsigned)voices; v++) {
            ym_write(2 * v, 100, 0);
            ym_write(VOLUME + v, 15, 0);
        }
        loud[voices] = peak(Out, ym_render(2 * 160256, &Out));
        assert(loud[voices] <= 1);
    }
    assert(loud[2] > 1.4f * loud[1] && loud[2] < 1.7f * loud[1]);
    assert(loud[3] > 1.7f * loud[1] && loud[3] < 2.1f * loud[1]);
}

/* A voice that's just held at a volume makes no sound: the Atari's output passes no steady level.
 */
static void test_a_steady_level_fades_out(void)
{
    ym_reset();
    ym_write(MIXER, 0xFF, 0); /* neither tone nor noise, so the output is its volume */
    ym_write(VOLUME, 15, 0);
    int n = 0;
    for (int frame = 1; frame <= 50; frame++)
        n = ym_render((int64_t)frame * 160256, &Out);
    assert(peak(Out, n) < 0.01f);
}

int main(void)
{
    test_a_tone_has_its_frequency();
    test_a_write_is_heard_from_its_own_time_on();
    test_three_voices_are_less_than_three_times_as_loud();
    test_a_steady_level_fades_out();
    return 0;
}
