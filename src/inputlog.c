/* Input logs for the shell. */
#include "inputlog.h"

#include <SDL3/SDL.h>

#include "host.h"

/* ponytail: it's in memory until the game is over, so one that's killed leaves no log. A flush for
   every line would wait for the disk, in the middle of a frame. */
static SDL_IOStream *Record; /* or NULL */
static bool Whole;           /* every write to it has worked */
static uint8_t Held[2];      /* the joysticks, as it has them so far */
static long RecordEnd;

static void record(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    if (!SDL_IOvprintf(Record, format, args))
        Whole = false;
    va_end(args);
}

void record_start(void)
{
    SDL_CloseIO(Record);
    Record = SDL_IOFromDynamicMem();
    Whole = Record;
    Held[0] = Held[1] = 0;
    RecordEnd = 1;
    if (Record)
        record("# The input log of a game in the port, in the format of tools/capture.c\n");
}

void record_frame(uint8_t key)
{
    if (!Record)
        return;
    if (Joystick[0] != Held[0] || Joystick[1] != Held[1])
        record("JOY %ld %02X %02X\n", Frame, Joystick[0], Joystick[1]);
    if (key)
        record("KEY %ld %02X\n", Frame, key);
    Held[0] = Joystick[0], Held[1] = Joystick[1];
    RecordEnd = Frame + 1;
}

bool record_save(const char *path)
{
    if (!Record)
        return false;
    record("END %ld\n", RecordEnd);
    const void *text = SDL_GetPointerProperty(SDL_GetIOProperties(Record),
                                              SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER, NULL);
    bool ok = Whole && SDL_SaveFile(path, text, (size_t)SDL_GetIOSize(Record));
    SDL_CloseIO(Record);
    Record = NULL;
    return ok;
}

typedef struct {
    char what; /* J or K, as in the log */
    long frame;
    unsigned a, b; /* the bytes for port 0 and port 1, or the key */
} input;

static input *Inputs;
static size_t Count, NextJoy, NextKey;
static long End;

/* Adds a line of the log. False if it can't be played. last is the frame of the line before. */
static bool read_line(const char *line, long *last)
{
    static const struct {
        const char *word;
        int numbers; /* how many follow the word */
    } known[] = {{"JOY", 3}, {"KEY", 2}, {"SHOT", 1}, {"END", 1}};
    char word[8], rest;
    input in = {0};
    size_t k = 0;
    int n = SDL_sscanf(line, "%7s %ld %x %x %c", word, &in.frame, &in.a, &in.b, &rest);
    /* the last two are only for Hatari */
    if (n < 1 || *word == '#' || !SDL_strcmp(word, "HATARI") || !SDL_strcmp(word, "ENTRY"))
        return true;
    while (k < SDL_arraysize(known) && SDL_strcmp(word, known[k].word) != 0)
        k++;
    if (k == SDL_arraysize(known) || n - 1 != known[k].numbers || in.frame < *last || in.a > 0xFF ||
        in.b > 0xFF || End)
        return false;
    *last = in.frame;
    in.what = *word;
    if (in.what == 'E')
        End = in.frame;
    if (in.what != 'J' && in.what != 'K')
        return true;
    input *more = SDL_realloc(Inputs, (Count + 1) * sizeof *Inputs);
    if (!more)
        return false;
    Inputs = more;
    Inputs[Count++] = in;
    return true;
}

bool replay_start(const char *path, char *err, size_t errlen)
{
    char *text = SDL_LoadFile(path, NULL), *next;
    long last = 1;
    int at = 1;
    Count = NextJoy = NextKey = 0;
    End = 0;
    if (!text) {
        SDL_strlcpy(err, SDL_GetError(), errlen);
        return false;
    }
    for (char *line = text; line; line = next, at++) {
        if ((next = SDL_strchr(line, '\n')))
            *next++ = 0;
        if (!read_line(line, &last)) {
            SDL_snprintf(err, errlen, "line %d isn't one of an input log", at);
            SDL_free(text);
            return false;
        }
    }
    SDL_free(text);
    if (!End)
        SDL_strlcpy(err, "it has no END, so it isn't a whole input log", errlen);
    return End;
}

/* The next line of a kind from *at on, up to Frame, or NULL. */
static const input *next_input(char what, size_t *at)
{
    for (; *at < Count && Inputs[*at].frame <= Frame; ++*at)
        if (Inputs[*at].what == what)
            return &Inputs[(*at)++];
    return NULL;
}

bool replay_frame(void)
{
    const input *in;
    if (Frame >= End)
        return false;
    while ((in = next_input('J', &NextJoy)))
        Joystick[0] = (uint8_t)in->a, Joystick[1] = (uint8_t)in->b;
    if (!Key && (in = next_input('K', &NextKey)))
        Key = (uint8_t)in->a;
    return true;
}
