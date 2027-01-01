#ifndef SHELL_H
#define SHELL_H

#include <stdbool.h>

#include "net.h"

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
   rodland --host [<port>] [--delay <frames>] [--no-hiscores] [<disk image>]
   rodland --join <address>[:<port>] [<disk image>]
   rodland --join [<ipv6>]:<port> [<disk image>]

   The launch screen comes first (shell_launch). With --log, that log is played instead
   (shell_play), and --hash-at-end goes with it. With --host and --join, it's a network game
   (net.h), as the netplay host or as the joiner. Without --log, --join and --no-hiscores, the high
   scores are kept (shell_disk). Anything else is 2, with the usage logged. 1 is for a disk image or
   a log that can't be used, for a network game that can't start, and for a game that has stopped.
   QUIT on the launch screen is 0, and so is closing the window while it waits for the other
   player. What goes wrong with a network game from the launch screen is shown there. */
int shell_main(int argc, char **argv, const ShellPlaces *places);

/* Loads the disk image from the first of these that has it:

   1. path, if it's not NULL. If that can't be used, it's the end, and no other place counts.
   2. rodland.stx next to the program
   3. the path in the config
   4. a file dialog, until the player picks one that can be used

   A path from 1 or 4 is saved in the config, and from 1 it's made absolute first. The copy next to
   the program never is, because the program may move. False if path can't be used, with the reason
   shown, or if the player cancels. Comes before shell_open, which goes by the options in the same
   config.

   Both folders end with a separator. The disk image is never written to. With hiscores, saved high
   scores replace those on it here, and shell_frame saves the ones that the game writes. If it
   can't, it tries again, and so does shell_close. Without, the game has the disk image's own, and
   what it writes is gone afterwards. */
bool shell_disk(const char *path, const ShellPlaces *places, bool hiscores);

/* Opens the window, in fullscreen if the config says so. False, with the reason logged, if there
   can't be one. Closing saves the options, if the player has changed them. */
bool shell_open(void);
void shell_close(void);

/* Shows the launch screen until the player picks PLAY, or until NETPLAY there has found the other
   player, and saves the options. net is that connection, for shell_play, or NULL. False if they
   quit. Comes between shell_open and shell_play, and needs the disk image in disk and the entry
   image in ram, which it only reads. What's still held afterwards doesn't reach the game. */
bool shell_launch(Net **net);

/* Plays a game from the entry image in ram until the player quits, and opens the sound for it.
   Comes between shell_open and shell_close.

   If log is NULL, the game's inputs are saved as last-session.log, or if it stops, as
   stop-<date>-<time>.log. Otherwise log is the path of an input log: the game gets its inputs, and
   once it has run out, the player's. Nothing is saved then. With hash_at_end, the frame and a hash
   of the game's memory are logged where that was, or where the game stopped before.

   If net isn't NULL, it's a network game, and log is. That waits for the other player first, if
   they aren't there yet, and then the game starts with the netplay host's high scores. The joiner
   doesn't save any. The input logs are net-host.log or
   net-join.log, and stop-host- or stop-join-<date>-<time>.log. net is closed afterwards.

   If the game stops, its last picture stays, with the reason over it, until the player quits. A
   network game also stops when the other player has left. False then, and if log can't be played or
   there's nobody to play with, with the reason shown. */
bool shell_play(const char *log, bool hash_at_end, Net *net, const ShellPlaces *places);

/* Comes at the start of each frame, right after host_run: shows and plays what the last frame did,
   waits for the next one's time, and reads the inputs for it. The first gamepad plays player 1, and
   the keyboard and the second gamepad play player 2, or with the swap, the other way round. In a
   network game, all of them play this machine's player, and it waits until the other one's inputs
   are there. False if the player has quit, or the network game is over. Needs audio_open, as
   shell_play has done. */
bool shell_frame(void);

/* What the config has */
typedef struct {
    char *disk;      /* the disk image's path, for SDL_free, or NULL */
    bool swap;       /* see shell_frame */
    bool fullscreen; /* the window, as it was left */
} ShellConfig;

/* The config at file, with NULL or false for what's missing or makes no sense. Saving writes the
   whole file. */
ShellConfig config_load(const char *file);
bool config_save(const char *file, const ShellConfig *config);

#endif
