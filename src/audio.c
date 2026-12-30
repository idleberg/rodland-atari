/* The shell's sound (ADR 0010), on SDL3. Cut down from the arcade port's. */
#include "audio.h"

#include <SDL3/SDL.h>

#include "hybrid.h"
#include "ym.h"

#define FRAME_SAMPLES (FRAME_CYCLES / YM_CYCLES)
#define FRAME_BYTES (FRAME_SAMPLES * (int)sizeof(float))
#define QUEUED 3 /* frames ahead of the device. More if a slow one has gaps, at 20 ms each */
#define STUCK_NS SDL_NS_PER_SECOND

static SDL_AudioStream *Stream; /* to the device, or NULL */
static bool Stuck;              /* the device has stopped taking audio */

/* For PsgHook. */
static void write_psg(unsigned reg, uint8_t value) { ym_write(reg, value, Clock); }

void audio_open(void)
{
    static const SDL_AudioSpec spec = {SDL_AUDIO_F32, 1, CPU_HZ / YM_CYCLES};
    ym_reset();
    PsgHook = write_psg;
    Stuck = false;
    /* The queue is only as fine a clock as the device's buffer is short: SDL's default is longer
       than a frame. */
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "256");
    Stream = NULL;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO))
        Stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (!Stream || !SDL_ResumeAudioStreamDevice(Stream))
        SDL_Log("rodland: no sound: %s", SDL_GetError());
}

void audio_frame(void)
{
    static const float silence[FRAME_SAMPLES];
    const float *samples;
    int n = ym_render(Clock, &samples);
    if (!Stream || Stuck)
        return;
    /* It ran dry, as it does while the window opens. The resampler keeps the last few samples. */
    if (SDL_GetAudioStreamQueued(Stream) < FRAME_BYTES / 8) {
        if (Frame > 50)
            SDL_Log("rodland: a gap in the sound, at frame %ld", Frame);
        for (int i = 0; i < QUEUED; i++)
            SDL_PutAudioStreamData(Stream, silence, FRAME_BYTES);
    }
    SDL_PutAudioStreamData(Stream, samples, n * (int)sizeof *samples);
}

int audio_wait(void)
{
    if (!Stream)
        return AUDIO_NONE;
    int how = AUDIO_LATE;
    Uint64 t0 = SDL_GetTicksNS();
    while (SDL_GetAudioStreamQueued(Stream) > QUEUED * FRAME_BYTES) {
        if (Stuck || SDL_GetTicksNS() - t0 > STUCK_NS) {
            if (!Stuck)
                SDL_Log("rodland: the audio device has stopped, so there's no sound until it goes "
                        "on");
            Stuck = true;
            return AUDIO_NONE;
        }
        SDL_Delay(1);
        how = AUDIO_WAITED;
    }
    Stuck = false;
    return how;
}
