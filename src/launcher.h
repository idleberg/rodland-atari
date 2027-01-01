#ifndef LAUNCHER_H
#define LAUNCHER_H

#include <SDL3/SDL.h>

#include "video.h"

/* What the launch screen shows, and what the player does on it. The shell has the window, and the
   loop around it (shell_launch). */

/* With the first line picked */
void launcher_start(void);

void launcher_draw(video_line picture[SCREEN_H]);

/* What the player wants with e. If it's the mouse's, it's in pixels of the picture. */
typedef enum { LAUNCH_NOTHING_YET, LAUNCH_PLAY, LAUNCH_QUIT } launch;
launch launcher_event(const SDL_Event *e);

#endif
