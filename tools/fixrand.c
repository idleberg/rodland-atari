/* Loaded into Hatari (mise.toml): makes its random numbers the same in every run (ADR 0007). They
   reach the game, and Hatari seeds them from the clock. The system's libraries use rand too, mostly
   when there's a window, and must not take numbers from Hatari's sequence. */
#define _GNU_SOURCE /* dladdr and strcasestr */
#include <dlfcn.h>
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

#ifdef __APPLE__
/* A library's functions don't replace another one's by name on macOS. dyld reads this instead. */
__attribute__((used, section("__DATA,__interpose"))) static struct {
    int (*fixed)(void), (*original)(void);
} Rand = {fixed_rand, rand};
__attribute__((used, section("__DATA,__interpose"))) static struct {
    void (*fixed)(unsigned), (*original)(unsigned);
} Srand = {fixed_srand, srand};
#else
int rand(void) __attribute__((alias("fixed_rand"))); /* not a call, which would be the caller */
void srand(unsigned seed) __attribute__((alias("fixed_srand")));
#endif

/* Tells tools/capture.c that it's loaded: macOS skips it without a word if Hatari is signed for the
   hardened runtime. */
__attribute__((constructor)) static void loaded(void)
{
    if (write(2, "@R\n", 3) != 3)
        _exit(1);
}
