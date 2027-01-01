#ifndef SHELL_H
#define SHELL_H

#include <stdbool.h>

/* The shell (ADR 0010): the window, the sound, the inputs and the pace around the game. */

/* Where shell_disk looks, and how it asks for a file. What's NULL is the player's own, as all of it
   is for the program. The tests have theirs. */
typedef struct {
    const char *prefs;     /* the folder for the config and the high scores: SDL's preferences */
    const char *program;   /* the folder of the program: in the macOS app, its Resources */
    char *(*choose)(void); /* the file dialog: a path for SDL_free, or NULL if they cancel */
} ShellPlaces;

/* Loads the disk image from the first of these that has it:

   1. path, if it's not NULL. If that can't be used, it's the end, and no other place counts.
   2. rodland.stx next to the program
   3. the path in the config
   4. a file dialog, until the player picks one that can be used

   A path from 1 or 4 is saved in the config, and from 1 it's made absolute first. The copy next to
   the program never is, because the program may move. False if path can't be used, with the reason
   shown, or if the player cancels. Comes before shell_open.

   Both folders end with a separator. The disk image is never written to: saved high scores replace
   those on it here, and shell_frame saves the ones that the game writes. If it can't, it tries
   again, and so does shell_close. */
bool shell_disk(const char *path, const ShellPlaces *places);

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
