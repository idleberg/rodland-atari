#ifndef SHELL_H
#define SHELL_H

#include <stdbool.h>

/* The shell (ADR 0010): the window, the sound, the inputs and the pace around the game. */

/* Where the shell keeps its files and looks for the disk image, and how it asks for one. What's
   NULL is the player's own, as all of it is for the program. The tests have theirs. */
typedef struct {
    const char *prefs;     /* the folder for the config, the high scores and the input logs: SDL's
                              preferences */
    const char *program;   /* the folder of the program: in the macOS app, its Resources */
    char *(*choose)(void); /* the file dialog: a path for SDL_free, or NULL if they cancel */
} ShellPlaces;

/* The whole program, and its exit code:

   rodland [--log <input log> [--hash-at-end]] [--no-hiscores] [<disk image>]

   --log plays that log (shell_play), and --hash-at-end goes with it. Without --log and
   --no-hiscores, the high scores are kept (shell_disk). Anything else is 2, with the usage logged.
   1 is for a disk image or a log that can't be used, and for a game that has stopped. */
int shell_main(int argc, char **argv, const ShellPlaces *places);

/* Loads the disk image from the first of these that has it:

   1. path, if it's not NULL. If that can't be used, it's the end, and no other place counts.
   2. rodland.stx next to the program
   3. the path in the config
   4. a file dialog, until the player picks one that can be used

   A path from 1 or 4 is saved in the config, and from 1 it's made absolute first. The copy next to
   the program never is, because the program may move. False if path can't be used, with the reason
   shown, or if the player cancels. Comes before shell_open.

   Both folders end with a separator. The disk image is never written to. With hiscores, saved high
   scores replace those on it here, and shell_frame saves the ones that the game writes. If it
   can't, it tries again, and so does shell_close. Without, the game has the disk image's own, and
   what it writes is gone afterwards. */
bool shell_disk(const char *path, const ShellPlaces *places, bool hiscores);

/* Opens the window, and the sound for a game that's about to start (host_init). False, with the
   reason logged, if there can't be a window. */
bool shell_open(void);
void shell_close(void);

/* Plays a game from the entry image in ram until the player quits. Comes between shell_open and
   shell_close.

   If log is NULL, the game's inputs are saved as last-session.log, or if it stops, as
   stop-<date>-<time>.log. Otherwise log is the path of an input log: the game gets its inputs, and
   once it has run out, the player's. Nothing is saved then. With hash_at_end, the frame and a hash
   of the game's memory are logged where that was, or where the game stopped before.

   If the game stops, its last picture stays, with the reason over it, until the player quits. False
   then, and if log can't be played, with the reason shown. */
bool shell_play(const char *log, bool hash_at_end, const ShellPlaces *places);

/* Comes at the start of each frame, right after host_run: shows and plays what the last frame did,
   waits for the next one's time, and reads the inputs for it. False if the player has quit. */
bool shell_frame(void);

/* The disk image's path in the config at file, for SDL_free, or NULL. Saving writes the whole file:
   it's the only key until there are options. */
char *config_disk(const char *file);
bool config_save_disk(const char *file, const char *path);

#endif
