#ifndef LAUNCHER_H
#define LAUNCHER_H

#include <SDL3/SDL.h>

#include "video.h"

/* What the launch screen shows, and what the player does on it. The shell has the window, and the
   loop around it (shell_launch). */

/* From the first step on, with its first line picked and the fields as they come */
void launcher_start(void);

/* With these for the values in OPTIONS. With swap, the keyboard plays player 1. */
void launcher_draw(video_line picture[SCREEN_H], bool swap, bool fullscreen);

/* What the player wants with e. If it's the mouse's, it's in pixels of the picture. The
   launch screen goes on after LAUNCH_SWAP and LAUNCH_FULLSCREEN, which are to change what
   launcher_draw gets, and after LAUNCH_NETPLAY. That's START in one of the forms, and then it says
   that it waits, until LAUNCH_BACK or launcher_fail. */
typedef enum {
    LAUNCH_NOTHING_YET,
    LAUNCH_PLAY,
    LAUNCH_QUIT,
    LAUNCH_SWAP,
    LAUNCH_FULLSCREEN,
    LAUNCH_NETPLAY,
    LAUNCH_BACK
} launch;
launch launcher_event(const SDL_Event *e);

/* Whether a field is picked, which needs SDL's text input */
bool launcher_takes_text(void);

/* After LAUNCH_NETPLAY, what net_join and net_host need: the address, or NULL for a game to host,
   and then its port and its delay */
const char *launcher_netplay(uint16_t *port, int *delay);

/* There's no game, and that's why: back to the form, which shows it. The fields are as they
   were. */
void launcher_fail(const char *why);

#endif
