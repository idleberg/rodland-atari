/* Drawing. The Amiga version leaves the sprites to its blitter, so this is from the original and
   not from the Amiga port. */
#include "game.h"

#define SCREEN_BYTES 160 /* a line. 16 pixels are 8 bytes, a word for each plane */

/* A sprite of two words' width falls on three on the screen. This is what of them is drawn, for
   each place of the sprite, and where the original does it. */
typedef struct {
    uint32_t setup, row, end;
    int cycles; /* of the setup */
    int first, last;
} strip;

static uint32_t rol32(uint32_t v, int n) { return v << n | v >> (32 - n); }

/* Whether x is at the right edge or past it, or so many pixels before. The HUD is on the right. */
static bool at_right(uint32_t at, int16_t x, int16_t before)
{
    bool hud = rd8(HudOn) != 0;
    charge(at, 24);
    if (hud)
        charge(at + 12, 8);
    else
        charge(at + 6, -4 + 20);
    charge(at + 16, 12);
    return x >= (hud ? 256 : 320) - before;
}

uint32_t LeftA3, LeftA4;

/* $D08C */
void SpriteDraw32(int16_t x, int16_t spare, uint16_t rows, uint32_t list, uint32_t mask,
                  uint32_t data, uint32_t at)
{
    static const strip all = {0xD254, 0xD27A, 0xD350, 148, 0, 2},
                       not_last = {0xD198, 0xD1BE, 0xD24A, 148, 0, 1},
                       only_first = {0xD118, 0xD13E, 0xD190, 148, 0, 0},
                       not_first = {0xD35A, 0xD382, 0xD418, 156, 1, 2},
                       only_last = {0xD422, 0xD44C, 0xD49E, 164, 2, 2};
    const strip *s;
    int16_t left = (int16_t)rd16(SpriteLeft);
    charge(0xD08C, 36);
    if (x < (int16_t)(left - 32) || at_right(0xD09A, x, 0)) {
        charge(0xCD06, 16);
        LeftA3 = data, LeftA4 = at;
        return;
    }

    charge(0xD0AE, 120);
    int shift = (~x & 15) + 1;
    uint16_t edge = rd16(0xD7B4 + 2 * (uint32_t)(x & 15));
    wr16(SpriteMaskFirst, edge);
    wr16(SpriteMaskLast, (uint16_t)~edge);
    if (x < (int16_t)(left - 16)) {
        s = &only_last;
    } else {
        charge(0xD0DE, 24);
        if (x < left) {
            s = &not_first;
        } else if (at_right(0xD0E6, x, 16)) {
            s = &only_first;
        } else if (at_right(0xD0FA, x, 32)) {
            s = &not_last;
        } else {
            charge(0xD10E, 16);
            s = (x & 15) <= spare ? &not_last : &all;
            if (s == &all)
                charge(0xD114, 12);
        }
    }

    /* what's drawn goes on the list, for the background to be put back there */
    int words = s->last - s->first + 1;
    uint32_t skip = SCREEN_BYTES - 8 * (uint32_t)words, entry = rd32(list + 4);
    charge(s->setup, s->cycles);
    at += 8 * (uint32_t)s->first;
    wr16(entry, (uint16_t)(rows << 6 | words));
    wr16(entry + 2, (uint16_t)skip);
    wr16(entry + 4, (uint16_t)at);
    wr16(entry + 6, 0);
    wr32(list + 4, entry + 6);
    at += rd32(list);

    for (int16_t left_over = (int16_t)rows;;) {
        charge(s->end, 24);
        if (--left_over < 0)
            break;
        uint32_t block = s->row, planes[4];
        charge(block, 96 + 5 * ((2 * shift + 3) & ~3)); /* five rol.l by shift */
        for (uint32_t i = 0; i < 4; i++, data += 4)
            planes[i] = rol32(rd32(data), shift);
        uint32_t drawn = rol32(rd32(mask), shift);
        mask += 4;
        block += 16;
        for (int word = s->first; word <= s->last; word++) {
            bool middle = word == 1, swaps = word > 0 && s->last > s->first;
            charge(block, 128 + 48 * !middle + 20 * swaps + 8 * (word == s->last));
            block += 48 + 16u * !middle + 10u * swaps;
            uint16_t m = (uint16_t)(middle ? drawn >> 16 : drawn);
            if (!middle)
                m &= rd16(word ? SpriteMaskLast : SpriteMaskFirst);
            for (uint32_t i = 0; i < 4; i++, at += 2) {
                uint16_t v = (uint16_t)(middle ? planes[i] >> 16 : planes[i]), was = rd16(at);
                wr16(at, (uint16_t)(was ^ ((was ^ v) & m)));
            }
        }
        at += skip;
    }
    charge(s->end + (words == 1 ? 4 : 6), words == 1 ? -4 + 24 : 24);
    LeftA3 = data, LeftA4 = at;
}
