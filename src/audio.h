#ifndef AUDIO_H
#define AUDIO_H

/* The shell's sound (ADR 0010): the sound chip's samples go to the default audio device, which is
   the game's clock. */

/* Starts the sound chip over, and opens the device. With none, there's nothing to hear. Comes
   before host_init and after each SDL_Init. */
void audio_open(void);
/* Queues what the chip has played up to Clock. */
void audio_frame(void);
enum {
    AUDIO_NONE, /* no device, or a stuck one: something else has to pace */
    AUDIO_WAITED,
    AUDIO_LATE /* there was nothing to wait for */
};
/* Waits while too much is queued. Returns one of these. */
int audio_wait(void);

#endif
