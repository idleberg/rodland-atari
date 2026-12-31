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

/* --- The screens --- */

#define SCREEN_AT 0x0 /* a multiple of 256, as the hardware wants it */
#define SCREEN_QUEUE_END 0x4
#define SCREEN_BLOCK 0x8
#define SCREEN_SIZE 0xC
#define SCREEN_QUEUE 0x10 /* 6 bytes for a blit, and a word of 0 at the end */

/* $D7A8 */
void QueueInit(uint32_t list)
{
    if (ORIGINAL(0xD7A8, A0, list))
        return;
    charge(0xD7A8, 52);
    wr16(list + SCREEN_QUEUE, 0);
    wr32(list + SCREEN_QUEUE_END, list + SCREEN_QUEUE);
}

/* $C676 */
void ScreenInit(uint32_t list, uint32_t size)
{
    if (ORIGINAL(0xC676, A0, list, D0, size))
        return;
    charge(0xC676, 32);
    QueueInit(list);
    charge(0xC67C, 76);
    size += 0x100;
    wr32(list + SCREEN_SIZE, size);
    uint32_t block = AllocMemWait(size);
    charge(0xC68E, 80);
    wr32(list + SCREEN_BLOCK, block);
    wr32(list + SCREEN_AT, (block + 0xFF) & ~0xFFu);
}

/* $C648 */
void CopperInit(void)
{
    if (ORIGINAL(0xC648))
        return;
    charge(0xC648, 56);
    wr32(CopperListOther, CopperListA);
    ScreenInit(CopperListA, 0x7D00);
    charge(0xC658, 56);
    wr32(CopperList, CopperListB);
    ScreenInit(CopperListB, 0x7D00);
    charge(0xC668, 36);
    wr32(BlitSource, Screen);
    ScreenInit(Screen, 0x7E10);
}

/* Whether a list's queue is empty. The VBL's tasks empty it, and one that comes after the compare
   is too late for the branch. So each instruction has its own charge, from at. */
static bool queue_is_empty(uint32_t at, uint32_t list)
{
    charge(at, 8);
    charge(at + 4, 20);
    bool empty = rd32(list + SCREEN_QUEUE_END) == list + SCREEN_QUEUE;
    charge(at + 8, 8);
    return empty;
}

/* $C7FC: until both of the screens have all that's in their queues */
void BlitQueueWait(void)
{
    if (ORIGINAL(0xC7FC))
        return;
    while (!queue_is_empty(0xC7FC, CopperListA) || !queue_is_empty(0xC806, CopperListB)) {
        charge(0xC810, 20);
        Yield();
        charge(0xC814, 12);
    }
    charge(0xC816, 16);
}

/* $C704 */
void ScreenClear(void)
{
    if (ORIGINAL(0xC704))
        return;
    charge(0xC704, 36);
    wr8(ScreenCleared, 0xFF);
    BlitQueueWait();
    charge(0xC70C, 44);
    wr8(HudOn, 0);
    uint32_t at = rd32(Screen + SCREEN_AT);
    for (int i = 0; i < 2000; i++, at += 16) {
        charge(0xC71A, 60);
        for (uint32_t b = 0; b < 16; b += 4)
            wr32(at + b, 0);
    }
    charge(0xC726, 4 + 36);
    BlitQueueAdd(200 << 6 | 20, 0, 0); /* all of it */
    charge(0xC732, 12);
    BlitQueueWait();
}

/* --- Colours --- */

/* $C7B4: the lowest digit of colour, times (256 - by) / 256. It goes in from the left. */
static uint16_t ColorScaleNibble(uint16_t colour, uint16_t by, uint16_t out)
{
    uint16_t factor = (uint16_t)(0x100 - by);
    int ones = 0;
    for (uint16_t f = factor; f; f &= (uint16_t)(f - 1)) /* mulu takes 2 cycles for each */
        ones++;
    charge(0xC7B4, 96 + ((41 + 2 * ones) & ~3));
    out |= (uint16_t)((uint32_t)(colour & 15) * factor >> 8);
    return (uint16_t)(out >> 4 | out << 12);
}

/* $C7A6: 0 leaves colour as it is, and with $100 it's black */
static uint16_t ColorScaleBy(uint16_t colour, uint16_t by)
{
    uint16_t out = 0;
    charge(0xC7A6, 24);
    out = ColorScaleNibble(colour, by, out);
    charge(0xC7AA, 20);
    out = ColorScaleNibble(colour >> 4, by, out);
    charge(0xC7AC, 20);
    out = ColorScaleNibble(colour >> 8, by, out);
    charge(0xC7AE, 36);
    return (uint16_t)(out >> 4 | out << 12);
}

/* $C796 */
uint16_t ColorTint(uint16_t colour)
{
    if (ORIGINAL(0xC796, D0, colour))
        return (uint16_t)cpu_reg(D0);
    charge(0xC796, 36);
    colour = (uint16_t)~ColorScaleBy((uint16_t)~colour, rd16(FadeTint));
    charge(0xC79E, 20);
    return colour;
}

/* $C7A2 */
uint16_t ColorScale(uint16_t colour)
{
    if (ORIGINAL(0xC7A2, D0, colour))
        return (uint16_t)cpu_reg(D0);
    charge(0xC7A2, 12);
    return ColorScaleBy(colour, rd16(FadeDark));
}

/* $C6E8: an STE has the lowest bit of each digit in front of the others */
static uint16_t ColorToSte(uint16_t colour)
{
    charge(0xC6E8, 72);
    uint16_t low = colour & 0x111;
    return (uint16_t)((colour ^ low) >> 1 | low << 3);
}

/* $C6CA */
void PaletteSet(uint32_t palette)
{
    if (ORIGINAL(0xC6CA, A0, palette))
        return;
    charge(0xC6CA, 28);
    wr32(PaletteCurrent, palette);
    for (uint32_t i = 0; i < 32; i += 2) {
        charge(0xC6D4, 28);
        uint16_t colour = ColorTint(rd16(palette + i));
        charge(0xC6DA, 20);
        colour = ColorScale(colour);
        charge(0xC6DE, 20);
        colour = ColorToSte(colour);
        charge(0xC6E0, 20);
        wr16(PaletteNext + i, colour);
    }
    charge(0xC6E6, 4 + 16);
}

/* --- Text --- */

/* $D830 */
void TextInit(void)
{
    if (ORIGINAL(0xD830))
        return;
    charge(0xD830, 64);
    wr32(TextScreen, 0x1004);
    wr32(TextColours, HUD_COLOURS);
}

/* $D972 */
void TextToLists(void)
{
    if (ORIGINAL(0xD972))
        return;
    charge(0xD972, 100);
    wr32(PrintBack, rd32(Screen + SCREEN_AT));
    wr32(PrintPlanesB, rd32(CopperListB + SCREEN_AT));
    wr32(PrintPlanesA, rd32(CopperListA + SCREEN_AT));
}
