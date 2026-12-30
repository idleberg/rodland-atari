#ifndef VIDEO_H
#define VIDEO_H

#include <stdint.h>

/* The Atari's low resolution */
#define SCREEN_W 320
#define SCREEN_H 200

/* A line of the picture as it was shown (ADR 0004): its 4 bitplanes, a word of each in turn, and
   the 16 words of the palette. A palette split makes them differ from line to line. */
typedef struct {
    uint8_t planes[SCREEN_W / 2];
    uint8_t palette[32];
} video_line;

/* Draws a picture, as 0x00RRGGBB. */
void video_draw(const video_line lines[SCREEN_H], uint32_t out[SCREEN_H][SCREEN_W]);

#endif
