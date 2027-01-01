/* The launch screen, cut down from the Amiga port's: its lines in the middle of a black picture,
   in the look of the game's high scores. Their font and colours come from the entry image (ADR
   0002), because the game hasn't started yet. */
#include "launcher.h"

#include "mem.h"

/* 16 bytes for a letter: its rows, and a mask with each. This is the second font. */
#define FONT (0x2804u + 0x3E0)
#define PALETTE 0x55B6u /* HiScoreShow's, with the lowest bit of each digit last */
/* HiScoreText's colours: for each row of a letter, a byte for each plane */
#define TOP_ENTRY 0xE176u
#define OTHER_ENTRIES 0xE196u
#define LETTER 8 /* its width and its height */
#define PITCH 16 /* from line to line, as in HiScoreText */

static const struct {
    const char *text;
    launch does;
} Lines[] = {{"PLAY", LAUNCH_PLAY}, {"QUIT", LAUNCH_QUIT}};
#define LINES ((int)SDL_arraysize(Lines))

static int Picked;

void launcher_start(void) { Picked = 0; }

/* Where a line starts */
static int line_x(int i)
{
    return (SCREEN_W / LETTER - (int)SDL_strlen(Lines[i].text)) / 2 * LETTER;
}
static int line_y(int i) { return (SCREEN_H - LETTER - (LINES - 1) * PITCH) / 2 + i * PITCH; }

/* As BigGlyph. The shadow is black, and so is all that's around it: nothing to draw. */
static void glyph(video_line *to, int x, char c, uint32_t colours)
{
    uint32_t from = FONT + (uint8_t)c * 16u;
    for (int y = 0; y < LETTER; y++, to++, from += 2)
        for (int plane = 0; plane < 4; plane++)
            to->planes[x / 16 * 8 + (x >> 3 & 1) + 2 * plane] =
                (uint8_t)(rd8(colours++) & ~rd8(from));
}

void launcher_draw(video_line picture[SCREEN_H])
{
    SDL_memset(picture, 0, SCREEN_H * sizeof *picture);
    for (int y = 0; y < SCREEN_H; y++)
        for (uint32_t i = 0; i < 32; i++) { /* as ColorToSte */
            uint8_t digits = rd8(PALETTE + i);
            picture[y].palette[i] = (uint8_t)((digits & 0xEE) >> 1 | (digits & 0x11) << 3);
        }
    for (int i = 0; i < LINES; i++)
        for (int k = 0; Lines[i].text[k]; k++)
            glyph(picture + line_y(i), line_x(i) + k * LETTER, Lines[i].text[k],
                  i == Picked ? TOP_ENTRY : OTHER_ENTRIES);
}

/* The line at a place in the picture, or -1. A line is as high as the pitch. */
static int line_at(float x, float y)
{
    for (int i = 0; i < LINES; i++) {
        float left = (float)line_x(i), top = (float)(line_y(i) - (PITCH - LETTER) / 2);
        if (x >= left && x < left + (float)SDL_strlen(Lines[i].text) * LETTER && y >= top &&
            y < top + PITCH)
            return i;
    }
    return -1;
}

static void move(int by) { Picked = (Picked + by + LINES) % LINES; }

launch launcher_event(const SDL_Event *e)
{
    int at;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
        switch (e->key.key) {
        case SDLK_UP:
        case SDLK_LEFT:
            move(-1);
            break;
        case SDLK_DOWN:
        case SDLK_RIGHT:
            move(1);
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
        case SDLK_SPACE:
            return Lines[Picked].does;
        case SDLK_ESCAPE:
            return LAUNCH_QUIT;
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        switch (e->gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP:
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
            move(-1);
            break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
            move(1);
            break;
        case SDL_GAMEPAD_BUTTON_SOUTH:
        case SDL_GAMEPAD_BUTTON_START:
            return Lines[Picked].does;
        case SDL_GAMEPAD_BUTTON_EAST:
            return LAUNCH_QUIT;
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if ((at = line_at(e->motion.x, e->motion.y)) >= 0)
            Picked = at;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button == SDL_BUTTON_LEFT && (at = line_at(e->button.x, e->button.y)) >= 0)
            return Lines[Picked = at].does;
    }
    return LAUNCH_NOTHING_YET;
}
