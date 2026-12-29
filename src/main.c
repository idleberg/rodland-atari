/* The game in a window, which is still empty. Escape or closing it quits. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

/* the Atari's low resolution */
#define SCREEN_W 320
#define SCREEN_H 200

int main(int argc, char **argv)
{
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Event event;
    (void)argc;
    (void)argv;
    SDL_SetAppMetadata("Rod-Land", NULL, NULL);
    /* else Ctrl+C is an event too, and one that doesn't wake SDL_WaitEvent */
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    if (!SDL_Init(SDL_INIT_VIDEO) ||
        !SDL_CreateWindowAndRenderer("Rod-Land", 3 * SCREEN_W, 3 * SCREEN_H, 0, &window,
                                     &renderer)) {
        SDL_Log("rodland: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    while (SDL_WaitEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT ||
            (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE))
            break;
        SDL_RenderClear(renderer); /* Wayland shows no window before its first picture */
        SDL_RenderPresent(renderer);
    }
    SDL_Quit();
    return 0;
}
