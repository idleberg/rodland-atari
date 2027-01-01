#ifndef SHELL_H
#define SHELL_H

#include <stdbool.h>

/* The shell (ADR 0010): the window, the sound, the inputs and the pace around the game. */

/* Loads the disk image at path if it's not NULL, else from RODLAND_DISK, else from the path in the
   config, whichever is there first. With none, or if it doesn't load, asks for a file until one
   does, and saves its path in the config. False if the player cancels. Comes before shell_open.

   The config and the high scores are files in folder, which ends with a separator, or if it's NULL
   in SDL's preferences folder. The disk image is never written to: saved high scores replace those
   on it here, and shell_frame saves the ones that the game writes. If it can't, it tries again, and
   so does shell_close. */
bool shell_disk(const char *path, const char *folder);

/* Opens the window, and the sound for a game that's about to start (host_init). False, with the
   reason logged, if there can't be a window. */
bool shell_open(void);
void shell_close(void);

/* Comes at the start of each frame, right after host_run: shows and plays what the last frame did,
   waits for the next one's time, and reads the inputs for it. False if the player has quit. */
bool shell_frame(void);

/* The disk image's path in the config at file, for SDL_free, or NULL. Saving writes the whole file:
   it's the only key until there are options. */
char *config_disk(const char *file);
bool config_save_disk(const char *file, const char *path);

#endif
