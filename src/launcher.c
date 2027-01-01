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

typedef enum { FIRST, OPTIONS, STEPS } step;
#define LINES 3  /* in each step */
#define VALUE 12 /* where the value is in a line of OPTIONS */

static const struct {
    const char *text;
    launch does; /* if it's nothing, the line opens OPTIONS */
} Lines[STEPS][LINES] = {
    [FIRST] = {{"PLAY", LAUNCH_PLAY}, {"OPTIONS", LAUNCH_NOTHING_YET}, {"QUIT", LAUNCH_QUIT}},
    /* the value is as wide as the longest, so that nothing moves */
    [OPTIONS] = {{"PLAYER 1   <        >", LAUNCH_SWAP},
                 {"PLAYER 2   <        >", LAUNCH_SWAP},
                 {"FULLSCREEN <        >", LAUNCH_FULLSCREEN}},
};

static step Step;
static int Picked[STEPS]; /* the line in each */

void launcher_start(void)
{
    Step = FIRST;
    SDL_memset(Picked, 0, sizeof Picked);
}

/* Where a line starts */
static int line_x(int i)
{
    return (SCREEN_W / LETTER - (int)SDL_strlen(Lines[Step][i].text)) / 2 * LETTER;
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

static void print(video_line *to, int x, const char *s, uint32_t colours)
{
    for (; *s; s++, x += LETTER)
        glyph(to, x, *s, colours);
}

void launcher_draw(video_line picture[SCREEN_H], bool swap, bool fullscreen)
{
    const char *values[LINES] = {swap ? "KEYBOARD" : "GAMEPAD", swap ? "GAMEPAD" : "KEYBOARD",
                                 fullscreen ? "ON" : "OFF"};
    SDL_memset(picture, 0, SCREEN_H * sizeof *picture);
    for (int y = 0; y < SCREEN_H; y++)
        for (uint32_t i = 0; i < 32; i++) { /* as ColorToSte */
            uint8_t digits = rd8(PALETTE + i);
            picture[y].palette[i] = (uint8_t)((digits & 0xEE) >> 1 | (digits & 0x11) << 3);
        }
    for (int i = 0; i < LINES; i++) {
        uint32_t colours = i == Picked[Step] ? TOP_ENTRY : OTHER_ENTRIES;
        print(picture + line_y(i), line_x(i), Lines[Step][i].text, colours);
        if (Step == OPTIONS)
            print(picture + line_y(i), line_x(i) + VALUE * LETTER, values[i], colours);
    }
}

/* The line at a place in the picture, or -1. A line is as high as the pitch. */
static int line_at(float x, float y)
{
    for (int i = 0; i < LINES; i++) {
        float left = (float)line_x(i), top = (float)(line_y(i) - (PITCH - LETTER) / 2);
        if (x >= left && x < left + (float)SDL_strlen(Lines[Step][i].text) * LETTER && y >= top &&
            y < top + PITCH)
            return i;
    }
    return -1;
}

static void move(int by) { Picked[Step] = (Picked[Step] + by + LINES) % LINES; }

static launch pick(void)
{
    launch does = Lines[Step][Picked[Step]].does;
    if (does == LAUNCH_NOTHING_YET)
        Step = OPTIONS;
    return does;
}

/* Left or right: a line of OPTIONS has just two values, so it's as if it was picked. */
static launch turn(int by)
{
    if (Step == OPTIONS)
        return pick();
    move(by);
    return LAUNCH_NOTHING_YET;
}

static launch back(void)
{
    if (Step == FIRST)
        return LAUNCH_QUIT;
    Step = FIRST;
    return LAUNCH_NOTHING_YET;
}

launch launcher_event(const SDL_Event *e)
{
    int at;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
        switch (e->key.key) {
        case SDLK_UP:
            move(-1);
            break;
        case SDLK_DOWN:
            move(1);
            break;
        case SDLK_LEFT:
            return turn(-1);
        case SDLK_RIGHT:
            return turn(1);
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
        case SDLK_SPACE:
            return pick();
        case SDLK_ESCAPE:
            return back();
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        switch (e->gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP:
            move(-1);
            break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
            move(1);
            break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
            return turn(-1);
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
            return turn(1);
        case SDL_GAMEPAD_BUTTON_SOUTH:
        case SDL_GAMEPAD_BUTTON_START:
            return pick();
        case SDL_GAMEPAD_BUTTON_EAST:
            return back();
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if ((at = line_at(e->motion.x, e->motion.y)) >= 0)
            Picked[Step] = at;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button == SDL_BUTTON_LEFT && (at = line_at(e->button.x, e->button.y)) >= 0) {
            Picked[Step] = at;
            return pick();
        }
    }
    return LAUNCH_NOTHING_YET;
}
