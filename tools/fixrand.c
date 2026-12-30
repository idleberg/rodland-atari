/* Loaded into Hatari (mise.toml): makes its random numbers the same in every run (ADR 0007). They
   reach the game, and Hatari seeds them from the clock. The system's libraries use rand too, mostly
   when there's a window, and must not take numbers from Hatari's sequence.

   While a run is recorded, it also decides when Hatari sees what's pressed. Hatari looks on a timer
   of its own, up to twice in a frame, and a replay's keys go in at the first time. So the player's
   wait for that too, and what's pressed while the disk starts waits for the game.

   And it doesn't tell Hatari that a Shift is held. Hatari would turn the keyboard's joystick off
   then (its joy.c), but Shift is fire here, for both players. */
#define _GNU_SOURCE /* dladdr and strcasestr */
#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fixed_rand(void)
{
    static uint32_t hatari = 1, others = 1;
    Dl_info caller;
    const char *file = "";
    if (dladdr(__builtin_return_address(0), &caller) && caller.dli_fname)
        file = strrchr(caller.dli_fname, '/') ? strrchr(caller.dli_fname, '/') : caller.dli_fname;
    uint32_t *next = strcasestr(file, "hatari") ? &hatari : &others, x = *next;
    x ^= x << 13, x ^= x >> 17, x ^= x << 5;
    *next = x;
    return (int)(x >> 1); /* 0 to RAND_MAX, on macOS and Linux */
}

static void fixed_srand(unsigned seed) { (void)seed; }

static void say(const char *line)
{
    ssize_t length = (ssize_t)strlen(line);
    if (write(2, line, (size_t)length) != length)
        _exit(1);
}

/* SDL 2's events: the type, and where a key's has whether the host only repeats it, and what's held
   with it. */
#define KEY_DOWN 0x300
#define KEY_UP 0x301
#define KEY_REPEAT 13
#define KEY_HELD 24
#define ANY_SHIFT 3
typedef int poll_function(uint32_t *event);
typedef int held_function(void);

static bool is_key(const uint32_t *event)
{
    return event && (*event == KEY_DOWN || *event == KEY_UP);
}

static int poll_without_shift(poll_function *original, uint32_t *event)
{
    int got = original(event);
    if (got && is_key(event))
        ((uint16_t *)event)[KEY_HELD / 2] &= (uint16_t)~ANY_SHIFT;
    return got;
}

/* tools/hatari/frame.ini writes the file vbl when a frame starts. @K tells tools/capture.c that
   there's a key. Hatari takes only one each time that it looks. */
static int poll_once_a_frame(poll_function *original, uint32_t *event)
{
    static bool open;
    int got;
    bool key;
    if (!getenv("RECORDING"))
        return poll_without_shift(original, event);
    if (!open && unlink("vbl") != 0)
        return 0;
    do {
        got = poll_without_shift(original, event);
        key = got && is_key(event);
    } while (key && ((uint8_t *)event)[KEY_REPEAT]);
    open = got && !key;
    if (key)
        say("@K\n");
    return got;
}

#ifdef __APPLE__
/* A library's functions don't replace another one's by name on macOS. dyld reads this instead. */
__attribute__((used, section("__DATA,__interpose"))) static struct {
    int (*fixed)(void), (*original)(void);
} Rand = {fixed_rand, rand};
__attribute__((used, section("__DATA,__interpose"))) static struct {
    void (*fixed)(unsigned), (*original)(unsigned);
} Srand = {fixed_srand, srand};

extern poll_function SDL_PollEvent __attribute__((weak_import)); /* only Hatari has it */
static int poll_event(uint32_t *event) { return poll_once_a_frame(SDL_PollEvent, event); }
__attribute__((used, section("__DATA,__interpose"))) static struct {
    poll_function *once, *original;
} PollEvent = {poll_event, SDL_PollEvent};

extern held_function SDL_GetModState __attribute__((weak_import));
static int held(void) { return SDL_GetModState() & ~ANY_SHIFT; }
__attribute__((used, section("__DATA,__interpose"))) static struct {
    held_function *without_shift, *original;
} GetModState = {held, SDL_GetModState};
#else
int rand(void) __attribute__((alias("fixed_rand"))); /* not a call, which would be the caller */
void srand(unsigned seed) __attribute__((alias("fixed_srand")));
int SDL_PollEvent(uint32_t *event)
{
    static poll_function *original;
    if (!original)
        *(void **)&original = dlsym(RTLD_NEXT, "SDL_PollEvent");
    return poll_once_a_frame(original, event);
}
int SDL_GetModState(void)
{
    static held_function *original;
    if (!original)
        *(void **)&original = dlsym(RTLD_NEXT, "SDL_GetModState");
    return original() & ~ANY_SHIFT;
}
#endif

/* Tells tools/capture.c that it's loaded: macOS skips it without a word if Hatari is signed for the
   hardened runtime. */
__attribute__((constructor)) static void loaded(void) { say("@R\n"); }
