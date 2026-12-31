/* Drawing. The Amiga version leaves the sprites to its blitter, so this is from the original and
   not from the Amiga port. */
#include <string.h>

#include "game.h"

/* A sprite falls on one more word on the screen than it's wide. This is what of them is drawn, for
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

/* Puts what's drawn on the list, for the background to be put back there. */
static void queue_blit(uint32_t list, uint16_t rows, int words, uint32_t at)
{
    uint32_t entry = rd32(list + SCREEN_QUEUE_END);
    wr16(entry, (uint16_t)(rows << 6 | words));
    wr16(entry + 2, (uint16_t)(SCREEN_BYTES - 8 * words));
    wr16(entry + 4, (uint16_t)at);
    wr16(entry + 6, 0);
    wr32(list + SCREEN_QUEUE_END, entry + 6);
}

/* Queues a strip, and returns where that is in the picture. */
static uint32_t strip_start(const strip *s, uint16_t rows, uint32_t list, uint32_t at)
{
    charge(s->setup, s->cycles);
    at += 8 * (uint32_t)s->first;
    queue_blit(list, rows, s->last - s->first + 1, at);
    return at + rd32(list + SCREEN_AT);
}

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
    if (ORIGINAL(0xD08C, D0, (uint16_t)x, D4, (uint16_t)spare, D7, rows, A1, list, A2, mask, A3,
                 data, A4, at))
        return;
    int16_t left = (int16_t)rd16(SpriteLeft);
    charge(0xD08C, 36);
    if (x < (int16_t)(left - 32) || at_right(0xD09A, x, 0)) {
        charge(0xCD06, 16);
        cpu_set_a3(data), cpu_set_a4(at);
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

    int words = s->last - s->first + 1;
    uint32_t skip = SCREEN_BYTES - 8 * (uint32_t)words;
    at = strip_start(s, rows, list, at);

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
    cpu_set_a3(data), cpu_set_a4(at);
}

/* $D4A6: SpriteDraw32 for one word. Its mask needs no edges, because what's shifted in is 0. */
void SpriteDraw16(int16_t x, int16_t spare, uint16_t rows, uint32_t list, uint32_t mask,
                  uint32_t data, uint32_t at)
{
    static const strip unshifted = {0xD67E, 0xD6A0, 0xD6D0, 140, 0, 0},
                       only_first = {0xD4F0, 0xD512, 0xD55A, 140, 0, 0},
                       both = {0xD560, 0xD582, 0xD5FC, 140, 0, 1},
                       only_last = {0xD602, 0xD626, 0xD678, 148, 1, 1};
    const strip *s;
    if (ORIGINAL(0xD4A6, D0, (uint16_t)x, D4, (uint16_t)spare, D7, rows, A1, list, A2, mask, A3,
                 data, A4, at))
        return;
    charge(0xD4A6, 20);
    if (x < -16 || at_right(0xD4AE, x, 0)) {
        charge(0xCD06, 16);
        cpu_set_a3(data), cpu_set_a4(at);
        return;
    }
    int shift = x & 15;
    charge(0xD4C2, 24);
    if (x < 0) {
        s = &only_last;
    } else if (at_right(0xD4CC, x, 16)) {
        s = &only_first;
    } else {
        charge(0xD4E0, 16);
        s = &unshifted;
        if (shift) {
            charge(0xD4E6, 16);
            s = shift <= spare ? &only_first : &both;
            if (s == &both)
                charge(0xD4EC, 12);
        }
    }

    uint32_t skip = SCREEN_BYTES - 8 * (uint32_t)(s->last - s->first + 1);
    at = strip_start(s, rows, list, at);
    for (; rows; rows--, at += skip) {
        charge(s->end, 12);
        uint32_t block = s->row, planes[4];
        if (s == &unshifted) {
            charge(block, 36);
            block += 6;
        } else {
            charge(block, 60 + 5 * ((2 * shift + 11) & ~3)); /* five ror.l by shift */
            block += 30;
        }
        for (uint32_t i = 0; i < 4; i++, data += 2)
            planes[i] = (uint32_t)rd16(data) << 16 >> shift;
        uint32_t drawn = (uint32_t)rd16(mask) << 16 >> shift;
        mask += 2;
        for (int word = s->first; word <= s->last; word++) {
            int down = word ? 0 : 16;
            charge(block, 112 + 20 * word + 8 * (word == s->last));
            block += 40;
            for (uint32_t i = 0; i < 4; i++, at += 2) {
                uint16_t v = (uint16_t)(planes[i] >> down), was = rd16(at);
                wr16(at, (uint16_t)(was ^ ((was ^ v) & (uint16_t)(drawn >> down))));
            }
        }
    }
    charge(s->end, 12);
    charge(s->end + 4, 4 + 16);
    cpu_set_a3(data), cpu_set_a4(at);
}

/* $CE98: a sprite of three words or more. The original has one loop for all of them, which draws
   word by word, and also the two at the edges that aren't seen: their masks are 0. What's further
   out is left out of the loop. Left of -16, the last word's mask stays as the last sprite had it.
 */
void SpriteDrawWide(int16_t x, uint16_t words, int16_t spare, uint16_t rows, uint32_t list,
                    uint32_t mask, uint32_t data, uint32_t at)
{
    if (ORIGINAL(0xCE98, D0, (uint16_t)x, D3, words, D4, (uint16_t)spare, D7, rows, A1, list, A2,
                 mask, A3, data, A4, at))
        return;
    int shift = x & 15, spill = shift > spare; /* it falls on one more word */
    int width = (int16_t)words, skipped = 0;
    charge(0xCE98, 40);
    if (spill)
        charge(0xCEA4, -4 + 16);
    wr16(SpriteSpill, (uint16_t)spill);
    charge(0xCEA8, 40);
    if (x >= 0)
        charge(0xCEB4, -4 + 20);
    wr16(SpriteMaskFirst, x < 0 ? 0 : 0xFFFF);
    wr16(SpriteUnseen, x < 0);
    wr16(SpriteUnseenLeft, x < 0 ? 8 : 0);
    charge(0xCEBA, 56);
    if (x < -16) {
        charge(0xCECA, -4 + 80);
        skipped = -((x + 16) >> 4);
        mask += 2 * (uint32_t)skipped, data += 8 * (uint32_t)skipped;
        at += 8 * (uint32_t)skipped;
    } else {
        charge(0xCEE2, 60);
        wr16(SpriteMaskLast, 0xFFFF);
        bool hud = rd8(HudOn) != 0;
        charge(hud ? 0xCEF8 : 0xCEF2, hud ? 8 : -4 + 20);
        charge(0xCEFC, 16);
        int past = (x >> 4) + width - (hud ? 16 : 20);
        if (past >= 0) {
            charge(0xCF00, -4 + 56);
            wr16(SpriteMaskLast, 0);
            skipped = past;
            wr16(SpriteUnseen, (uint16_t)(rd16(SpriteUnseen) + spill));
        }
    }
    width -= skipped;
    charge(0xCF12, 16);
    if (width <= 0) {
        charge(0xD08A, 16);
        cpu_set_a3(data), cpu_set_a4(at);
        return;
    }

    charge(0xCF18, 236);
    int drawn = width + spill;
    uint32_t skip = SCREEN_BYTES - 8 * (uint32_t)drawn;
    queue_blit(list, rows, drawn - rd16(SpriteUnseen), at + rd16(SpriteUnseenLeft));
    at += rd32(list + SCREEN_AT);
    int shifts = 5 * ((2 * shift + 3) & ~3); /* five ror.l */
    for (int16_t left = (int16_t)rows;;) {
        uint16_t last[5] = {0}; /* the last word of the four planes and of the mask */
        charge(0xD082, 24);
        if (--left < 0)
            break;
        for (int word = 0; word < drawn; word++) {
            bool more = word < width;
            uint16_t now[5];
            if (more)
                charge(word ? 0xCFD0 : 0xCF5C, (word ? 272 : 320) + shifts);
            else
                charge(0xD040, -4 + 144);
            for (uint32_t i = 0; i < 5; i++) {
                uint16_t next = more ? rd16(i < 4 ? data + 2 * i : mask) : 0;
                now[i] = (uint16_t)(((uint32_t)last[i] << 16 | next) >> shift);
                last[i] = next;
            }
            if (!word)
                now[4] &= rd16(SpriteMaskFirst);
            if (!more)
                now[4] &= rd16(SpriteMaskLast);
            for (uint32_t i = 0; i < 4; i++, at += 2) {
                uint16_t was = rd16(at);
                wr16(at, (uint16_t)(was ^ ((was ^ now[i]) & now[4])));
            }
            if (more) {
                mask += 2, data += 8;
                charge(0xD034, 24);
                if (word == width - 1)
                    charge(0xD038, -4 + 32);
            }
        }
        charge(0xD076, 36);
        mask += 2 * (uint32_t)skipped, data += 8 * (uint32_t)skipped;
        at += skip;
    }
    charge(0xD088, 8);
    charge(0xD08A, 16);
    cpu_set_a3(data), cpu_set_a4(at);
}

/* $CC90 */
void SpriteDraw(uint32_t frame, int16_t x, int16_t y, int16_t bottom, uint32_t list)
{
    if (ORIGINAL(0xCC90, A0, frame, D0, (uint16_t)x, D1, (uint16_t)y, D2, 0, D3, (uint16_t)bottom,
                 D4, 0, A1, list))
        return;
    charge(0xCC90, 60);
    x = (int16_t)(x - rd16(frame + F_X));
    y = (int16_t)(y - rd16(frame + F_Y) - 16);
    wr16(SpriteLeft, 0); /* the original has a left and a top, but they're always 0 */
    int16_t above = (int16_t)-y;
    if (above < 0) {
        charge(0xCCA4, -4 + 4);
        above = 0;
    }
    charge(0xCCA6, 32);
    int16_t rows = (int16_t)(bottom - y), height = (int16_t)rd16(frame + F_HEIGHT);
    if (rows > height) {
        charge(0xCCB0, -4 + 4);
        rows = height;
    }
    charge(0xCCB2, 20);
    if (rows <= above) {
        charge(0xCD06, 16);
        return;
    }
    charge(0xCCBA, 68);
    uint32_t mask = rd32(frame + F_MASK), data = frame + F_DATA;
    uint16_t words = rd16(frame + F_WORDS);
    for (int16_t left = above;; left--) {
        charge(0xCCD6, 12);
        if (!left)
            break;
        charge(0xCCD2, 16);
        mask += 2u * words, data += 8u * words;
    }
    charge(0xCCDA, 4 + 88);
    uint32_t at =
        (uint32_t)((int16_t)rd16(LINE_OFFSETS + 2 * (uint32_t)(y + above)) + (x & ~15) / 2);
    int16_t spare = (int16_t)rd16(frame + F_SPARE);
    uint16_t drawn = (uint16_t)(rows - above);
    if (words == 1) {
        SpriteDraw16(x, spare, drawn, list, mask, data, at);
        return;
    }
    charge(0xCCF8, 16);
    if (words == 2) {
        SpriteDraw32(x, spare, drawn, list, mask, data, at);
        return;
    }
    charge(0xCCFE, 24);
    SpriteDrawWide(x, words, spare, drawn, list, mask, data, at);
}

/* --- The screens --- */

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

/* $C6A2 */
void BossScreenAlloc(void)
{
    charge(0xC6A2, 48);
    wr32(BlitSource2, BossScreen);
    ScreenInit(BossScreen, 0x7D00);
}

/* $C6B2 */
void BossScreenFree(void)
{
    charge(0xC6B2, 76);
    wr32(BlitSource2, Screen);
    FreeMem(rd32(BossScreen + SCREEN_BLOCK), rd32(BossScreen + SCREEN_SIZE));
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

/* $C7EA */
static void BlitQueuePut(uint32_t list, uint16_t size, uint16_t skip, uint16_t at)
{
    uint32_t entry = rd32(list + SCREEN_QUEUE_END);
    charge(0xC7EA, 92);
    wr16(entry, size);
    wr16(entry + 2, skip);
    wr16(entry + 4, at);
    wr16(entry + 6, 0);
    wr32(list + SCREEN_QUEUE_END, entry + 6);
}

/* $C7CA: size has the rows, and in its lower 6 bits the words. skip is what's left of a line. */
void BlitQueueAdd(uint16_t size, uint16_t skip, uint16_t at)
{
    if (ORIGINAL(0xC7CA, D7, size, D6, skip, D0, at))
        return;
    charge(0xC7CA, 60);
    IntsOff();
    BlitQueuePut(CopperListA, size, skip, at);
    charge(0xC7D8, 28);
    BlitQueuePut(CopperListB, size, skip, at);
    IntsOn(0xC7DE);
    charge(0xC7E8, 16);
}

/* $CBEC: all of the picture, once the queues are empty */
void QueueClearBoth(void)
{
    if (ORIGINAL(0xCBEC))
        return;
    charge(0xCBEC, 20);
    BlitQueueWait();
    charge(0xCBF0, 28);
    BlitQueueAdd(200 << 6 | 20, 0, 0);
}

static void copy_word(uint32_t *from, uint32_t *to) /* of each of the four planes */
{
    wr32(*to, rd32(*from));
    wr32(*to + 4, rd32(*from + 4));
    *from += 8, *to += 8;
}

/* $D752: one that's up to 3 words wide gets a row more than size asks for, and doesn't look at
   skip. */
void BlockCopy(uint32_t from, uint32_t to, uint16_t size, uint16_t skip)
{
    static const uint32_t narrow[] = {0, 0xD710, 0xD722, 0xD738};
    uint32_t words = size & 31, rest = (uint32_t)(int16_t)skip;
    int rows = size >> 6;
    if (ORIGINAL(0xD752, A3, from, A4, to, D7, size, D6, skip))
        return;
    charge(0xD752, 20);
    if (words > 0)
        charge(0xD758, -4 + 40);
    if (words > 1)
        charge(0xD760, -4 + 16);
    if (words > 2)
        charge(0xD764, -4 + 16);
    if (words > 0 && words < 4) {
        uint32_t at = narrow[words];
        charge(at, 8);
        rest = SCREEN_BYTES - 8 * words;
        for (; rows >= 0; rows--) {
            charge(at + 4, (rows ? 28 : 32) + 40 * (int)words);
            for (uint32_t w = 0; w < words; w++)
                copy_word(&from, &to);
            from += rest, to += rest;
        }
        charge(at + 12 + 4 * words, 16);
    } else {
        if (words) {
            charge(0xD768, -4 + 12);
            charge(0xD77A, rows ? 12 : 16);
            for (; rows; rows--) {
                charge(0xD76A, 16);
                charge(0xD772, 12);
                for (uint32_t left = words; left; left--) {
                    charge(0xD76E, 40 + (left > 1 ? 12 : 16));
                    copy_word(&from, &to);
                }
                charge(0xD776, 16 + (rows > 1 ? 12 : 16));
                from += rest, to += rest;
            }
        }
        charge(0xD77E, 16);
    }
    cpu_set_a3(from), cpu_set_a4(to);
}

/* $D780: does the blits in list's queue, from another screen, and empties it */
void BlitQueueRun(uint32_t source, uint32_t list)
{
    if (ORIGINAL(0xD780, A0, source, A1, list))
        return;
    charge(0xD780, 56);
    uint32_t from = rd32(source + SCREEN_AT), to = rd32(list + SCREEN_AT);
    for (uint32_t entry = list + SCREEN_QUEUE;; entry += 6) {
        charge(0xD7A2, 20);
        uint16_t size = rd16(entry);
        if (!size)
            break;
        charge(0xD78C, 92);
        uint32_t at = (uint32_t)(int16_t)rd16(entry + 4);
        BlockCopy(from + at, to + at, size, rd16(entry + 2));
        charge(0xD79E, 28);
    }
    charge(0xD7A6, -4 + 12);
    QueueInit(list);
}

/* $C70E: v in all of Screen, and then in the pictures that are shown */
static void screen_fill(uint32_t v)
{
    charge(0xC70E, 40);
    wr8(HudOn, 0);
    uint32_t at = rd32(Screen + SCREEN_AT);
    for (int i = 0; i < 2000; i++, at += 16) {
        charge(0xC71A, 60);
        for (uint32_t b = 0; b < 16; b += 4)
            wr32(at + b, v);
    }
    charge(0xC726, 4 + 36);
    BlitQueueAdd(200 << 6 | 20, 0, 0); /* all of it */
    charge(0xC732, 12);
    BlitQueueWait();
}

/* $C704 */
void ScreenClear(void)
{
    if (ORIGINAL(0xC704))
        return;
    charge(0xC704, 36);
    wr8(ScreenCleared, 0xFF);
    BlitQueueWait();
    charge(0xC70C, 4);
    screen_fill(0);
}

/* $C6FC: in the last colour */
void ScreenFill(void)
{
    if (ORIGINAL(0xC6FC))
        return;
    charge(0xC6FC, 20);
    BlitQueueWait();
    charge(0xC700, 16);
    screen_fill(0xFFFFFFFF);
}

/* $C5BA: words of each of the four planes, which are plane bytes apart, to so many rows of a
   screen. skip is what's left of a line there. */
void PlanesCopy(uint16_t words, uint16_t rows, uint16_t plane, uint16_t skip, uint32_t from,
                uint32_t to)
{
    uint32_t next = (uint32_t)(int16_t)plane, screen = to;
    if (ORIGINAL(0xC5BA, D1, words, D2, rows, D3, plane, D6, skip, A0, from, A4, to))
        return;
    charge(0xC5BA, 100);
    for (; rows; rows--) {
        charge(0xC5DE, 12);
        charge(0xC5CC, 16);
        charge(0xC5D8, words ? 12 : 16);
        for (uint32_t left = words; left; left--, from += 2, to += 8) {
            charge(0xC5D0, 48 + (left > 1 ? 12 : 16));
            for (uint32_t i = 0; i < 4; i++)
                wr16(to + 2 * i, rd16(from + i * next));
        }
        charge(0xC5DC, 8);
        to += (uint32_t)(int16_t)skip;
    }
    charge(0xC5DE, 16);
    charge(0xC5E2, 60);
    cpu_set_a3(from + 3 * next), cpu_set_a4(screen);
}

/* $D6D6: the first 256 pixels of each line, which is all but the HUD. The original has some of them
   in A5 meanwhile, and a VBL is found by that. */
void LinesCopy(uint32_t from, uint32_t to, uint16_t rows)
{
    uint32_t task = CurrentTask;
    if (ORIGINAL(0xD6D6, A3, from, A4, to, D7, rows))
        return;
    charge(0xD6D6, 76);
    for (int16_t left = (int16_t)rows;; from += SCREEN_BYTES, to += SCREEN_BYTES) {
        charge(0xD704, 24);
        if (--left < 0)
            break;
        charge(0xD6E2, 108);
        cpu_set_task(rd32(from + 40));
        charge(0xD6E6, 212);
        memmove(ram + to, ram + from, 48);
        cpu_set_task(rd32(from + 88));
        charge(0xD6EE, 284);
        memmove(ram + to + 48, ram + from + 48, 80);
    }
    charge(0xD708, -4 + 60);
    cpu_set_task(task);
    charge(0xD70E, 16);
}

/* $CBA2: moves the picture that's shown down by some rows, into the one that's drawn. The rows at
   from go above it. */
void ScrollDownFrom(uint16_t rows, uint32_t from)
{
    if (ORIGINAL(0xCBA2, D0, rows, A0, from))
        return;
    charge(0xCBA2, 56);
    LinesCopy(from, rd32(rd32(CopperListOther) + SCREEN_AT), rows);
    charge(0xCBB0, 120);
    uint32_t shown = rd32(rd32(CopperList) + SCREEN_AT),
             to = rd32(rd32(CopperListOther) + SCREEN_AT) +
                  (uint32_t)(int16_t)rd16(LINE_OFFSETS + 2u * rows);
    cpu_set_a3(shown), cpu_set_a4(to);
    LinesCopy(shown, to, (uint16_t)(200 - rows));
}

/* $CBD4: all but the HUD, for the picture that's drawn */
void PlayAreaRestore(void)
{
    if (ORIGINAL(0xCBD4))
        return;
    charge(0xCBD4, 20);
    BlitQueueWait();
    charge(0xCBD8, 76);
    uint32_t from = rd32(rd32(BlitSource) + SCREEN_AT),
             to = rd32(rd32(CopperListOther) + SCREEN_AT);
    cpu_set_a3(from), cpu_set_a4(to);
    LinesCopy(from, to, 200);
}

/* $CB7E: so many frames, each with some more rows of the picture that ends at from. It returns
   where the next ones end. */
static uint32_t ScrollRun(uint16_t rows, int frames, uint32_t from)
{
    charge(0xCB7E, 44);
    for (;;) {
        charge(0xCB9C, frames ? 12 : 16);
        if (!frames--)
            break;
        charge(0xCB8C, 68);
        from -= (uint32_t)(int16_t)rd16(LINE_OFFSETS + 2u * rows);
        ScrollDownFrom(rows, from);
        charge(0xCB94, 20);
        WaitFrame();
        charge(0xCB98, 44);
    }
    charge(0xCBA0, 16);
    return from;
}

/* $CB56: Screen's picture comes in from above, and is slower near the end. */
void TaskScrollIn(void)
{
    charge(0xCB56, 60);
    uint32_t from = ScrollRun(4, 47, rd32(Screen) + 200 * SCREEN_BYTES);
    charge(0xCB66, 28);
    from = ScrollRun(2, 4, from);
    charge(0xCB6C, 28);
    ScrollRun(1, 4, from);
    charge(0xCB72, 20);
    PlayAreaRestore();
    charge(0xCB76, 28);
    wr8(SlideDone, 0xFF);
    TaskExit();
}

/* $CB30: waits until the new level has come in. The HUD isn't drawn meanwhile. */
void LevelSlideIn(void)
{
    charge(0xCB30, 56);
    wr8(SlideDone, 0);
    SpawnTaskVbl(0, 0x116, 0xCB56); /* TaskScrollIn */
    charge(0xCB42, 16);
    wr8(HudOn, 0);
    do {
        charge(0xCB46, 20);
        WaitFrame();
        charge(0xCB4A, 24);
    } while (!rd8(SlideDone));
    charge(0xCB50, -4 + 16);
    wr8(HudOn, 0xFF);
    charge(0xCB54, 16);
}

#define ABOVE 0xA00 /* 16 lines */

/* $C5E8 */
void PictureBlit(uint16_t at, uint16_t width, uint16_t rows, uint16_t plane, uint32_t from,
                 bool text)
{
    if (ORIGINAL(0xC5E8, D0, at, D1, width, D2, rows, A2, plane, A3, from, A0, text ? 0xE5BC : 0))
        return;
    charge(0xC5E8, 76);
    cpu_set_a3(from);
    BlitQueueWait();
    charge(0xC5F0, 164);
    uint16_t words = width >> 4, skip = (uint16_t)(SCREEN_BYTES - (width >> 1));
    at -= ABOVE;
    if (at & 0x8000) {
        charge(0xC612, -4 + 60);
        at += ABOVE;
        from += 16 * (uint32_t)(width >> 3);
    }
    charge(0xC61C, 28);
    PlanesCopy(words, rows, plane, skip, from, rd32(Screen + SCREEN_AT) + at);
    charge(0xC620, 56);
    if (text) {
        charge(0xC62C, -4 + 36);
        TitleText();
        charge(0xC632, 24);
    }
    charge(0xC636, 12);
    BlitQueueAdd((uint16_t)(rows << 6 | words), skip, at);
}

/* $C63A: the picture goes back over a text that was only on the other two, 24 rows from the 144th
 * on */
void TextErase(void)
{
    if (ORIGINAL(0xC63A))
        return;
    charge(0xC63A, 32);
    BlitQueueAdd(24 << 6 | 20, 0, 144 * SCREEN_BYTES);
}

/* --- Colours --- */

/* $C7B4: the lowest digit of colour, times (256 - by) / 256. It goes in from the left. */
static uint16_t ColorScaleNibble(uint16_t colour, uint16_t by, uint16_t out)
{
    uint16_t factor = (uint16_t)(0x100 - by);
    charge(0xC7B4, 96 + mulu_cycles(factor, 0));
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

/* $C77A */
void PaletteRefresh(void)
{
    if (ORIGINAL(0xC77A))
        return;
    charge(0xC77A, 28);
    PaletteSet(rd32(PaletteCurrent));
}

/* $C782: from FadeDark up to the palette's own colours */
void FadeIn(void)
{
    uint16_t dark;
    if (ORIGINAL(0xC782))
        return;
    do {
        charge(0xC782, 20);
        PaletteRefresh();
        charge(0xC784, 20);
        WaitFrame();
        charge(0xC788, 32);
        dark = rd16(FadeDark);
        wr16(FadeDark, (uint16_t)(dark - 0x18));
    } while (dark > 0x18);
    charge(0xC790, -4 + 28);
    wr16(FadeDark, 0);
    PaletteRefresh();
}

/* $C760: from FadeDark on to black */
void FadeOut(void)
{
    uint16_t dark;
    if (ORIGINAL(0xC760))
        return;
    do {
        charge(0xC760, 20);
        PaletteRefresh();
        charge(0xC762, 20);
        WaitFrame();
        charge(0xC766, 48);
        dark = (uint16_t)(rd16(FadeDark) + 0x18);
        wr16(FadeDark, dark);
    } while (dark < 0x100);
    charge(0xC774, -4 + 16);
    wr16(FadeDark, 0x100);
    PaletteRefresh();
}

/* $C736: all colours get lighter, and come back */
void FlashSpawn(void)
{
    if (ORIGINAL(0xC736))
        return;
    charge(0xC736, 32);
    SpawnTaskVbl(0, 0x116, 0xC744); /* TaskFlash */
}

/* $C744 */
void TaskFlash(void)
{
    uint16_t tint = 0x30;
    charge(0xC744, 16);
    wr16(FadeTint, tint);
    do {
        charge(0xC74A, 20);
        PaletteRefresh();
        charge(0xC74C, 20);
        WaitFrame();
        charge(0xC750, 28);
        tint = (uint16_t)(rd16(FadeTint) - 2); /* two of these can run */
        wr16(FadeTint, tint);
    } while ((int16_t)tint > 0);
    charge(0xC756, -4 + 36);
    wr16(FadeTint, 0);
    PaletteRefresh();
    charge(0xC75C, 12);
    TaskExit();
}

/* $E66C: seven colours, of which this is the last one */
static void ColorRotate(uint32_t at)
{
    charge(0xE66C, 12);
    uint16_t last = rd16(at);
    for (int i = 0; i < 6; i++) {
        charge(0xE670, i < 5 ? 36 : 40);
        at -= 2;
        wr16(at + 2, rd16(at));
    }
    charge(0xE67A, 24);
    wr16(at, last);
}

/* $E652: every 8th time, some of the colours move on */
void ColorCycle(void)
{
    if (ORIGINAL(0xE652))
        return;
    charge(0xE652, 24);
    uint16_t n = rd16(ColorCycleCount);
    if (!(n & 0x8000)) {
        charge(0xE658, -4 + 36);
        n = (n + 1) & 7;
        wr16(ColorCycleCount, n);
        if (!n) {
            charge(0xE664, -4 + 28);
            ColorRotate(PaletteNext + 14);
        }
    }
    charge(0xE66A, 16);
}

/* --- The first and the last task of a tick --- */

/* $551E: puts the background back where something was drawn, for this tick's tasks to draw on */
void TaskRender(void)
{
    for (;;) {
        charge(0x551E, 20);
        ColorCycle();
        charge(0x5524, 24);
        if (!rd8(FrameSkip)) {
            charge(0x552A, -4 + 52);
            BlitQueueRun(rd32(BlitSource), rd32(CopperListOther));
            charge(0x5538, 52);
            BlitQueueRun(rd32(BlitSource2), rd32(BlitSource));
        }
        charge(0x5546, 24);
        if (rd8(RenderInGame)) {
            charge(0x554C, -4 + 20);
            FlowersAnimate();
        }
        charge(0x5550, 20);
        WaitFrame();
        charge(0x5554, 12);
    }
}

/* $5D18: puts a task before the last one if that's its place now */
void TaskListSort(uint32_t head)
{
    if (ORIGINAL(0x5D18, A0, head))
        return;
    charge(0x5D18, 16);
    for (uint32_t task = head, last;;) {
        charge(0x5D52, 32);
        last = task;
        task = rd32(task + TASK_NEXT);
        if (task == head)
            break;
        charge(0x5D1C, 36);
        if ((int16_t)rd16(task + TASK_PRIO) >= (int16_t)rd16(last + TASK_PRIO))
            continue;
        charge(0x5D26, -4 + 220);
        uint32_t next = rd32(task + TASK_NEXT), prev = rd32(task + TASK_PREV);
        wr32(prev + TASK_NEXT, next);
        wr32(next + TASK_PREV, prev);
        wr32(task + TASK_PREV, rd32(last + TASK_PREV));
        wr32(last + TASK_PREV, task);
        wr32(task + TASK_NEXT, last);
        wr32(rd32(task + TASK_PREV) + TASK_NEXT, task);
        task = last;
    }
    charge(0x5D5A, 16);
}

/* $5556: shows the screen that this tick has drawn, from the next frame on */
void TaskCopperSwap(void)
{
    for (;;) {
        charge(0x5556, 24);
        if (!rd8(FrameSkip)) {
            charge(0x555C, -4 + 152);
            uint32_t drawn = rd32(CopperListOther), at = rd32(drawn + SCREEN_AT);
            wr32(CopperListOther, rd32(CopperList));
            wr32(CopperList, drawn);
            hw_wr8(IO_SCREEN_HIGH, (uint8_t)(at >> 16));
            hw_wr8(IO_SCREEN_MID, (uint8_t)(at >> 8));
            TaskListSort(TaskListVbl);
        }
        charge(0x5580, 20);
        WaitFrame();
        charge(0x5584, 12);
    }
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

/* $D842 */
void HudPanelDraw(void)
{
    if (ORIGINAL(0xD842))
        return;
    charge(0xD842, 88);
    PlanesCopy(4, 200, 0x680, SCREEN_BYTES - 32, rd32(TextScreen), rd32(Screen + SCREEN_AT) + 128);
    charge(0xD860, 32);
    wr8(HudOn, 0xFF);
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

/* $D986 */
void TextToScreen(void)
{
    if (ORIGINAL(0xD986))
        return;
    charge(0xD986, 80);
    uint32_t screen = rd32(Screen + SCREEN_AT);
    wr32(PrintBack, screen);
    wr32(PrintPlanesB, screen);
    wr32(PrintPlanesA, screen);
}

#define FONT 0x2804u /* 16 bytes for a letter: its rows, and a mask with each */
#define FONT_ALT (FONT + 0x3E0)

/* $DA56 */
static uint8_t ToUpper(uint8_t c)
{
    charge(0xDA56, 20);
    if (c >= 'a') {
        charge(0xDA5C, -4 + 20);
        if (c <= 'z') {
            charge(0xDA62, -4 + 8);
            c &= 0x5F;
        }
    }
    charge(0xDA66, 16);
    return c;
}

/* $D900: a letter of 8 by 8 pixels and its shadow, in the 32 colours for its rows and planes.
   What's around it comes from the picture at back, and it goes to the same place of two others.
   origin is where column 0 of row 0 is in all three. */
static void glyph(uint8_t c, uint16_t col, uint16_t row, uint16_t origin, uint32_t colours,
                  uint32_t back, uint32_t to, uint32_t to2)
{
    charge(0xD900, 20);
    c = ToUpper(c);
    charge(0xD904, 76);
    uint32_t from = FONT;
    if (rd8(FontAlt)) {
        charge(0xD91C, -4 + 8);
        from = FONT_ALT;
    }
    charge(0xD920, 100);
    from += (uint32_t)((int8_t)c * 16);
    uint32_t line = LINE_OFFSETS + (uint32_t)(int16_t)(2 * row);
    uint16_t at = (uint16_t)(rd16(line) * 8 + origin + (col >> 1) * 8 + (col & 1));
    back += (uint32_t)(int16_t)at, to += (uint32_t)(int16_t)at, to2 += (uint32_t)(int16_t)at;
    uint8_t above = 0xFF;
    for (int y = 0; y < 8; y++) {
        charge(0xD940, 36);
        uint8_t letter = rd8(from), shadow = rd8(from + 1) & above;
        shadow = (uint8_t)(shadow >> 1 | shadow << 7);
        above = letter;
        from += 2;
        for (int plane = 0; plane < 4; plane++, back += 2, to += 2, to2 += 2) {
            charge(0xD94C, plane < 3 ? 84 : 88);
            uint8_t colour = rd8(colours++);
            uint8_t v = (uint8_t)((((rd8(back) & shadow) ^ colour) & letter) ^ colour);
            wr8(to, v);
            wr8(to2, v);
        }
        charge(0xD966, y < 7 ? 36 : 40);
        back += SCREEN_BYTES - 8, to += SCREEN_BYTES - 8, to2 += SCREEN_BYTES - 8;
    }
    charge(0xD970, 16);
    cpu_set_a3(to), cpu_set_a4(to2);
}

/* $D8DC: PrintString's. Its places are counted from 32 pixels left of the picture and two rows
   above it. */
void BigGlyph(uint8_t c, uint16_t col, uint16_t row)
{
    if (ORIGINAL(0xD8DC, D0, c, D2, col, D3, row))
        return;
    charge(0xD8DC, 76);
    glyph(c, col, row, 0xF610, rd32(PrintColours), rd32(PrintBack), rd32(PrintPlanesB),
          rd32(PrintPlanesA));
}

/* $D8EC: the HUD's, which is on the right of both screens */
void HudGlyph(uint8_t c, uint16_t col, uint16_t row)
{
    if (ORIGINAL(0xD8EC, D0, c, D2, col, D3, row))
        return;
    charge(0xD8EC, 72);
    glyph(c, col, row, 0x80, rd32(TextColours), rd32(Screen + SCREEN_AT),
          rd32(CopperListA + SCREEN_AT), rd32(CopperListB + SCREEN_AT));
}

/* $DA20: with bit 7 set, it's a place and not a letter */
void PrintChar(uint8_t c)
{
    if (ORIGINAL(0xDA20, D0, c))
        return;
    charge(0xDA20, 32);
    if (!(c & 0x80)) {
        charge(0xDA3C, 44);
        BigGlyph(c, rd16(PrintCol), rd16(PrintRow));
        charge(0xDA46, 40);
        wr16(PrintCol, (uint16_t)(rd16(PrintCol) + 1));
        uint16_t delay = rd16(PrintDelay);
        if (delay) {
            charge(0xDA50, -4 + 20);
            WaitTicks((int16_t)delay);
        }
    } else {
        charge(0xDA2A, -4 + 24);
        if (c & 0x20) {
            charge(0xDA36, 24);
            wr16(PrintRow, c & 0x5F);
        } else {
            charge(0xDA30, -4 + 24);
            wr16(PrintCol, c & 0x5F);
        }
    }
    charge(0xDA54, 16);
}

/* $D9FC */
void PrintString(uint32_t text)
{
    int before = 0;
    if (ORIGINAL(0xD9FC, A0, text))
        return;
    for (;;) {
        charge(0xD9FC, 20);
        uint8_t c = rd8(text++);
        if (!c)
            break;
        charge(0xDA00, -4 + 32);
        PrintChar(c);
        charge(0xDA04, 36);
        if (!rd8(PrintFireCuts))
            continue;
        charge(0xDA0C, -4 + 24);
        if (rd8(AttractAbort))
            break;
        charge(0xDA12, -4 + 20);
        bool fire = FireEdge();
        charge(0xDA16, 12);
        if (fire) {
            before = -4;
            break;
        }
    }
    charge(0xDA18, before + 32);
    wr8(PrintFireCuts, 0);
}

/* $DA1E */
void PrintSpace(void)
{
    if (ORIGINAL(0xDA1E))
        return;
    charge(0xDA1E, 4);
    PrintChar(' ');
}

/* What NumberFormat still has to do. */
typedef struct {
    uint32_t value, to;
    int16_t skip; /* digits that aren't written */
    bool lead;    /* there were only zeros, and they're spaces */
} number;

/* $D9CE: how often unit goes into the value */
static void NumberDigit(number *n, uint32_t unit)
{
    uint8_t c = '0' - 1;
    bool more;
    charge(0xD9CE, 4);
    do {
        more = n->value >= unit;
        charge(0xD9D0, more ? 24 : 20);
        c++;
        n->value -= unit;
    } while (more);
    n->value += unit;
    charge(0xD9D6, 28);
    if (c != '0') {
        charge(0xD9E6, 4);
        n->lead = false;
    } else {
        charge(0xD9DE, -4 + 16);
        if (n->lead) {
            charge(0xD9E2, -4 + 16);
            c = ' ';
        }
    }
    charge(0xD9E8, 16);
    if (--n->skip < 0) {
        charge(0xD9EC, -4 + 8);
        wr8(n->to++, c);
    }
    charge(0xD9EE, 16);
}

/* $D998: the last digits of value as text, and where that ends */
uint32_t NumberFormat(uint32_t value, uint16_t digits, uint32_t to)
{
    static const struct {
        uint32_t unit, at;
        int cycles;
    } steps[] = {{1000000, 0xD998, 52}, {100000, 0xD9AA, 32}, {10000, 0xD9B2, 32},
                 {1000, 0xD9BA, 32},    {100, 0xD9C2, 24},    {10, 0xD9C6, 24}};
    if (ORIGINAL(0xD998, D0, value, D1, digits, A0, to))
        return cpu_reg(A0);
    number n = {value, to, (int16_t)(7 - digits), true};
    for (size_t i = 0; i < sizeof steps / sizeof *steps; i++) {
        charge(steps[i].at, steps[i].cycles);
        NumberDigit(&n, steps[i].unit);
    }
    charge(0xD9CA, 8);
    n.lead = false;
    NumberDigit(&n, 1);
    return n.to;
}

/* $D866: two letters, side by side */
static void TextGlyph(uint8_t left, uint8_t right, uint16_t col, uint16_t row)
{
    charge(0xD866, 40);
    HudGlyph(left, col, row);
    charge(0xD86E, 52);
    HudGlyph(right, (uint16_t)(col + 1), row);
    charge(0xD87A, 16);
}

/* $D804: the HUD is 8 letters wide and 28 high */
static void TextChar(uint8_t left, uint8_t right)
{
    charge(0xD804, 44);
    TextGlyph(left, right, rd16(TextCol), rd16(TextRow));
    charge(0xD80E, 44);
    wr16(TextCol, (uint16_t)(rd16(TextCol) + 2));
    if (rd16(TextCol) >= 8) {
        charge(0xD81A, -4 + 60);
        wr16(TextCol, 0);
        wr16(TextRow, (uint16_t)(rd16(TextRow) + 1));
        if (rd16(TextRow) >= 28) {
            charge(0xD82A, -4 + 16);
            wr16(TextRow, 0);
        }
    }
    charge(0xD82E, 16);
}

/* $D7F0: two letters at a time */
void TextPrint(uint32_t text)
{
    if (ORIGINAL(0xD7F0, A0, text))
        return;
    for (;; text += 2) {
        charge(0xD7F0, 20);
        uint8_t left = rd8(text);
        if (!left)
            break;
        charge(0xD7F4, -4 + 20);
        uint8_t right = rd8(text + 1);
        if (!right) {
            charge(0xD802, 4);
            TextChar(left, ' ');
            return;
        }
        charge(0xD7F8, -4 + 32);
        TextChar(left, right);
        charge(0xD7FC, 24);
    }
    charge(0xD800, 16);
}

/* $D7D6 */
void TextNumber(uint32_t value, uint16_t digits)
{
    if (ORIGINAL(0xD7D6, D0, value, D1, digits))
        return;
    uint32_t to = TextBuf;
    uint16_t col = rd16(TextCol);
    charge(0xD7D6, 40);
    wr16(TextCol, col & 0xFFFE);
    if (col & 1) {
        charge(0xD7E2, -4 + 12);
        wr8(to++, ' ');
    }
    charge(0xD7E6, 20);
    to = NumberFormat(value, digits, to);
    charge(0xD7EA, 20);
    wr8(to, 0);
    TextPrint(TextBuf);
}

/* $D9F0 */
void PrintNumber(uint32_t value, uint16_t digits)
{
    if (ORIGINAL(0xD9F0, D0, value, D1, digits))
        return;
    charge(0xD9F0, 28);
    uint32_t end = NumberFormat(value, digits, TextBuf);
    charge(0xD9F6, 20);
    wr8(end, 0);
    PrintString(TextBuf);
}
