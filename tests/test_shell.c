/* The shell, headless: SDL's dummy drivers and virtual gamepads. From the arcade port's.
   test_shell data plays the game itself through it. It exits with 77 without RODLAND_DISK. */
#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "disk.h"
#include "host.h"
#include "mem.h"
#include "sha256.h"
#include "shell.h"

#define UP 0x01
#define DOWN 0x02
#define LEFT 0x04
#define RIGHT 0x08
#define FIRE 0x80

/* Before each shell_open: SDL_Quit clears the hints. */
static void headless(const char *audio_driver)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software"); /* it keeps the picture it presented */
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, audio_driver);
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    /* the virtual pads alone, not the developer's own */
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, "0x1234/0x5678");
}

/* A virtual gamepad, as if plugged in now. */
static SDL_Joystick *plug_in(void)
{
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.vendor_id = 0x1234;
    desc.product_id = 0x5678;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    SDL_Joystick *pad = SDL_OpenJoystick(SDL_AttachVirtualJoystick(&desc));
    assert(pad);
    return pad;
}

static void unplug(SDL_Joystick *pad)
{
    assert(SDL_DetachVirtualJoystick(SDL_GetJoystickID(pad)));
    SDL_CloseJoystick(pad);
}

static void button(SDL_Joystick *pad, SDL_GamepadButton b, bool down)
{
    assert(SDL_SetJoystickVirtualButton(pad, b, down));
}

/* What the two players' joysticks have after the next frame. Player 1's is in port 1. */
static void expect(unsigned player1, unsigned player2)
{
    assert(shell_frame());
    SDL_Log("port 1 %02X, port 0 %02X", Joystick[1], Joystick[0]);
    assert(Joystick[1] == player1 && Joystick[0] == player2);
}

static void test_two_pads_are_the_two_joysticks(void)
{
    static const struct {
        SDL_GamepadButton button;
        unsigned bits;
    } Buttons[] = {
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, RIGHT}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, LEFT},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, UP},       {SDL_GAMEPAD_BUTTON_DPAD_DOWN, DOWN},
        {SDL_GAMEPAD_BUTTON_SOUTH, FIRE},
    };
    expect(0, 0);
    SDL_Joystick *a = plug_in(), *b = plug_in();
    for (int i = 0; i < (int)SDL_arraysize(Buttons); i++) {
        button(a, Buttons[i].button, true);
        expect(Buttons[i].bits, 0);
        button(a, Buttons[i].button, false);
        button(b, Buttons[i].button, true);
        expect(0, Buttons[i].bits);
        button(b, Buttons[i].button, false);
    }
    unplug(a);
    unplug(b);
    expect(0, 0);
}

static void test_the_stick_moves_past_its_dead_zone(void)
{
    static const struct {
        Sint16 x, y;
        unsigned bits;
    } Stick[] = {
        {32767, 0, RIGHT}, {-32768, 0, LEFT},           {0, -32768, UP},
        {0, 32767, DOWN},  {23170, -23170, RIGHT | UP}, /* a full diagonal */
        {4000, -4000, 0},                               /* a worn stick at rest */
    };
    SDL_Joystick *a = plug_in();
    for (int i = 0; i < (int)SDL_arraysize(Stick); i++) {
        assert(SDL_SetJoystickVirtualAxis(a, SDL_GAMEPAD_AXIS_LEFTX, Stick[i].x));
        assert(SDL_SetJoystickVirtualAxis(a, SDL_GAMEPAD_AXIS_LEFTY, Stick[i].y));
        expect(Stick[i].bits, 0);
    }
    unplug(a);
}

/* The Atari's joystick can't be pushed both ways at once, but the stick and the D-pad can. */
static void test_opposite_directions_are_neither(void)
{
    SDL_Joystick *a = plug_in();
    assert(SDL_SetJoystickVirtualAxis(a, SDL_GAMEPAD_AXIS_LEFTX, -32768));
    button(a, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true);
    button(a, SDL_GAMEPAD_BUTTON_DPAD_UP, true);
    expect(UP, 0);
    button(a, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
    expect(0, 0);
    unplug(a);
}

static void test_a_waiting_pad_takes_the_free_player(void)
{
    SDL_Joystick *a = plug_in(), *b = plug_in(), *c = plug_in();
    button(b, SDL_GAMEPAD_BUTTON_SOUTH, true);
    button(c, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
    expect(0, FIRE);
    unplug(a);
    expect(LEFT, FIRE); /* c is player 1, b stays player 2 */
    unplug(b);
    unplug(c);
    expect(0, 0);
}

static void press(SDL_Scancode k, SDL_Keymod mod, bool repeat)
{
    SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN,
                           .scancode = k,
                           .key = SDL_GetKeyFromScancode(k, 0, true),
                           .mod = mod,
                           .down = true,
                           .repeat = repeat}};
    assert(SDL_PushEvent(&e));
}

static void release(SDL_Scancode k)
{
    SDL_Event e = {.key = {.type = SDL_EVENT_KEY_UP, .scancode = k}};
    assert(SDL_PushEvent(&e));
}

static void quit(void)
{
    SDL_Event e = {.type = SDL_EVENT_QUIT};
    assert(SDL_PushEvent(&e));
}

/* The code that the game gets in the next frame, or 0. */
static unsigned next_key(void)
{
    assert(shell_frame());
    unsigned key = Key;
    Key = 0; /* as the hybrid does once it's in */
    return key;
}

/* By the Atari's own table of its keys. */
static void test_the_keyboard_is_the_ataris(void)
{
    static const struct {
        SDL_Scancode key;
        unsigned code;
    } Keys[] = {
        {SDL_SCANCODE_P, 0x19},      {SDL_SCANCODE_M, 0x32},      {SDL_SCANCODE_SPACE, 0x39},
        {SDL_SCANCODE_F10, 0x44},    {SDL_SCANCODE_DELETE, 0x53}, {SDL_SCANCODE_KP_ENTER, 0x72},
        {SDL_SCANCODE_HELP, 0x62},   {SDL_SCANCODE_PAGEUP, 0x62}, {SDL_SCANCODE_RETURN, 0x1C},
        {SDL_SCANCODE_ESCAPE, 0x01}, /* the game's key to give up, so it doesn't quit */
    };
    for (int i = 0; i < (int)SDL_arraysize(Keys); i++) {
        press(Keys[i].key, 0, false);
        assert(next_key() == Keys[i].code);
        press(Keys[i].key, 0, true);
        assert(next_key() == 0);
        release(Keys[i].key);
        assert(next_key() == (Keys[i].code | 0x80));
    }
    press(SDL_SCANCODE_F12, 0, false); /* the Atari hasn't got one */
    assert(next_key() == 0);
}

/* The keyboard controller sends one byte after the other, and none may get lost. */
static void test_keys_pressed_together_come_one_by_one(void)
{
    press(SDL_SCANCODE_P, 0, false);
    press(SDL_SCANCODE_M, 0, false);
    release(SDL_SCANCODE_P);
    assert(shell_frame() && Key == 0x19);
    assert(shell_frame() && Key == 0x19); /* the game hasn't taken it yet */
    Key = 0;
    assert(next_key() == 0x32);
    assert(next_key() == 0x99);
    assert(next_key() == 0);
    release(SDL_SCANCODE_M);
    assert(next_key() == 0xB2);
}

static void test_the_cursor_keys_and_shift_are_player_2s_joystick(void)
{
    static const struct {
        SDL_Scancode key;
        unsigned bits;
    } Keys[] = {
        {SDL_SCANCODE_LEFT, LEFT}, {SDL_SCANCODE_RIGHT, RIGHT}, {SDL_SCANCODE_UP, UP},
        {SDL_SCANCODE_DOWN, DOWN}, {SDL_SCANCODE_LSHIFT, FIRE}, {SDL_SCANCODE_RSHIFT, FIRE},
    };
    for (int i = 0; i < (int)SDL_arraysize(Keys); i++) {
        press(Keys[i].key, 0, false);
        expect(0, Keys[i].bits);
        press(Keys[i].key, 0, true);
        expect(0, Keys[i].bits);
        release(Keys[i].key);
        expect(0, 0);
        assert(Key == 0); /* and the game gets no code for it */
    }
}

static void test_keys_of_the_joystick_pressed_together_arrive_together(void)
{
    press(SDL_SCANCODE_UP, 0, false);
    press(SDL_SCANCODE_RIGHT, 0, false);
    press(SDL_SCANCODE_LSHIFT, 0, false);
    expect(0, UP | RIGHT | FIRE);
    press(SDL_SCANCODE_RSHIFT, 0, false);
    release(SDL_SCANCODE_LSHIFT);
    expect(0, UP | RIGHT | FIRE); /* the other Shift still holds it */
    release(SDL_SCANCODE_RSHIFT);
    expect(0, UP | RIGHT);
    press(SDL_SCANCODE_LEFT, 0, false);
    expect(0, UP); /* opposite directions are neither */
    press(SDL_SCANCODE_DOWN, 0, false);
    expect(0, 0);
    release(SDL_SCANCODE_UP);
    release(SDL_SCANCODE_RIGHT);
    expect(0, DOWN | LEFT);
    release(SDL_SCANCODE_DOWN);
    release(SDL_SCANCODE_LEFT);
    expect(0, 0);
}

/* As after a frame that took long. */
static void test_a_key_that_is_up_again_by_the_next_frame_still_counts(void)
{
    press(SDL_SCANCODE_LSHIFT, 0, false);
    release(SDL_SCANCODE_LSHIFT);
    expect(0, FIRE);
    expect(0, 0);
}

static void test_the_second_pad_and_the_keys_play_together(void)
{
    SDL_Joystick *a = plug_in(), *b = plug_in();
    button(a, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
    button(b, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
    press(SDL_SCANCODE_UP, 0, false);
    press(SDL_SCANCODE_LSHIFT, 0, false);
    expect(DOWN, UP | LEFT | FIRE);
    press(SDL_SCANCODE_RIGHT, 0, false);
    expect(DOWN, UP | FIRE); /* against the pad's left */
    release(SDL_SCANCODE_RIGHT);
    release(SDL_SCANCODE_UP);
    release(SDL_SCANCODE_LSHIFT);
    expect(DOWN, LEFT);
    unplug(a);
    unplug(b);
    expect(0, 0);
}

static bool fullscreen(void)
{
    SDL_Window **windows = SDL_GetWindows(NULL);
    bool on = SDL_GetWindowFlags(windows[0]) & SDL_WINDOW_FULLSCREEN;
    SDL_free(windows);
    return on;
}

static void test_f11_and_alt_enter_are_the_shells(void)
{
    press(SDL_SCANCODE_F11, 0, false);
    assert(next_key() == 0 && fullscreen());
    press(SDL_SCANCODE_RETURN, SDL_KMOD_LALT, false);
    assert(next_key() == 0 && !fullscreen());
    press(SDL_SCANCODE_RETURN, 0, false);
    assert(next_key() == 0x1C && !fullscreen());
}

static void test_closing_the_window_and_ctrl_q_quit(void)
{
    quit();
    assert(!shell_frame());
    assert(shell_frame()); /* SDL has left a mark in its queue, where that frame's events end */
    press(SDL_SCANCODE_Q, SDL_KMOD_RCTRL, false);
    assert(!shell_frame());
    assert(shell_frame());
    press(SDL_SCANCODE_Q, 0, false);
    assert(next_key() == 0x10); /* without Ctrl, it's the game's */
    release(SDL_SCANCODE_Q);
    assert(next_key() == 0x90);
}

/* A picture with colour 1 on its first line and 0 below, red and blue, 3 times as large. */
static void test_the_window_shows_the_picture(void)
{
    memset(Picture, 0, sizeof Picture);
    for (int y = 0; y < SCREEN_H; y++)
        memcpy(Picture[y].palette, "\x00\x0F\x0F\x00", 4);
    for (int x = 0; x < SCREEN_W / 2; x += 8)
        memcpy(Picture[0].planes + x, "\xFF\xFF", 2);
    assert(shell_frame());
    SDL_Window **windows = SDL_GetWindows(NULL);
    SDL_Surface *s = SDL_RenderReadPixels(SDL_GetRenderer(windows[0]), NULL);
    Uint8 r, g, b, a;
    assert(s && s->w == 3 * SCREEN_W && s->h == 3 * SCREEN_H);
    assert(SDL_ReadSurfacePixel(s, 3 * SCREEN_W - 1, 2, &r, &g, &b, &a));
    assert(r == 255 && g == 0 && b == 0);
    assert(SDL_ReadSurfacePixel(s, 0, 3, &r, &g, &b, &a));
    assert(r == 0 && g == 0 && b == 255);
    SDL_DestroySurface(s);
    SDL_free(windows);
}

/* A frame's 160,256 cycles at 8,021,247 Hz are 19.979 ms. Only the floor is exact: a busy machine
   can always be later. */
static void test_a_frame_takes_its_time(void)
{
    for (int i = 0; i < 10; i++, Clock += FRAME_CYCLES) /* until enough is queued to wait for */
        assert(shell_frame());
    Uint64 t0 = SDL_GetTicksNS();
    for (int i = 0; i < 50; i++, Clock += FRAME_CYCLES)
        assert(shell_frame());
    double ms = (double)(SDL_GetTicksNS() - t0) / 1e6;
    SDL_Log("50 frames took %.1f ms", ms);
    assert(ms > 48 * 19.979 && ms < 100 * 19.979);
}

static void test_the_config_keeps_the_disk_images_path(void)
{
    static const char File[] = "test_config.txt";
    static const char *const Paths[] = {"/disks/Rod-Land #1 = a.stx", "C:\\Spiele\\Rod-Länd.stx"};
    SDL_RemovePath(File);
    assert(!config_disk(File));
    for (int i = 0; i < 2; i++) {
        assert(config_save_disk(File, Paths[i]));
        char *path = config_disk(File);
        assert(path && strcmp(path, Paths[i]) == 0);
        SDL_free(path);
    }
    static const char Edited[] = "# disk = /not/this\r\ndisks = no\r\n  disk=/this one \r\nx = y";
    assert(SDL_SaveFile(File, Edited, sizeof Edited - 1));
    char *path = config_disk(File);
    assert(path && strcmp(path, "/this one") == 0);
    SDL_free(path);
    SDL_RemovePath(File);
}

#define FOLDER "test_shell_files/" /* and not the developer's own config and high scores */
#define CONFIG FOLDER "config.txt"
#define HISCORES FOLDER "hiscores.dat"
#define PROGRAM FOLDER "program/" /* as if the program were there */
#define BESIDE PROGRAM "rodland.stx"
#define BAD FOLDER "bad.stx"

static const char *Image; /* RODLAND_DISK, or NULL */
static const char *Pick;  /* what the player picks when they're next asked, or NULL: they cancel */
static int Asked;         /* how often they were */
static char Said[4096];   /* what the shell has logged */

static char *pick(void)
{
    const char *path = Pick;
    Asked++;
    Pick = NULL;
    return path ? SDL_strdup(path) : NULL;
}

static const ShellPlaces Places = {FOLDER, PROGRAM, pick};

#define STOP "there's no task and no handler at $000000"

static void SDLCALL note(void *userdata, int category, SDL_LogPriority priority, const char *text)
{
    if (strstr(text, "a gap in the sound")) /* in_a_hurry */
        return;
    SDL_strlcat(Said, text, sizeof Said);
    if (strstr(text, STOP)) /* the player closes the window, after having seen it */
        quit();
    SDL_GetDefaultLogOutputFunction()(userdata, category, priority, text);
}

/* Looks for the disk image, with path on the command line or NULL. */
static bool find(const char *path)
{
    Asked = 0;
    Said[0] = 0;
    SDL_SetLogOutputFunction(note, NULL);
    bool ok = shell_disk(path, &Places, true);
    SDL_SetLogOutputFunction(SDL_GetDefaultLogOutputFunction(), NULL);
    return ok;
}

static bool remembered(const char *path)
{
    char *was = config_disk(CONFIG);
    bool same = path ? was && !strcmp(was, path) : !was;
    SDL_free(was);
    return same;
}

/* path from the root on, for SDL_free. */
static char *whole(const char *path)
{
    char *here = SDL_GetCurrentDirectory(), *full;
    assert(here && SDL_asprintf(&full, "%s%s", here, path) >= 0);
    SDL_free(here);
    return full;
}

static void nowhere(void)
{
    assert(SDL_RemovePath(CONFIG) && SDL_RemovePath(BESIDE));
    assert(SDL_SaveFile(BAD, "no disk", 7));
}

static void test_a_bad_file_on_the_command_line_is_an_error(void)
{
    char *bad = whole(BAD);
    nowhere();
    assert(config_save_disk(CONFIG, "/remembered.stx"));
    assert(!find(BAD) && !Asked);
    assert(strstr(Said, bad) && strstr(Said, "not a .stx disk image"));
    SDL_free(bad);
    assert(!find(FOLDER "missing.stx") && !Asked);
    assert(strstr(Said, FOLDER "missing.stx can't be used"));
    assert(remembered("/remembered.stx"));
}

static void test_with_no_file_anywhere_the_player_is_asked(void)
{
    nowhere();
    assert(!find(NULL) && Asked == 1 && !*Said); /* they cancel */
    assert(remembered(NULL));
}

static void test_a_file_that_cant_be_used_leads_to_the_next_place(void)
{
    nowhere();
    assert(SDL_SaveFile(BESIDE, "no disk", 7));
    assert(config_save_disk(CONFIG, "/remembered.stx"));
    Pick = BAD;
    assert(!find(NULL) && Asked == 2); /* again after the bad one, and then they cancel */
    const char *beside = strstr(Said, BESIDE), *config = strstr(Said, "/remembered.stx");
    assert(beside && config && beside < config && config < strstr(Said, BAD));
    assert(remembered("/remembered.stx"));
}

/* Each place in turn, from the last one up, with the ones after it there too or broken.
   RODLAND_DISK is set all along, and the shell takes no notice. */
static void test_the_first_place_with_the_disk_image_wins(void)
{
    nowhere();
    Pick = Image;
    assert(find(NULL) && Asked == 1 && remembered(Image));
    assert(find(NULL) && !Asked && remembered(Image));
    assert(SDL_SaveFile(BESIDE, "no disk", 7));
    assert(find(NULL) && !Asked && strstr(Said, BESIDE)); /* passed over */

    assert(config_save_disk(CONFIG, "/remembered.stx"));
    assert(SDL_CopyFile(Image, BESIDE));
    assert(find(NULL) && !Asked && !*Said);
    assert(remembered("/remembered.stx")); /* and not the copy */

    assert(SDL_SaveFile(BESIDE, "no disk", 7));
    assert(find(Image) && !Asked && !*Said && remembered(Image));
    nowhere();
}

static void test_a_relative_path_is_remembered_as_an_absolute_one(void)
{
    char *copy = whole(FOLDER "copy.stx");
    nowhere();
    assert(SDL_CopyFile(Image, FOLDER "copy.stx"));
    assert(find(FOLDER "copy.stx") && remembered(copy));
    assert(find(NULL) && !Asked);
    SDL_free(copy);
    SDL_RemovePath(FOLDER "copy.stx");
    nowhere();
}

/* --- Whole games in an empty memory, which needs no disk image: it goes on loading. --- */

#define SESSION FOLDER "last-session.log"

static SDL_Renderer *renderer(void)
{
    SDL_Window **windows = SDL_GetWindows(NULL);
    SDL_Renderer *r = SDL_GetRenderer(windows[0]);
    SDL_free(windows);
    return r;
}

static void (*Player)(
    void); /* called at the start of each frame: what it presses is there for it */

/* For VblHook. Neither the sound nor VSync has the game wait, so it runs as fast as it can. */
static void start_frame(void)
{
    if (Frame == 1)
        SDL_SetRenderVSync(renderer(), 0);
    Player();
}

static void in_a_hurry(void (*player)(void))
{
    headless("dummy");
    SDL_SetHint(SDL_HINT_AUDIO_DUMMY_TIMESCALE, "0"); /* the device takes all at once */
    Player = player;
    VblHook = start_frame;
    Said[0] = 0;
    SDL_SetLogOutputFunction(note, NULL);
}

static void game_over(void)
{
    VblHook = NULL;
    SDL_SetLogOutputFunction(SDL_GetDefaultLogOutputFunction(), NULL);
}

/* Plays a game, or log if it isn't NULL, with the hash. The window is still open afterwards. */
static bool play_empty(void (*player)(void), const char *log)
{
    in_a_hurry(player);
    memset(ram, 0, RAM_SIZE);
    assert(shell_open());
    bool ok = shell_play(log, log != NULL, &Places);
    game_over();
    return ok;
}

/* Whether the shell has printed this frame with a hash of the memory as it is now. */
static bool printed_hash(long frame, const uint8_t hash[32])
{
    char line[128];
    int n = SDL_snprintf(line, sizeof line, "rodland: frame %ld: memory ", frame);
    for (int i = 0; i < 32; i++)
        n += SDL_snprintf(line + n, sizeof line - (size_t)n, "%02x", hash[i]);
    return strstr(Said, line);
}

static bool file_is(const char *path, const char *text)
{
    char *file = SDL_LoadFile(path, NULL);
    bool same = file && !strcmp(file, text);
    SDL_Log("%s: %s", path, file ? file : SDL_GetError());
    SDL_free(file);
    return same;
}

#define GAME                                                                                       \
    "# The input log of a game in the port, in the format of tools/capture.c\n"                    \
    "KEY 20 19\nKEY 24 99\nJOY 30 80 00\nJOY 33 82 00\nJOY 40 00 00\nEND 100\n"

static void a_game(void)
{
    switch (Frame) {
    case 20:
        press(SDL_SCANCODE_P, 0, false);
        break;
    case 24:
        release(SDL_SCANCODE_P);
        break;
    case 30:
        press(SDL_SCANCODE_LSHIFT, 0, false);
        break;
    case 33:
        press(SDL_SCANCODE_DOWN, 0, false);
        break;
    case 40:
        release(SDL_SCANCODE_DOWN);
        release(SDL_SCANCODE_LSHIFT);
        break;
    case 100:
        quit();
    }
}

static void test_a_game_is_written_down(void)
{
    assert(play_empty(a_game, NULL));
    shell_close();
    assert(file_is(SESSION, GAME));
}

static void nobody(void)
{
    if (Frame == 110)
        quit();
}

static void test_a_replay_has_the_games_memory(void)
{
    uint8_t played[32];
    play_empty(a_game, NULL);
    sha256(ram, RAM_SIZE, played);
    shell_close();
    assert(play_empty(nobody, SESSION));
    shell_close();
    assert(printed_hash(100, played));

    /* and it's the inputs that make it so */
    assert(SDL_SaveFile(FOLDER "other.log", "KEY 20 32\nEND 100\n", 19));
    assert(play_empty(nobody, FOLDER "other.log"));
    shell_close();
    assert(strstr(Said, "frame 100: memory ") && !printed_hash(100, played));
}

/* The game's bit for M, while it's held */
#define M_HELD (rd8(0x124CA + 6) & 4)

/* Presses keys all along while the log is played, and then some for the game. */
static void an_impatient_player(void)
{
    static const SDL_Scancode keys[] = {SDL_SCANCODE_M, SDL_SCANCODE_LSHIFT};
    bool down = Frame % 2 || Frame == 101;
    for (int i = 0; i < 2 && (Frame < 99 || Frame == 101 || Frame == 102); i++)
        down ? press(keys[i], 0, false) : release(keys[i]);
    if (Frame == 101)
        assert(!M_HELD && !Joystick[0]); /* nothing of it has waited for the end */
    if (Frame == 102)
        assert(M_HELD && Joystick[0] == FIRE);
    if (Frame == 110)
        quit();
}

static void test_the_player_takes_over_when_the_log_runs_out(void)
{
    uint8_t played[32];
    play_empty(a_game, NULL);
    sha256(ram, RAM_SIZE, played);
    shell_close();
    assert(play_empty(an_impatient_player, SESSION));
    shell_close();
    assert(printed_hash(100, played)); /* what was pressed meanwhile made no difference */
    assert(file_is(SESSION, GAME));    /* and the replay hasn't been written down */
}

static void test_a_log_that_cant_be_played_is_an_error(void)
{
    static const struct {
        const char *text, *why;
    } Logs[] = {
        {"KEY 20 19\nno log\nEND 100\n", "line 2 "},
        {"JOY 20 80\nEND 100\n", "line 1 "},            /* a number is missing, */
        {"KEY 20 19 00\nEND 100\n", "line 1 "},         /* or there's one too many, */
        {"KEY 20 119\nEND 100\n", "line 1 "},           /* or it's no byte */
        {"KEY 20 19\nKEY 19 99\nEND 100\n", "line 2 "}, /* back in time */
        {"END 100\nKEY 120 19\n", "line 2 "},
        {"KEY 20 19\n", "no END"},
        {"", "no END"},
    };
    assert(!play_empty(nobody, FOLDER "missing.log"));
    shell_close();
    assert(strstr(Said, FOLDER "missing.log can't be played: ") && strstr(Said, "Couldn't open"));
    for (int i = 0; i < (int)SDL_arraysize(Logs); i++) {
        assert(SDL_SaveFile(FOLDER "other.log", Logs[i].text, strlen(Logs[i].text)));
        assert(!play_empty(nobody, FOLDER "other.log"));
        shell_close();
        assert(strstr(Said, FOLDER "other.log can't be played: ") && strstr(Said, Logs[i].why));
    }
}

/* As Hatari's are, or those written by hand. */
static void test_a_log_with_what_the_port_doesnt_write_is_played(void)
{
    static const char Text[] = "# by hand\r\nHATARI 2.6.1\r\nENTRY 950 8788\r\n\r\nSHOT 90\r\n"
                               "END 100\r\n";
    assert(SDL_SaveFile(FOLDER "other.log", Text, sizeof Text - 1));
    assert(play_empty(nobody, FOLDER "other.log"));
    shell_close();
    assert(strstr(Said, "frame 100: memory "));
}

/* The game stops a frame after player 2 has fired, because there's nothing at its VBL vector then.
   Its picture is red. */
static void firing_stops_it(void)
{
    wr16(0x13822, 0x0F00); /* the next palette's first colour */
    if (Joystick[0] & FIRE)
        wr32(VEC_VBL, 0);
}

static void a_game_that_stops(void)
{
    firing_stops_it();
    if (Frame == 50) {
        press(SDL_SCANCODE_LSHIFT, 0, false);
        release(SDL_SCANCODE_LSHIFT);
    }
}

/* How many stops have left a log, and the path of one of them in path. */
static int stop_logs(char path[256])
{
    int n = 0;
    char **names = SDL_GlobDirectory(FOLDER, "stop-*.log", 0, &n);
    assert(names);
    if (n)
        SDL_snprintf(path, 256, FOLDER "%s", names[0]);
    SDL_free(names);
    return n;
}

/* How many pixels of the window have this colour, from line y0 of the Atari's up to y1. */
static int count_pixels(int y0, int y1, Uint8 r, Uint8 g, Uint8 b)
{
    SDL_Surface *s = SDL_RenderReadPixels(renderer(), NULL);
    int n = 0;
    assert(s && s->h == 3 * SCREEN_H);
    for (int y = 3 * y0; y < 3 * y1; y++)
        for (int x = 0; x < s->w; x++) {
            Uint8 is[4];
            assert(SDL_ReadSurfacePixel(s, x, y, &is[0], &is[1], &is[2], &is[3]));
            n += is[0] == r && is[1] == g && is[2] == b;
        }
    SDL_DestroySurface(s);
    return n;
}

static void test_a_stop_shows_why_and_can_be_replayed(void)
{
    uint8_t stopped[32];
    char log[256];
    while (stop_logs(log)) /* of a test that failed */
        assert(SDL_RemovePath(log));
    assert(SDL_SaveFile(SESSION, "the last one", 12));

    assert(!play_empty(a_game_that_stops, NULL));
    sha256(ram, RAM_SIZE, stopped);
    assert(strstr(Said, "frame 51: " STOP));
    assert(count_pixels(0, 40, 255, 255, 255) > 1000);                        /* the reason */
    assert(count_pixels(100, SCREEN_H, 255, 0, 0) == 3 * SCREEN_W * 3 * 100); /* the picture */
    shell_close();

    assert(stop_logs(log) == 1 && strstr(Said, log));
    assert(file_is(log, "# The input log of a game in the port, in the format of tools/capture.c\n"
                        "JOY 50 80 00\nJOY 51 00 00\nEND 52\n"));
    assert(file_is(SESSION, "the last one"));
    assert(!play_empty(firing_stops_it, log));
    shell_close();
    assert(strstr(Said, "frame 51: " STOP) && printed_hash(51, stopped));
    assert(stop_logs(log) == 1); /* the replay has left none */
    SDL_RemovePath(log);
}

/* The program's exit code with these arguments, up to a NULL. */
static int run_main(void (*player)(void), const char *const *args)
{
    char *argv[8] = {"rodland"};
    int argc = 1;
    while (*args)
        argv[argc++] = (char *)*args++;
    in_a_hurry(player);
    int code = shell_main(argc, argv, &Places);
    game_over();
    return code;
}

static void test_wrong_flags_print_the_usage(void)
{
    static const char *const Wrong[][6] = {
        {"--nothing"},
        {"--log"},
        {"--log", "--hash-at-end"},
        {"--hash-at-end"},
        {"--hash-at-end", BAD},
        {BAD, BAD},
        {"--log", SESSION, "--log", SESSION, BAD},
    };
    static const char *const Right[][6] = {
        {BAD},
        {"--no-hiscores", BAD},
        {"--log", SESSION, BAD},
        {BAD, "--no-hiscores", "--hash-at-end", "--log", SESSION},
    };
    for (int i = 0; i < (int)SDL_arraysize(Wrong); i++) {
        assert(run_main(nobody, Wrong[i]) == 2);
        assert(strstr(Said, "usage: rodland [--log "));
    }
    for (int i = 0; i < (int)SDL_arraysize(Right); i++) {
        assert(run_main(nobody, Right[i]) == 1);
        assert(!strstr(Said, "usage") && strstr(Said, "can't be used: not a .stx disk image"));
    }
}

/* The game's: $FF00 for a player who's in */
#define PLAYER_1_IN 0x1358C
#define PLAYER_2_IN 0x135DC
#define HISCORE_LIST 0x136B4 /* its first entry, whose score is at $12 */

static void run_to(long frame)
{
    char err[200];
    assert(host_run(frame, err, sizeof err));
}

static void play(int frames)
{
    while (frames--) {
        run_to(Frame + 1);
        assert(shell_frame());
    }
}

/* From the title on. Either pad starts a game for its player. So does Shift for player 2. */
static void test_the_game_can_be_played(void)
{
    SDL_Joystick *pads[2];
    assert(shell_disk(Image, &Places, true) && shell_open());
    pads[0] = plug_in(), pads[1] = plug_in();
    for (int with = 0; with < 3; with++) {
        assert(shell_disk(Image, &Places, true)); /* the game has changed the memory */
        host_init();
        run_to(900);
        assert(!rd16(PLAYER_1_IN) && !rd16(PLAYER_2_IN));
        with < 2 ? button(pads[with], SDL_GAMEPAD_BUTTON_SOUTH, true)
                 : press(SDL_SCANCODE_RSHIFT, 0, false);
        play(8);
        with < 2 ? button(pads[with], SDL_GAMEPAD_BUTTON_SOUTH, false)
                 : release(SDL_SCANCODE_RSHIFT);
        play(8);
        run_to(2600); /* the first level */
        assert(rd16(PLAYER_1_IN) == (with == 0 ? 0xFF00 : 0));
        assert(rd16(PLAYER_2_IN) == (with == 0 ? 0 : 0xFF00));
    }
    shell_close();
}

/* From the start of the game until it has its high scores, after the title. */
static void start_and_load_hiscores(void)
{
    host_init();
    play(4);
    run_to(1800);
    play(1);
}

/* Del while the game starts has it write a new table: ten entries, from 100,000 points down, each
   16 bytes from its name on, with the score at 10. */
static void test_high_scores_last(void)
{
    static uint8_t images[SECTOR_SIZE]; /* the disk image's own */
    uint8_t *sector = disk + HISCORE_SECTOR * SECTOR_SIZE, *file;
    size_t size;
    SDL_RemovePath(HISCORES);
    assert(shell_disk(Image, &Places, true) && shell_open());
    memcpy(images, sector, SECTOR_SIZE);
    press(SDL_SCANCODE_DELETE, 0, false);
    start_and_load_hiscores();
    release(SDL_SCANCODE_DELETE);
    file = SDL_LoadFile(HISCORES, &size);
    assert(file && size == SECTOR_SIZE && !memcmp(file + 10, "\x00\x01\x86\xA0", 4));
    assert(memcmp(file, images, SECTOR_SIZE) != 0);

    memcpy(file + 10, "\x00\x0F\x42\x3F", 4); /* 999,999 */
    assert(SDL_SaveFile(HISCORES, file, size));
    SDL_free(file);
    assert(shell_disk(Image, &Places, true));
    start_and_load_hiscores();
    assert(rd32(rd32(HISCORE_LIST) + 0x12) == 999999);

    assert(SDL_SaveFile(HISCORES, "cut short", 9));
    assert(shell_disk(Image, &Places, true));
    assert(!memcmp(sector, images, SECTOR_SIZE));
    assert(!SDL_GetPathInfo(HISCORES, NULL)); /* the next save would have replaced it */
    file = SDL_LoadFile(HISCORES ".bad", &size);
    assert(file && size == 9);
    SDL_free(file);
    SDL_RemovePath(HISCORES ".bad");
    shell_close();
}

static bool saved(const uint8_t *sector)
{
    size_t size;
    void *file = SDL_LoadFile(HISCORES, &size);
    bool same = file && size == SECTOR_SIZE && !memcmp(file, sector, size);
    SDL_free(file);
    return same;
}

/* Del while the game starts has it write a new table of high scores. Then player 2 starts a game,
   and pauses it in the first level. */
static void a_real_game(void)
{
    static const struct {
        long frame;
        SDL_Scancode key;
        bool down;
    } Keys[] = {
        {1, SDL_SCANCODE_DELETE, true},    {1000, SDL_SCANCODE_DELETE, false},
        {1900, SDL_SCANCODE_RSHIFT, true}, {1908, SDL_SCANCODE_RSHIFT, false},
        {3700, SDL_SCANCODE_LEFT, true},   {3760, SDL_SCANCODE_LEFT, false},
        {3770, SDL_SCANCODE_LSHIFT, true}, {3774, SDL_SCANCODE_LSHIFT, false},
        {3790, SDL_SCANCODE_P, true},      {3794, SDL_SCANCODE_P, false},
    };
    for (int i = 0; i < (int)SDL_arraysize(Keys); i++)
        if (Keys[i].frame == Frame)
            Keys[i].down ? press(Keys[i].key, 0, false) : release(Keys[i].key);
    if (Frame == 3800) {
        assert(rd16(PLAYER_2_IN) == 0xFF00);
        press(SDL_SCANCODE_Q, SDL_KMOD_LCTRL, false);
    }
}

static void until_3810(void)
{
    if (Frame == 3810)
        quit();
}

/* Both don't read hiscores.dat and don't write it, though the game writes its high scores. */
static void test_a_replay_and_no_hiscores_leave_the_high_scores_alone(void)
{
    static const char *const Recorded[] = {"--no-hiscores", NULL, NULL};
    static const char *const Replayed[] = {"--log", SESSION, "--hash-at-end", NULL, NULL};
    static const char Mine[SECTOR_SIZE] = "the player's own";
    const char *args[5] = {0};
    const uint8_t *sector = disk + HISCORE_SECTOR * SECTOR_SIZE;
    uint8_t played[32];
    assert(SDL_SaveFile(HISCORES, Mine, sizeof Mine));
    memcpy(args, Recorded, sizeof Recorded);
    args[1] = Image;
    assert(run_main(a_real_game, args) == 0);
    assert(rd32(rd32(HISCORE_LIST) + 0x12) == 100000 &&
           !memcmp(sector + 10, "\x00\x01\x86\xA0", 4));
    assert(saved((const uint8_t *)Mine));
    sha256(ram, RAM_SIZE, played);

    memcpy(args, Replayed, sizeof Replayed);
    args[3] = Image;
    assert(run_main(until_3810, args) == 0);
    assert(printed_hash(3800, played));
    assert(!memcmp(sector + 10, "\x00\x01\x86\xA0", 4) && saved((const uint8_t *)Mine));

    args[0] = Image, args[1] = NULL; /* and without either, they're saved */
    assert(run_main(a_real_game, args) == 0);
    assert(saved(sector));
    SDL_RemovePath(HISCORES);
}

/* With a folder where the new file goes first. It's tried again after a while, and when the shell
   closes. */
static void test_high_scores_last_though_a_save_fails(void)
{
    uint8_t *sector = disk + HISCORE_SECTOR * SECTOR_SIZE;
    SDL_RemovePath(HISCORES);
    assert(shell_disk(Image, &Places, true) && shell_open());
    for (int closes = 0; closes < 2; closes++) {
        assert(SDL_CreateDirectory(HISCORES ".part"));
        sector[10]++; /* as the game does */
        assert(shell_frame() && !saved(sector));
        assert(SDL_RemovePath(HISCORES ".part"));
        for (int i = 0; !closes && i < 150 && !saved(sector); i++)
            assert(shell_frame());
        if (closes)
            shell_close();
        assert(saved(sector));
    }
    SDL_RemovePath(HISCORES);
}

int main(int argc, char **argv)
{
    assert(SDL_CreateDirectory(PROGRAM));
    if (argc > 1 && !strcmp(argv[1], "data")) {
        Image = SDL_getenv("RODLAND_DISK");
        if (!Image || !*Image)
            return 77;
        Image = SDL_strdup(Image); /* SDL_Quit frees the other one */
        headless("none");
        test_the_first_place_with_the_disk_image_wins();
        test_a_relative_path_is_remembered_as_an_absolute_one();
        SDL_Quit();
        headless("none");
        test_the_game_can_be_played();
        headless("none");
        test_high_scores_last();
        headless("none");
        test_high_scores_last_though_a_save_fails();
        test_a_replay_and_no_hiscores_leave_the_high_scores_alone();
        return 0;
    }
    static const char *const Drivers[] = {"none", "dummy"}; /* SDL's timer paces, and the device */
    for (int i = 0; i < 2; i++) {
        headless(Drivers[i]);
        Clock = 0;
        assert(shell_open());
        test_a_frame_takes_its_time();
        shell_close();
    }
    headless("none");
    assert(shell_open());
    test_two_pads_are_the_two_joysticks();
    test_a_waiting_pad_takes_the_free_player();
    test_the_stick_moves_past_its_dead_zone();
    test_opposite_directions_are_neither();
    test_the_keyboard_is_the_ataris();
    test_keys_pressed_together_come_one_by_one();
    test_the_cursor_keys_and_shift_are_player_2s_joystick();
    test_keys_of_the_joystick_pressed_together_arrive_together();
    test_a_key_that_is_up_again_by_the_next_frame_still_counts();
    test_the_second_pad_and_the_keys_play_together();
    test_f11_and_alt_enter_are_the_shells();
    test_the_window_shows_the_picture();
    test_closing_the_window_and_ctrl_q_quit();
    shell_close();
    test_the_config_keeps_the_disk_images_path();
    headless("none");
    test_a_bad_file_on_the_command_line_is_an_error();
    test_with_no_file_anywhere_the_player_is_asked();
    test_a_file_that_cant_be_used_leads_to_the_next_place();
    SDL_Quit();
    test_a_game_is_written_down();
    test_a_replay_has_the_games_memory();
    test_the_player_takes_over_when_the_log_runs_out();
    test_a_log_that_cant_be_played_is_an_error();
    test_a_log_with_what_the_port_doesnt_write_is_played();
    test_a_stop_shows_why_and_can_be_replayed();
    test_wrong_flags_print_the_usage();
    return 0;
}
