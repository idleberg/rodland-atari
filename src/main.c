/* The game in the shell, on the host that it's linked with (host.h): rodland ships, and
   rodland_dev, on the hybrid, never does. shell.h has the usage. */
#include <SDL3/SDL_main.h>

#include "shell.h"

int main(int argc, char **argv) { return shell_main(argc, argv, NULL); }
