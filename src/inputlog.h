#ifndef INPUTLOG_H
#define INPUTLOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The input logs of the port's own games, in the format of the recorded runs' (tools/capture.c):
   one can be written while a game goes on, and one played. */

/* Starts a new one. */
void record_start(void);
/* Joystick, and key if it isn't 0, are what the game gets in Frame. Without a record_start, nothing
   happens. */
void record_frame(uint8_t key);
/* Saves it to path, and it's over. Its END is the frame after the last one with inputs. False, with
   SDL's error, if it can't be saved. */
bool record_save(const char *path);

/* Reads the log at path, to be played from frame 1 on. False, with the reason in err, if it can't
   be. */
bool replay_start(const char *path, char *err, size_t errlen);
/* Gives the game what the log has for Frame. False if it has run out: that's from its END on. */
bool replay_frame(void);

#endif
