/* The display (ADR 0004). */
#include "video.h"

/* A word of the palette as 0x00RRGGBB. The STE has 4 bits for each colour, but the lowest is the
   nibble's highest, because the ST had only the other three. */
static uint32_t colour(const uint8_t word[2])
{
    unsigned nibble[3] = {word[0] & 15u, word[1] >> 4, word[1] & 15u};
    uint32_t rgb = 0;
    for (int i = 0; i < 3; i++)
        rgb = rgb << 8 | ((nibble[i] << 1 & 14) | nibble[i] >> 3) * 0x11;
    return rgb;
}

void video_draw(const video_line lines[SCREEN_H], uint32_t out[SCREEN_H][SCREEN_W])
{
    for (int y = 0; y < SCREEN_H; y++) {
        uint32_t colours[16];
        for (int i = 0; i < 16; i++)
            colours[i] = colour(lines[y].palette + 2 * i);
        for (int x = 0; x < SCREEN_W; x++) {
            const uint8_t *at = lines[y].planes + x / 16 * 8 + (x >> 3 & 1);
            unsigned pixel = 0;
            for (int plane = 0; plane < 4; plane++)
                pixel |= (at[2 * plane] >> (7 - (x & 7)) & 1u) << plane;
            out[y][x] = colours[pixel];
        }
    }
}
