/* The shell (ADR 0010), on SDL3. Cut down from the arcade port's. */
#include "shell.h"

#include <SDL3/SDL.h>

#include "audio.h"
#include "disk.h"
#include "host.h"
#include "inputlog.h"
#include "launcher.h"
#include "mem.h"
#include "net.h"
#include "sha256.h"
#include "video.h"

#define DEAD_ZONE 16384 /* of 32767: how far the left stick goes before it's a direction */
#define SAVE_AGAIN 100  /* frames from a save of the high scores that failed to the next try */
#define FRAME_NS (FRAME_CYCLES * SDL_NS_PER_SECOND / CPU_HZ)

static SDL_Window *Window;
static SDL_Renderer *Renderer;
static SDL_Texture *Screen;
static SDL_Gamepad *Pads[2];          /* the first and the second, or NULL */
static unsigned HeldOver[2];          /* what has been held on them since the launch screen */
static Uint64 Due;                    /* when the frame now running should have ended */
static ShellConfig Config;            /* as in the file, or as it should be */
static bool Swapped;                  /* the keyboard and the second pad play player 1 */
static char *ConfigFile;              /* or NULL: it isn't saved */
static bool Unsaved;                  /* the last try to save it has failed */
static char *HiscoresFile;            /* or NULL: they aren't saved */
static bool Replaying;                /* an input log, and it hasn't run out */
static bool HashAtEnd;                /* print_hash still has to */
static Net *Netplay;                  /* the connection of a network game, or NULL */
static unsigned Waits;                /* how often that has held up the game, */
static Uint64 Waited, LongestWait;    /* and for how many milliseconds */
static int SaveIn;                    /* frames until they can be, after a save that failed */
static uint8_t Hiscores[SECTOR_SIZE]; /* as they were last loaded or saved */

/* The Atari's codes for the keys where a PC or a Mac has them. Help and Undo are Page Up and Page
   Down on a keyboard without them. The cursor keys and Shift aren't here, because they're a
   joystick (joystick_key). */
static const uint8_t AtariKey[SDL_SCANCODE_COUNT] = {
    [SDL_SCANCODE_ESCAPE] = 0x01,
    [SDL_SCANCODE_1] = 0x02,
    [SDL_SCANCODE_2] = 0x03,
    [SDL_SCANCODE_3] = 0x04,
    [SDL_SCANCODE_4] = 0x05,
    [SDL_SCANCODE_5] = 0x06,
    [SDL_SCANCODE_6] = 0x07,
    [SDL_SCANCODE_7] = 0x08,
    [SDL_SCANCODE_8] = 0x09,
    [SDL_SCANCODE_9] = 0x0A,
    [SDL_SCANCODE_0] = 0x0B,
    [SDL_SCANCODE_MINUS] = 0x0C,
    [SDL_SCANCODE_EQUALS] = 0x0D,
    [SDL_SCANCODE_BACKSPACE] = 0x0E,
    [SDL_SCANCODE_TAB] = 0x0F,
    [SDL_SCANCODE_Q] = 0x10,
    [SDL_SCANCODE_W] = 0x11,
    [SDL_SCANCODE_E] = 0x12,
    [SDL_SCANCODE_R] = 0x13,
    [SDL_SCANCODE_T] = 0x14,
    [SDL_SCANCODE_Y] = 0x15,
    [SDL_SCANCODE_U] = 0x16,
    [SDL_SCANCODE_I] = 0x17,
    [SDL_SCANCODE_O] = 0x18,
    [SDL_SCANCODE_P] = 0x19,
    [SDL_SCANCODE_LEFTBRACKET] = 0x1A,
    [SDL_SCANCODE_RIGHTBRACKET] = 0x1B,
    [SDL_SCANCODE_RETURN] = 0x1C,
    [SDL_SCANCODE_LCTRL] = 0x1D,
    [SDL_SCANCODE_RCTRL] = 0x1D,
    [SDL_SCANCODE_A] = 0x1E,
    [SDL_SCANCODE_S] = 0x1F,
    [SDL_SCANCODE_D] = 0x20,
    [SDL_SCANCODE_F] = 0x21,
    [SDL_SCANCODE_G] = 0x22,
    [SDL_SCANCODE_H] = 0x23,
    [SDL_SCANCODE_J] = 0x24,
    [SDL_SCANCODE_K] = 0x25,
    [SDL_SCANCODE_L] = 0x26,
    [SDL_SCANCODE_SEMICOLON] = 0x27,
    [SDL_SCANCODE_APOSTROPHE] = 0x28,
    [SDL_SCANCODE_GRAVE] = 0x29,
    [SDL_SCANCODE_BACKSLASH] = 0x2B,
    [SDL_SCANCODE_Z] = 0x2C,
    [SDL_SCANCODE_X] = 0x2D,
    [SDL_SCANCODE_C] = 0x2E,
    [SDL_SCANCODE_V] = 0x2F,
    [SDL_SCANCODE_B] = 0x30,
    [SDL_SCANCODE_N] = 0x31,
    [SDL_SCANCODE_M] = 0x32,
    [SDL_SCANCODE_COMMA] = 0x33,
    [SDL_SCANCODE_PERIOD] = 0x34,
    [SDL_SCANCODE_SLASH] = 0x35,
    [SDL_SCANCODE_LALT] = 0x38,
    [SDL_SCANCODE_RALT] = 0x38,
    [SDL_SCANCODE_SPACE] = 0x39,
    [SDL_SCANCODE_CAPSLOCK] = 0x3A,
    [SDL_SCANCODE_F1] = 0x3B,
    [SDL_SCANCODE_F2] = 0x3C,
    [SDL_SCANCODE_F3] = 0x3D,
    [SDL_SCANCODE_F4] = 0x3E,
    [SDL_SCANCODE_F5] = 0x3F,
    [SDL_SCANCODE_F6] = 0x40,
    [SDL_SCANCODE_F7] = 0x41,
    [SDL_SCANCODE_F8] = 0x42,
    [SDL_SCANCODE_F9] = 0x43,
    [SDL_SCANCODE_F10] = 0x44,
    [SDL_SCANCODE_HOME] = 0x47,
    [SDL_SCANCODE_KP_MINUS] = 0x4A,
    [SDL_SCANCODE_KP_PLUS] = 0x4E,
    [SDL_SCANCODE_INSERT] = 0x52,
    [SDL_SCANCODE_DELETE] = 0x53,
    [SDL_SCANCODE_NONUSBACKSLASH] = 0x60,
    [SDL_SCANCODE_UNDO] = 0x61,
    [SDL_SCANCODE_PAGEDOWN] = 0x61,
    [SDL_SCANCODE_HELP] = 0x62,
    [SDL_SCANCODE_PAGEUP] = 0x62,
    [SDL_SCANCODE_KP_LEFTPAREN] = 0x63,
    [SDL_SCANCODE_KP_RIGHTPAREN] = 0x64,
    [SDL_SCANCODE_KP_DIVIDE] = 0x65,
    [SDL_SCANCODE_KP_MULTIPLY] = 0x66,
    [SDL_SCANCODE_KP_7] = 0x67,
    [SDL_SCANCODE_KP_8] = 0x68,
    [SDL_SCANCODE_KP_9] = 0x69,
    [SDL_SCANCODE_KP_4] = 0x6A,
    [SDL_SCANCODE_KP_5] = 0x6B,
    [SDL_SCANCODE_KP_6] = 0x6C,
    [SDL_SCANCODE_KP_1] = 0x6D,
    [SDL_SCANCODE_KP_2] = 0x6E,
    [SDL_SCANCODE_KP_3] = 0x6F,
    [SDL_SCANCODE_KP_0] = 0x70,
    [SDL_SCANCODE_KP_PERIOD] = 0x71,
    [SDL_SCANCODE_KP_ENTER] = 0x72,
};
#define KEY_UP 0x80

/* Codes that wait for their frame.
   ponytail: one a frame, so of keys pressed at once the second comes 20 ms late. On the Atari it's
   1.3 ms. A hook in the hybrid for the next one if that's ever felt. */
typedef struct {
    uint8_t codes[64];
    unsigned in, out;
} key_queue;
static key_queue Typed;  /* on this machine */
static key_queue Shared; /* in a network game, on either one. Both have the same */

static void put_key(key_queue *q, uint8_t code)
{
    if (code && q->in - q->out < sizeof q->codes)
        q->codes[q->in++ % sizeof q->codes] = code;
}

/* The next one, or 0 */
static uint8_t take_key(key_queue *q)
{
    return q->in == q->out ? 0 : q->codes[q->out++ % sizeof q->codes];
}

/* A byte of the joystick reply. Its bit 6 is always 0 there. Here it's the right Shift, because
   fire is held until both are up. */
enum { UP = 0x01, DOWN = 0x02, LEFT = 0x04, RIGHT = 0x08, FIRE_RSHIFT = 0x40, FIRE = 0x80 };
static unsigned JoyKeys; /* what the keyboard holds of it, */
static unsigned JoyTaps; /* and what was pressed since the last frame, if only for a moment */

bool shell_open(void)
{
    /* It's hidden until it's in fullscreen. If it opened there, leaving fullscreen would keep the
       display's size. */
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD) ||
        !SDL_CreateWindowAndRenderer("Rod-Land", 3 * SCREEN_W, 3 * SCREEN_H,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
                                         SDL_WINDOW_HIDDEN,
                                     &Window, &Renderer) ||
        !SDL_SetWindowMinimumSize(Window, SCREEN_W, SCREEN_H) ||
        !SDL_SetRenderLogicalPresentation(Renderer, SCREEN_W, SCREEN_H,
                                          SDL_LOGICAL_PRESENTATION_INTEGER_SCALE) ||
        !(Screen = SDL_CreateTexture(Renderer, SDL_PIXELFORMAT_XRGB8888,
                                     SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H)) ||
        !SDL_SetTextureScaleMode(Screen, SDL_SCALEMODE_NEAREST)) {
        SDL_Log("rodland: %s", SDL_GetError());
        return false;
    }
    SDL_SetRenderVSync(Renderer, 1); /* a renderer without it still plays */
    SDL_SetWindowFullscreen(Window, Config.fullscreen);
    SDL_ShowWindow(Window);
    return true;
}

/* A line, and more text below it, over the top of the picture. */
static void draw_message(const char *line, const char *more)
{
    enum {
        CHAR = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE,
        LINE = CHAR + 2,
        COLUMNS = SCREEN_W / CHAR - 2
    };
    int length = (int)SDL_strlen(more), lines = 1 + (length + COLUMNS - 1) / COLUMNS;
    SDL_FRect box = {0, 0, SCREEN_W, (float)(CHAR + lines * LINE + CHAR)};
    SDL_RenderFillRect(Renderer, &box);
    SDL_SetRenderDrawColor(Renderer, 255, 255, 255, 255);
    SDL_RenderDebugText(Renderer, CHAR, CHAR, line);
    for (int i = 1; i < lines; i++, more += COLUMNS)
        SDL_RenderDebugTextFormat(Renderer, CHAR, (float)(CHAR + i * LINE), "%.*s", COLUMNS, more);
    SDL_SetRenderDrawColor(Renderer, 0, 0, 0, 255);
}

/* The last picture that there was time for, and a message, unless line is NULL. */
static void present(const char *line, const char *more)
{
    SDL_RenderClear(Renderer);
    SDL_RenderTexture(Renderer, Screen, NULL, NULL);
    if (line)
        draw_message(line, more);
    SDL_RenderPresent(Renderer);
}

static void draw(const video_line picture[SCREEN_H])
{
    static uint32_t px[SCREEN_H][SCREEN_W];
    video_draw(picture, px);
    SDL_UpdateTexture(Screen, NULL, px, sizeof px[0]);
    present(NULL, NULL);
}

static void show(void)
{
    /* a frame behind, VSync is the brake: a display under 50 Hz. Drop one. */
    if (SDL_GetTicksNS() < Due + FRAME_NS)
        draw(Picture);
}

/* The audio device is the clock, or without one, SDL's timer (ADR 0010). */
static void pace(void)
{
    int audio = audio_wait();
    Uint64 now = SDL_GetTicksNS();
    Due += FRAME_NS;
    if (audio == AUDIO_NONE && now < Due)
        SDL_DelayPrecise(Due - now);
    else if (audio == AUDIO_WAITED || now > Due + 5 * FRAME_NS)
        Due = now; /* the device's time, or it stood still, as when the window is dragged: don't
                      rush to catch up */
}

/* Unplugged pads give up their place, and the others take what's free, in the order they
   connected. */
static void seat_pads(void)
{
    for (int p = 0; p < 2; p++)
        if (Pads[p] && !SDL_GamepadConnected(Pads[p])) {
            SDL_CloseGamepad(Pads[p]);
            Pads[p] = NULL;
        }
    int n = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&n);
    for (int i = 0; i < n; i++)
        for (int p = 0; p < 2 && !SDL_GetGamepadFromID(ids[i]); p++)
            if (!Pads[p])
                Pads[p] = SDL_OpenGamepad(ids[i]);
    SDL_free(ids);
}

static bool fullscreen(void) { return SDL_GetWindowFlags(Window) & SDL_WINDOW_FULLSCREEN; }
static void toggle_fullscreen(void) { SDL_SetWindowFullscreen(Window, !fullscreen()); }

/* The keys that are the shell's own. */
static bool toggles_fullscreen(const SDL_KeyboardEvent *k)
{
    return k->scancode == SDL_SCANCODE_F11 ||
           (k->scancode == SDL_SCANCODE_RETURN && k->mod & SDL_KMOD_ALT);
}

/* What a key is on the joystick, or 0. */
static unsigned joystick_key(SDL_Scancode k)
{
    switch (k) {
    case SDL_SCANCODE_UP:
        return UP;
    case SDL_SCANCODE_DOWN:
        return DOWN;
    case SDL_SCANCODE_LEFT:
        return LEFT;
    case SDL_SCANCODE_RIGHT:
        return RIGHT;
    case SDL_SCANCODE_LSHIFT:
        return FIRE;
    case SDL_SCANCODE_RSHIFT:
        return FIRE_RSHIFT;
    default:
        return 0;
    }
}

static void key_event(const SDL_KeyboardEvent *k)
{
    static bool pressed[SDL_SCANCODE_COUNT]; /* in the game */
    if (k->scancode >= SDL_SCANCODE_COUNT || (!k->down && !pressed[k->scancode]))
        return; /* it was pressed on the launch screen */
    pressed[k->scancode] = k->down;
    unsigned bit = joystick_key(k->scancode);
    JoyKeys = k->down ? JoyKeys | bit : JoyKeys & ~bit;
    JoyTaps |= k->down ? bit : 0;
    uint8_t code = AtariKey[k->scancode];
    put_key(&Typed, code && !k->down ? code | KEY_UP : code);
}

typedef enum { NOT_OURS, TAKEN, QUITS } outcome;

/* What the shell does with an event itself, on the launch screen as in the game. */
static outcome own_event(const SDL_Event *e)
{
    switch (e->type) {
    case SDL_EVENT_GAMEPAD_ADDED:
    case SDL_EVENT_GAMEPAD_REMOVED:
        seat_pads();
        return TAKEN;
    case SDL_EVENT_KEY_DOWN:
        if (e->key.repeat)
            return TAKEN;
        if (e->key.key == SDLK_Q && e->key.mod & SDL_KMOD_CTRL)
            return QUITS;
        if (!toggles_fullscreen(&e->key))
            return NOT_OURS;
        toggle_fullscreen();
        return TAKEN;
    case SDL_EVENT_QUIT:
        return QUITS;
    }
    return NOT_OURS;
}

/* False if the player has quit. */
static bool events(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        outcome what = own_event(&e);
        if (what == QUITS)
            return false;
        if (what == NOT_OURS && (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP))
            key_event(&e.key);
    }
    return true;
}

/* What a pad holds of the joystick. */
static unsigned held(SDL_Gamepad *pad)
{
    static const struct {
        SDL_GamepadButton button;
        uint8_t bit;
    } Buttons[] = {{SDL_GAMEPAD_BUTTON_DPAD_UP, UP},
                   {SDL_GAMEPAD_BUTTON_DPAD_DOWN, DOWN},
                   {SDL_GAMEPAD_BUTTON_DPAD_LEFT, LEFT},
                   {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, RIGHT},
                   {SDL_GAMEPAD_BUTTON_SOUTH, FIRE}};
    if (!pad)
        return 0;
    int x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
    int y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
    unsigned bits = (y < -DEAD_ZONE ? UP : 0) | (y > DEAD_ZONE ? DOWN : 0) |
                    (x < -DEAD_ZONE ? LEFT : 0) | (x > DEAD_ZONE ? RIGHT : 0);
    for (int i = 0; i < (int)SDL_arraysize(Buttons); i++)
        if (SDL_GetGamepadButton(pad, Buttons[i].button))
            bits |= Buttons[i].bit;
    return bits;
}

/* As held, for pad p, but what was pressed on the launch screen only counts once it has been
   let go. */
static unsigned held_in_game(int p)
{
    unsigned bits = held(Pads[p]);
    HeldOver[p] &= bits;
    return bits & ~HeldOver[p];
}

/* What's held on the pads now doesn't reach the game. */
static void hold_over(void)
{
    for (int p = 0; p < 2; p++)
        HeldOver[p] = held(Pads[p]);
}

/* The byte of the joystick reply for what's held, on whichever devices. */
static uint8_t joystick(unsigned bits)
{
    if (bits & FIRE_RSHIFT)
        bits = (bits | FIRE) & ~(unsigned)FIRE_RSHIFT;
    /* opposite directions are neither: the Atari's joystick can't do both */
    if ((bits & (UP | DOWN)) == (UP | DOWN))
        bits &= ~(unsigned)(UP | DOWN);
    if ((bits & (LEFT | RIGHT)) == (LEFT | RIGHT))
        bits &= ~(unsigned)(LEFT | RIGHT);
    return (uint8_t)bits;
}

/* The saved high scores over the disk image's, from the file in folder, which is where they're
   saved from now on. A file that can't be used is kept under another name, because the next save
   would replace it. */
static void load_hiscores(const char *folder)
{
    size_t size = 0;
    if (!folder || SDL_asprintf(&HiscoresFile, "%shiscores.dat", folder) < 0)
        SDL_Log("rodland: high scores won't be saved: %s", SDL_GetError());
    void *file = HiscoresFile ? SDL_LoadFile(HiscoresFile, &size) : NULL;
    uint8_t *sector = disk + HISCORE_SECTOR * SECTOR_SIZE;
    if (file && size == SECTOR_SIZE)
        SDL_memcpy(sector, file, size);
    else if (HiscoresFile && SDL_GetPathInfo(HiscoresFile, NULL)) {
        char *bad = NULL;
        bool kept =
            SDL_asprintf(&bad, "%s.bad", HiscoresFile) >= 0 && SDL_RenamePath(HiscoresFile, bad);
        SDL_Log("rodland: %s isn't a file of %u bytes that can be read: %s %s", HiscoresFile,
                SECTOR_SIZE, kept ? "it's now" : "can't rename it,", kept ? bad : SDL_GetError());
        SDL_free(bad);
    }
    SDL_free(file);
    SDL_memcpy(Hiscores, sector, SECTOR_SIZE);
}

/* If the game has written them. They go into a file of their own first, so one that's cut short
   leaves the last one whole. */
static void save_hiscores(void)
{
    const uint8_t *sector = disk + HISCORE_SECTOR * SECTOR_SIZE;
    char *part = NULL;
    if (!HiscoresFile || !SDL_memcmp(Hiscores, sector, SECTOR_SIZE))
        return;
    if (SaveIn) {
        SaveIn--;
        return;
    }
    if (SDL_asprintf(&part, "%s.part", HiscoresFile) >= 0 &&
        SDL_SaveFile(part, sector, SECTOR_SIZE) && SDL_RenamePath(part, HiscoresFile)) {
        SDL_memcpy(Hiscores, sector, SECTOR_SIZE);
    } else {
        SDL_Log("rodland: can't save the high scores: %s", SDL_GetError());
        SaveIn = SAVE_AGAIN;
    }
    SDL_free(part);
}

static void save_config(void)
{
    Unsaved = !config_save(ConfigFile, &Config);
    if (Unsaved)
        SDL_Log("rodland: can't save the config: %s", SDL_GetError());
}

/* The swap and the window as they are now, unless the file has them like that. */
static void save_options(void)
{
    SDL_SyncWindow(Window); /* macOS takes a moment to switch it */
    bool full = fullscreen();
    if (!Unsaved && Swapped == Config.swap && full == Config.fullscreen)
        return;
    Config.swap = Swapped;
    Config.fullscreen = full;
    save_config();
}

void shell_close(void)
{
    SaveIn = 0; /* the last try */
    save_hiscores();
    if (Screen) /* else there has been no window */
        save_options();
    Screen = NULL;
    SDL_Quit();
}

/* For --hash-at-end: once, where the log has run out or the game has stopped before that. */
static void print_hash(void)
{
    uint8_t sum[32];
    char hex[65];
    if (!HashAtEnd)
        return;
    HashAtEnd = false;
    sha256(ram, RAM_SIZE, sum);
    for (int i = 0; i < 32; i++)
        SDL_snprintf(hex + 2 * i, 3, "%02x", sum[i]);
    SDL_Log("rodland: frame %ld: memory %s", Frame, hex);
}

/* Sends this machine's inputs to the other one, and gives the game both players' for Frame. Waits
   for those if they aren't there yet. False if the player has quit, or the network game is over.
   ponytail: nothing answers the other one while the window's system holds up the program, as
   Windows does while it's dragged, and after 5 seconds it gives up. A thread for it if that ever
   happens. */
static bool network_frame(void)
{
    /* every device on this machine is its player's, whatever the swap */
    NetInput mine = {joystick(held_in_game(0) | held_in_game(1) | JoyKeys | JoyTaps),
                     take_key(&Typed)},
             both[2];
    JoyTaps = 0;
    if (Frame % NET_HASH_EVERY == 0)
        net_hash(Netplay, (uint32_t)Frame, ram, RAM_SIZE);
    net_send(Netplay, (uint32_t)Frame, mine);
    Uint64 from = SDL_GetTicks();
    bool quits = false, waits = false;
    while (net_pump(Netplay, SDL_GetTicks()),
           !net_over(Netplay) && !net_inputs(Netplay, (uint32_t)Frame, both)) {
        if ((quits = !events()))
            break;
        waits = true;
        if (SDL_GetTicks() - from > 100) /* not for a moment: it waits for VSync, and then the
                                            inputs do too */
            present(NULL, NULL);
        SDL_Delay(1);
    }
    if (waits) {
        Uint64 waited = SDL_GetTicks() - from;
        Waits++, Waited += waited;
        LongestWait = SDL_max(LongestWait, waited);
    }
    if (quits || net_over(Netplay))
        return false;
    for (int p = 0; p < 2; p++) {
        Joystick[!p] = both[p].joystick; /* player 1's is in port 1 */
        put_key(&Shared, both[p].key);
    }
    return true;
}

bool shell_frame(void)
{
    audio_frame(); /* before show, which waits for VSync */
    show();
    save_hiscores();
    pace(); /* before the inputs, so the next frame has the latest */
    if (!events())
        return false;
    if (Replaying && !(Replaying = replay_frame()))
        print_hash();
    if (Replaying) { /* and what's pressed meanwhile isn't for the game */
        Typed.out = Typed.in, JoyTaps = 0;
        return true;
    }
    if (Netplay) {
        if (!network_frame())
            return false;
    } else { /* player 1's is in port 1 */
        Joystick[!Swapped] = joystick(held_in_game(0));
        Joystick[Swapped] = joystick(held_in_game(1) | JoyKeys | JoyTaps);
        JoyTaps = 0;
    }
    uint8_t key = 0;
    if (!Key)
        Key = key = take_key(Netplay ? &Shared : &Typed);
    record_frame(key);
    return true;
}

/* The text without the spaces around it, in place. */
static char *trim(char *s)
{
    while (SDL_isspace(*s))
        s++;
    char *end = s + SDL_strlen(s);
    while (end > s && SDL_isspace(end[-1]))
        end--;
    *end = 0;
    return s;
}

ShellConfig config_load(const char *file)
{
    ShellConfig config = {NULL, false, false};
    char *text = SDL_LoadFile(file, NULL), *next;
    for (char *line = text; line; line = next) {
        if ((next = SDL_strchr(line, '\n')))
            *next++ = 0;
        char *value = SDL_strchr(line, '=');
        if (!value)
            continue;
        *value++ = 0;
        line = trim(line);
        value = trim(value);
        if (!SDL_strcmp(line, "disk") && *value) {
            SDL_free(config.disk);
            config.disk = SDL_strdup(value);
        } else if (!SDL_strcmp(line, "player1"))
            config.swap = !SDL_strcasecmp(value, "keyboard");
        else if (!SDL_strcmp(line, "fullscreen"))
            config.fullscreen = !SDL_strcasecmp(value, "on");
    }
    SDL_free(text);
    return config;
}

bool config_save(const char *file, const ShellConfig *config)
{
    char *text;
    int len =
        SDL_asprintf(&text, "%s%s%splayer1 = %s\nfullscreen = %s\n", config->disk ? "disk = " : "",
                     config->disk ? config->disk : "", config->disk ? "\n" : "",
                     config->swap ? "keyboard" : "gamepad", config->fullscreen ? "on" : "off");
    bool ok = len >= 0 && SDL_SaveFile(file, text, (size_t)len);
    if (len >= 0)
        SDL_free(text);
    return ok;
}

#define NEEDS_DISK "Rod-Land needs the game's disk image"

#define NO_NETPLAY "Rod-Land can't start the network game"

/* What the player has to know before there's a game */
static void tell(const char *title, const char *text)
{
    SDL_Log("rodland: %s", text);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, text, NULL);
}

/* A file that the player or the config named can't be "used" or "played": says why. */
static void complain(const char *title, const char *path, const char *what, const char *why)
{
    char *text;
    if (SDL_asprintf(&text, "%s can't be %s: %s", path, what, why) < 0)
        return;
    tell(title, text);
    SDL_free(text);
}

/* The folder for the config, the high scores and the input logs, for SDL_free, or NULL. */
static char *prefs(const ShellPlaces *places)
{
    return places && places->prefs ? SDL_strdup(places->prefs)
                                   : SDL_GetPrefPath("", "rodland-atari");
}

static SDL_AtomicInt Answered; /* the file dialog's answer is in Chosen */
static char *Chosen;

/* From any thread. */
static void SDLCALL file_chosen(void *userdata, const char *const *files, int filter)
{
    (void)userdata, (void)filter;
    if (!files)
        SDL_Log("rodland: no file dialog, so give the disk image on the command line: %s",
                SDL_GetError());
    Chosen = files && *files ? SDL_strdup(*files) : NULL;
    SDL_SetAtomicInt(&Answered, 1);
}

/* The file that the player picks, for SDL_free, or NULL if they cancel. */
static char *ask(void)
{
    static const SDL_DialogFileFilter filters[] = {{"Disk image (.stx)", "stx"}};
    SDL_Event e;
    SDL_SetAtomicInt(&Answered, 0);
    SDL_ShowOpenFileDialog(file_chosen, NULL, NULL, filters, SDL_arraysize(filters), NULL, false);
    while (!SDL_GetAtomicInt(&Answered)) /* it needs the events pumped */
        if (SDL_WaitEventTimeout(&e, 50) && e.type == SDL_EVENT_QUIT)
            return NULL;
    return Chosen;
}

/* False, with the reason in err, if the file at path isn't the disk image. It's only read: what the
   game writes stays in memory, but for the high scores, which have a file of their own. */
static bool load(const char *path, char *err, size_t errlen)
{
    size_t size;
    void *file = SDL_LoadFile(path, &size);
    bool ok = file && disk_load(file, size, err, errlen);
    if (!file)
        SDL_strlcpy(err, SDL_GetError(), errlen);
    SDL_free(file);
    return ok;
}

/* path, for SDL_free, as it can be used from any folder.
   ponytail: on Windows, \a and C:a stay as they are, so they're only found again from the same
   drive or folder. _wfullpath if that's ever missed. */
static char *absolute(const char *path)
{
#ifdef SDL_PLATFORM_WINDOWS
    bool whole = *path == '\\' || *path == '/' || SDL_strchr(path, ':');
#else
    bool whole = *path == '/';
#endif
    char *here = whole ? NULL : SDL_GetCurrentDirectory(), *full = NULL;
    if (here && SDL_asprintf(&full, "%s%s", here, path) < 0)
        full = NULL;
    SDL_free(here);
    return full ? full : SDL_strdup(path);
}

/* As load, for a file that the player or the config named: says why if it can't be used. */
static bool use(const char *path)
{
    char err[1024];
    bool ok = load(path, err, sizeof err);
    if (!ok)
        complain(NEEDS_DISK, path, "used", err);
    return ok;
}

/* As load, for rodland.stx in folder. Without one, which is usual, or if it can't be used, the
   search goes on. */
static bool use_copy(const char *folder)
{
    char err[1024], *path;
    if (!folder || SDL_asprintf(&path, "%srodland.stx", folder) < 0)
        return false;
    bool there = SDL_GetPathInfo(path, NULL), ok = there && load(path, err, sizeof err);
    if (there && !ok)
        SDL_Log("rodland: %s is passed over: %s", path, err);
    SDL_free(path);
    return ok;
}

bool shell_disk(const char *path, const ShellPlaces *places, bool hiscores)
{
    static const ShellPlaces Own = {NULL, NULL, NULL};
    if (!places)
        places = &Own;
    SDL_SetAppMetadata("Rod-Land", NULL, NULL);
    /* else Ctrl+C is an event too, and one that waits until the game asks for it */
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("rodland: %s", SDL_GetError());
        return false;
    }
    char *(*choose)(void) = places->choose ? places->choose : ask;
    char *pref = prefs(places);
    SDL_free(HiscoresFile);
    HiscoresFile = NULL; /* until there's a disk image */
    SaveIn = 0;
    SDL_free(ConfigFile);
    ConfigFile = NULL;
    if (pref && SDL_asprintf(&ConfigFile, "%sconfig.txt", pref) < 0)
        ConfigFile = NULL;
    SDL_free(Config.disk);
    Config = config_load(ConfigFile);
    Swapped = Config.swap;
    Unsaved = false;

    char *from = NULL;
    bool ok, remember = false;
    if (path) {
        from = absolute(path);
        ok = remember = use(from);
    } else if (!(ok = use_copy(places->program ? places->program : SDL_GetBasePath()))) {
        if (Config.disk)
            ok = use(Config.disk);
        else
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, NEEDS_DISK,
                                     "Choose the disk image, an .stx file.", NULL);
        while (!ok) {
            SDL_free(from);
            if (!(from = choose()))
                break;
            ok = remember = use(from);
        }
    }
    if (remember) {
        SDL_free(Config.disk);
        Config.disk = from;
        from = NULL;
        save_config();
    }
    if (ok && hiscores)
        load_hiscores(pref);
    SDL_free(pref);
    SDL_free(from);
    return ok;
}

/* What the player wants with e on the launch screen, if it's not for the shell itself. */
static launch launch_event(SDL_Event *e)
{
    outcome what = own_event(e);
    bool erases = e->type == SDL_EVENT_KEY_DOWN && e->key.key == SDLK_BACKSPACE;
    if (what == QUITS)
        return LAUNCH_QUIT;
    if (what == TAKEN && !erases) /* that goes on while it's held */
        return LAUNCH_NOTHING_YET;
    SDL_ConvertEventToRenderCoordinates(Renderer, e);
    launch wants = launcher_event(e);
    if (wants == LAUNCH_SWAP)
        Swapped = !Swapped;
    else if (wants == LAUNCH_FULLSCREEN)
        toggle_fullscreen();
    else
        return wants;
    return LAUNCH_NOTHING_YET;
}

/* Opens the connection for a network game, as the joiner if join isn't NULL. NULL, with the reason
   in err, if that can't be done.
   ponytail: looking up a name holds up the window. A thread for it if a slow DNS is ever felt. */
static Net *open_netplay(const char *join, uint16_t port, int delay, char *err, size_t errlen)
{
    /* The game loads whole sectors, so what's in the last one after its pack counts too. */
    const size_t sectors = (PACKS_END - PACKS_START + SECTOR_SIZE - 1) / SECTOR_SIZE;
    const uint8_t *hiscores = disk + HISCORE_SECTOR * SECTOR_SIZE;
    uint8_t packs[32];
    sha256(disk + PACKS_START, sectors * SECTOR_SIZE, packs);
    return join ? net_join(join, packs, err, errlen)
                : net_host(port, delay, packs, hiscores, err, errlen);
}

/* Until the two have found each other, or it's over, or the player wants something else, which it
   gives back. On the launch screen, that can be to go back. */
static launch wait_for_peer(Net *net, bool launching)
{
    SDL_Event e;
    launch wants = LAUNCH_NOTHING_YET;
    const char *says = net_is_host(net) ? "Waiting for the other player" : "Connecting to the host";
    bool redraw = !launching; /* that has drawn itself, and says it */
    if (launching)
        says = NULL;
    while (!wants && !net_over(net) && !net_connected(net)) {
        if (redraw) /* and no more than that: it waits for VSync, and a ping would too */
            present(says, "");
        redraw = false;
        while (!wants && SDL_PollEvent(&e)) {
            redraw |= e.type == SDL_EVENT_WINDOW_EXPOSED;
            if (launching)
                wants = launch_event(&e);
            else if (own_event(&e) == QUITS)
                wants = LAUNCH_QUIT;
        }
        net_pump(net, SDL_GetTicks());
        SDL_Delay(1);
    }
    return wants;
}

/* After START on the launch screen, which shows that it waits. PLAY, with the connection in net,
   once there's another player, and otherwise what the player wants instead, if anything. */
static launch launch_netplay(Net **net)
{
    char err[300];
    uint16_t port;
    int delay;
    const char *join = launcher_netplay(&port, &delay);
    Net *n = open_netplay(join, port, delay, err, sizeof err);
    launch wants = n ? wait_for_peer(n, true) : LAUNCH_NOTHING_YET;
    if (n && !wants && !net_over(n)) {
        *net = n;
        return LAUNCH_PLAY;
    }
    if (!wants) {
        SDL_Log("rodland: %s", n ? net_over(n) : err);
        launcher_fail(n ? net_over(n) : err);
    }
    if (n)
        net_close(n, NULL);
    return wants == LAUNCH_BACK ? LAUNCH_NOTHING_YET : wants;
}

bool shell_launch(Net **net)
{
    static video_line picture[SCREEN_H];
    launch wants = LAUNCH_NOTHING_YET;
    SDL_Event e;
    *net = NULL;
    launcher_start();
    for (;;) {
        if (launcher_takes_text() != SDL_TextInputActive(Window))
            launcher_takes_text() ? SDL_StartTextInput(Window) : SDL_StopTextInput(Window);
        launcher_draw(picture, Swapped, fullscreen());
        draw(picture);
        if (wants == LAUNCH_NETPLAY) {
            wants = launch_netplay(net);
            continue;
        }
        if (wants || !SDL_WaitEvent(&e))
            break;
        do {
            if (!wants)
                wants = launch_event(&e);
            else if (own_event(&e) == QUITS)
                wants = LAUNCH_QUIT;
        } while (wants != LAUNCH_NETPLAY && SDL_PollEvent(&e)); /* the rest is for the wait */
    }
    save_options();
    hold_over();
    return wants == LAUNCH_PLAY;
}

/* Once the two have found each other: both games start alike. */
static void start_netplay(void)
{
    hold_over();
    if (!net_is_host(Netplay)) { /* its own have been loaded if it comes from the launch screen */
        SDL_free(HiscoresFile);
        HiscoresFile = NULL;
    }
    SDL_memcpy(disk + HISCORE_SECTOR * SECTOR_SIZE, net_hiscores(Netplay), SECTOR_SIZE);
    int delay = net_delay(Netplay);
    uint32_t median, p95;
    if (net_ping(Netplay, &median, &p95))
        SDL_Log("rodland: netplay: ping %u ms (95%%: %u ms)", (unsigned)median, (unsigned)p95);
    SDL_Log("rodland: netplay: delay %d frames (%d ms)", delay, delay * NET_FRAME_MS);
    if (net_interface_up("awdl0")) /* only Macs have it */
        SDL_Log("rodland: netplay: AWDL, which is for AirDrop and Handoff, is on. Over Wi-Fi it "
                "can hold up the game: see \"Wi-Fi between Macs\" in the README");
}

/* A stop's log has a name of its own, so that no other game's replaces it. So have the logs of the
   two peers of a network game, which may be on one machine. */
static void save_log(const ShellPlaces *places, bool stopped)
{
    const char *side = !Netplay ? "" : net_is_host(Netplay) ? "host" : "join";
    char name[48] = "last-session.log", *folder = prefs(places), *path = NULL;
    SDL_Time now = 0;
    SDL_DateTime t = {0};
    if (stopped) {
        if (SDL_GetCurrentTime(&now))
            SDL_TimeToDateTime(now, &t, true);
        SDL_snprintf(name, sizeof name, "stop-%s%s%04d%02d%02d-%02d%02d%02d.log", side,
                     *side ? "-" : "", t.year, t.month, t.day, t.hour, t.minute, t.second);
    } else if (*side)
        SDL_snprintf(name, sizeof name, "net-%s.log", side);
    if (folder && SDL_asprintf(&path, "%s%s", folder, name) >= 0 && record_save(path))
        SDL_Log("rodland: the game's input log is %s", path);
    else
        SDL_Log("rodland: can't save the game's input log: %s", SDL_GetError());
    SDL_free(path);
    SDL_free(folder);
}

/* Ends the network game for the other player too. why is NULL if this one has quit. */
static void leave(const char *why)
{
    net_close(Netplay, why);
    Netplay = NULL;
}

bool shell_play(const char *log, bool hash_at_end, Net *net, const ShellPlaces *places)
{
    char err[1024];
    bool ok;
    Replaying = log;
    HashAtEnd = hash_at_end;
    Netplay = net;
    Waits = 0, Waited = LongestWait = 0;
    SDL_zero(Shared);
    if (net) {
        draw(Picture); /* black, because nothing has run yet */
        bool quits = wait_for_peer(net, false) == LAUNCH_QUIT;
        ok = !net_over(net);
        if (!ok)
            tell(NO_NETPLAY, net_over(net));
        if (quits || !ok) {
            leave(NULL);
            return ok;
        }
        start_netplay();
    }
    if (!log)
        record_start();
    else if (!replay_start(log, err, sizeof err)) {
        complain("Rod-Land can't play this input log", log, "played", err);
        return false;
    }
    audio_open();
    Due = SDL_GetTicksNS();
    host_init();
    while ((ok = host_run(Frame + 1, err, sizeof err)) && shell_frame())
        ;
    if (ok && net && net_over(net)) {
        SDL_strlcpy(err, net_over(net), sizeof err);
        ok = false;
    }
    if (!ok) {
        SDL_Log("rodland: %s", err);
        print_hash();
    }
    if (!log)
        save_log(places, !ok);
    if (net) {
        SDL_Log("rodland: netplay: waits for the other player: %u, %u ms in all, %u ms at most",
                Waits, (unsigned)Waited, (unsigned)LongestWait);
        leave(ok ? NULL : err);
    }
    if (!ok)
        do {
            present("The game has stopped:", err);
            SDL_Delay(20);
        } while (events()); /* the sound ends by itself, with what's queued */
    return ok;
}

static bool is_number(const char *s)
{
    size_t digits = 0;
    while (SDL_isdigit(s[digits]))
        digits++;
    return digits && !s[digits];
}

int shell_main(int argc, char **argv, const ShellPlaces *places)
{
    const char *image = NULL, *log = NULL, *join = NULL;
    bool hash_at_end = false, hiscores = true, netplay_host = false, wrong = false;
    long port = NET_PORT, delay = NET_AUTO_DELAY;
    Net *net = NULL;
    char err[300];
    for (int i = 1; i < argc; i++)
        if (!SDL_strcmp(argv[i], "--log") && !log && i + 1 < argc && *argv[i + 1] != '-')
            log = argv[++i];
        else if (!SDL_strcmp(argv[i], "--hash-at-end"))
            hash_at_end = true;
        else if (!SDL_strcmp(argv[i], "--no-hiscores"))
            hiscores = false;
        else if (!SDL_strcmp(argv[i], "--host") && !netplay_host) {
            netplay_host = true;
            if (i + 1 < argc && is_number(argv[i + 1]))
                port = SDL_strtol(argv[++i], NULL, 10);
        } else if (!SDL_strcmp(argv[i], "--delay") && delay == NET_AUTO_DELAY && i + 1 < argc &&
                   is_number(argv[i + 1]))
            delay = SDL_strtol(argv[++i], NULL, 10);
        else if (!SDL_strcmp(argv[i], "--join") && !join && i + 1 < argc && *argv[i + 1] != '-')
            join = argv[++i];
        else if (*argv[i] != '-' && !image)
            image = argv[i];
        else
            wrong = true;
    wrong |= port < 1 || port > 65535 || delay > NET_MAX_DELAY;
    wrong |=
        (log && netplay_host) || (log && join) || (netplay_host && join); /* just one of these */
    wrong |=
        (hash_at_end && !log) || (delay != NET_AUTO_DELAY && !netplay_host) || (!hiscores && join);
    if (wrong) {
        SDL_Log(
            "usage: rodland [--log <input log> [--hash-at-end]] [--no-hiscores] [<disk image>]\n"
            "       rodland --host [<port>] [--delay <frames>] [--no-hiscores] [<disk image>]\n"
            "       rodland --join <address>[:<port>] [<disk image>]\n"
            "       rodland --join [<ipv6>]:<port> [<disk image>]");
        return 2;
    }
    bool ok = shell_disk(image, places, hiscores && !log && !join) && shell_open();
    if (ok && (netplay_host || join) &&
        !(net = open_netplay(join, (uint16_t)port, (int)delay, err, sizeof err))) {
        tell(NO_NETPLAY, err);
        ok = false;
    }
    if (ok && (log || net || shell_launch(&net)))
        ok = shell_play(log, hash_at_end, net, places);
    shell_close();
    return !ok;
}
