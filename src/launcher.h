#ifndef LAUNCHER_H
#define LAUNCHER_H

#include <SDL3/SDL.h>

#include "video.h"

/* What the launch screen shows, and what the player does on it. The shell has the window, and the
   loop around it (shell_launch). */

/* From the first step on, with its first line picked */
void launcher_start(void);

/* With these for the values in OPTIONS. With swap, the keyboard plays player 1. */
void launcher_draw(video_line picture[SCREEN_H], bool swap, bool fullscreen);

/* What the player wants with e. If it's the mouse's, it's in pixels of the picture. The last two
   are to change what launcher_draw gets, and the launch screen goes on. */
typedef enum {
    LAUNCH_NOTHING_YET,
    LAUNCH_PLAY,
    LAUNCH_QUIT,
    LAUNCH_SWAP,
    LAUNCH_FULLSCREEN
} launch;
launch launcher_event(const SDL_Event *e);

#endif
