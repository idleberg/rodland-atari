/* The game in the shell, on the host that it's linked with (host.h): rodland ships, and
   rodland_dev, on the hybrid, never does. usage: rodland [the disk image] */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "host.h"
#include "shell.h"

int main(int argc, char **argv)
{
    char err[256];
    bool ok = shell_disk(argc > 1 ? argv[1] : NULL, NULL) && shell_open();
    if (ok) {
        host_init();
        while ((ok = host_run(Frame + 1, err, sizeof err)) && shell_frame())
            ;
        if (!ok)
            SDL_Log("rodland: %s", err);
    }
    shell_close();
    return !ok;
}
