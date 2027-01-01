/* The shell, headless: SDL's dummy drivers and virtual gamepads. From the arcade port's.
   test_shell data plays the game itself through it. It exits with 77 without RODLAND_DISK. */
#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "audio.h"
#include "disk.h"
#include "host.h"
#include "mem.h"
#include "net.h"
#include "sha256.h"
#include "shell.h"

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#define COMMAND "\"\"%s\" joiner %s %s\"" /* cmd takes the outer quotes off */
#else
#define COMMAND "\"%s\" joiner %s %s"
#endif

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

/* For shell_frame without shell_play */
static void open_shell(void)
{
    assert(shell_open());
    audio_open();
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

/* Whether the config at file has just this, with disk NULL for no path. */
static bool config_is(const char *file, const char *disk, bool swap, bool full)
{
    ShellConfig c = config_load(file);
    bool same = disk ? c.disk && !strcmp(c.disk, disk) : !c.disk;
    SDL_Log("%s: %s, swap %d, fullscreen %d", file, c.disk ? c.disk : "no path", c.swap,
            c.fullscreen);
    SDL_free(c.disk);
    return same && c.swap == swap && c.fullscreen == full;
}

static void test_the_config_keeps_the_path_and_the_options(void)
{
    static const char File[] = "test_config.txt";
    static const ShellConfig Saved[] = {
        {"/disks/Rod-Land #1 = a.stx", false, false},
        {"C:\\Spiele\\Rod-Länd.stx", true, false},
        {"/a", false, true},
        {NULL, true, true}, /* with the disk image next to the program */
    };
    static const struct {
        const char *text, *disk;
        bool swap, full;
    } Edited[] = {
        {"disk = /only/the/path.stx\n", "/only/the/path.stx", false, false}, /* from before */
        {"# disk = /not/this\r\ndisks = no\r\n  disk=/this one \r\nx = y", "/this one", false,
         false},
        {"# mine\r\n\r\nfullscreen=on\r\n  player1 =keyboard\r\nmusic = off", NULL, true, true},
        {"player1 = Keyboard\nfullscreen = ON\n", NULL, true, true}, /* as OPTIONS shows them */
        {"player1 = gamepad\nfullscreen = off\n", NULL, false, false},
        {"player1 = keyboards\nfullscreen = 2\ndisk = /a\n", "/a", false, false},
        {"player1 =\nfullscreen\ndisk =\n", NULL, false, false},
        {"player2 = keyboard\nnot fullscreen = on\n", NULL, false, false},
        {"", NULL, false, false},
    };
    SDL_RemovePath(File);
    assert(config_is(File, NULL, false, false));
    for (int i = 0; i < (int)SDL_arraysize(Saved); i++) {
        assert(config_save(File, &Saved[i]));
        assert(config_is(File, Saved[i].disk, Saved[i].swap, Saved[i].fullscreen));
    }
    for (int i = 0; i < (int)SDL_arraysize(Edited); i++) {
        assert(SDL_SaveFile(File, Edited[i].text, strlen(Edited[i].text)));
        assert(config_is(File, Edited[i].disk, Edited[i].swap, Edited[i].full));
    }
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

static ShellPlaces Places = {FOLDER, PROGRAM, pick};

#define STOP "there's no task and no handler at $000000"
#define GONE "the other player has left"
#define PARTED "the two games have parted, by frame "

static void SDLCALL note(void *userdata, int category, SDL_LogPriority priority, const char *text)
{
    if (strstr(text, "a gap in the sound")) /* in_a_hurry */
        return;
    SDL_strlcat(Said, text, sizeof Said);
    /* the player closes the window, after having seen it */
    if (strstr(text, STOP) || strstr(text, GONE) || strstr(text, PARTED))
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

static bool remembered(const char *path) { return config_is(CONFIG, path, false, false); }

static bool remember(const char *path)
{
    return config_save(CONFIG, &(ShellConfig){.disk = (char *)path});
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
    assert(remember("/remembered.stx"));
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
    assert(remember("/remembered.stx"));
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

    assert(remember("/remembered.stx"));
    assert(SDL_CopyFile(Image, BESIDE));
    assert(find(NULL) && !Asked && !*Said);
    assert(remembered("/remembered.stx")); /* and not the copy */

    assert(SDL_SaveFile(BESIDE, "no disk", 7));
    assert(find(Image) && !Asked && !*Said && remembered(Image));
    nowhere();
}

/* From the dialog and from the command line */
static void test_another_disk_image_keeps_the_options(void)
{
    for (int asked = 0; asked < 2; asked++) {
        nowhere();
        assert(config_save(CONFIG, &(ShellConfig){"/remembered.stx", true, !asked}));
        Pick = Image;
        assert(find(asked ? NULL : Image) && Asked == asked);
        assert(config_is(CONFIG, Image, true, !asked));
    }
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

/* Has the next shell_open start with what the config has now, and no frame wait. It needs no disk
   image: the player cancels. */
static void start_again(void)
{
    headless("dummy");
    SDL_SetHint(SDL_HINT_AUDIO_DUMMY_TIMESCALE, "0");
    SDL_RemovePath(BESIDE);
    assert(!find(NULL));
}

/* ...and with these options in it */
static void start_with(bool swap, bool full)
{
    assert(config_save(CONFIG, &(ShellConfig){NULL, swap, full}));
    start_again();
}

static void test_swapped_the_first_pad_plays_player_2_and_the_rest_player_1(void)
{
    start_with(true, false);
    open_shell();
    press(SDL_SCANCODE_RSHIFT, 0, false); /* without a pad, too */
    expect(FIRE, 0);
    release(SDL_SCANCODE_RSHIFT);
    SDL_Joystick *a = plug_in(), *b = plug_in();
    button(a, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
    expect(0, DOWN);
    button(b, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
    press(SDL_SCANCODE_UP, 0, false);
    press(SDL_SCANCODE_LSHIFT, 0, false);
    expect(UP | LEFT | FIRE, DOWN);
    release(SDL_SCANCODE_UP);
    release(SDL_SCANCODE_LSHIFT);
    expect(LEFT, DOWN);
    unplug(a);
    unplug(b);
    expect(0, 0);
    shell_close();
    start_with(false, false);
    SDL_Quit();
}

/* Whether the window is as large as it opens: 3 times the Atari's picture */
static bool normal_size(void)
{
    int w, h;
    SDL_Window **windows = SDL_GetWindows(NULL);
    assert(SDL_GetWindowSize(windows[0], &w, &h));
    SDL_free(windows);
    return w == 3 * SCREEN_W && h == 3 * SCREEN_H;
}

/* In the game, with F11, by the config before and after it. */
static void test_the_window_opens_as_it_was_left(void)
{
    start_with(true, true);
    open_shell();
    assert(fullscreen() && !normal_size());
    press(SDL_SCANCODE_F11, 0, false);
    assert(shell_frame() && !fullscreen() && normal_size());
    shell_close();
    assert(config_is(CONFIG, NULL, true, false)); /* and the swap is as it was */

    assert(config_save(CONFIG, &(ShellConfig){"/remembered.stx", false, false}));
    start_again();
    open_shell();
    assert(!fullscreen() && normal_size());
    press(SDL_SCANCODE_F11, 0, false);
    assert(shell_frame() && fullscreen());
    shell_close();
    assert(config_is(CONFIG, "/remembered.stx", false, true)); /* and the path */

    start_with(true, true);
    shell_close(); /* without a window, there's nothing to save */
    assert(config_is(CONFIG, NULL, true, true));
    start_with(false, false);
    SDL_Quit();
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

/* Plays a game, a network game if net isn't NULL, or log if that isn't, with the hash. The window
   is still open afterwards. */
static bool play_in(Net *net, void (*player)(void), const char *log)
{
    in_a_hurry(player);
    memset(ram, 0, RAM_SIZE);
    assert(shell_open());
    bool ok = shell_play(log, log != NULL, net, &Places);
    game_over();
    return ok;
}

static bool play_empty(void (*player)(void), const char *log) { return play_in(NULL, player, log); }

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
    assert(file_is(SESSION, GAME) && !strstr(Said, "netplay"));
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

/* How many stops have left a log like this pattern, and the path of one of them in path. */
static int stop_logs(const char *pattern, char path[256])
{
    int n = 0;
    char **names = SDL_GlobDirectory(FOLDER, pattern, 0, &n);
    assert(names);
    if (n)
        SDL_snprintf(path, 256, FOLDER "%s", names[0]);
    SDL_free(names);
    return n;
}

static void remove_stop_logs(void)
{
    char log[256];
    while (stop_logs("stop-*.log", log))
        assert(SDL_RemovePath(log));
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
    remove_stop_logs(); /* of a test that failed */
    assert(SDL_SaveFile(SESSION, "the last one", 12));

    assert(!play_empty(a_game_that_stops, NULL));
    sha256(ram, RAM_SIZE, stopped);
    assert(strstr(Said, "frame 51: " STOP));
    assert(count_pixels(0, 40, 255, 255, 255) > 1000);                        /* the reason */
    assert(count_pixels(100, SCREEN_H, 255, 0, 0) == 3 * SCREEN_W * 3 * 100); /* the picture */
    shell_close();

    assert(stop_logs("stop-*.log", log) == 1 && strstr(Said, log));
    assert(file_is(log, "# The input log of a game in the port, in the format of tools/capture.c\n"
                        "JOY 50 80 00\nJOY 51 00 00\nEND 52\n"));
    assert(file_is(SESSION, "the last one"));
    assert(!play_empty(firing_stops_it, log));
    shell_close();
    assert(strstr(Said, "frame 51: " STOP) && printed_hash(51, stopped));
    assert(stop_logs("stop-*.log", log) == 1); /* the replay has left none */
    SDL_RemovePath(log);
}

/* --- The launch screen. It reads its look from the memory, and this one needs no disk image:
   each letter is a block, in one colour in the picked line and in another in the others. --- */

#define PICKED "\xAA\xBB\xDD" /* $ABD, */
#define OTHER "\x77\x44\x00"  /* and $740 */
#define WRONG "\xFF\x00\x00"  /* what's wrong, as the high scores' heading */
#define HINT "\xFF\xFF\xFF"

static void open_launch_screen(void)
{
    headless("none");
    memset(ram, 0, RAM_SIZE); /* in the font, a pixel of a letter is a 0 */
    memcpy(ram + 0x55B8, "\x0A\xBD\x07\x40\x0F\x00", 6);
    memcpy(ram + 0x55B6 + 2 * 12, "\x0F\xFF\x0F\xFF", 4); /* a hint in one colour can be read */
    for (int y = 0; y < 8; y++) {
        ram[0xE156 + 4 * y] = ram[0xE156 + 4 * y + 1] = 0xFF; /* colour 3, */
        ram[0xE176 + 4 * y] = 0xFF;                           /* 1 */
        ram[0xE196 + 4 * y + 1] = 0xFF;                       /* and 2 */
    }
    assert(shell_open());
}

/* Whether the launch screen ends with PLAY, and not with QUIT */
static bool launch(void)
{
    Net *net;
    bool play = shell_launch(&net);
    assert(!net);
    return play;
}

/* A key for the launch screen, and whether the game starts with that. */
static void test_keys_pick_play_or_quit(void)
{
    static const struct {
        SDL_Scancode keys[5];
        bool play;
    } Picks[] = {
        {{SDL_SCANCODE_RETURN}, true},
        {{SDL_SCANCODE_SPACE}, true},
        {{SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_RETURN}, false},
        {{SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_SPACE}, false},
        {{SDL_SCANCODE_DOWN, SDL_SCANCODE_UP, SDL_SCANCODE_RETURN}, true},
        {{SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RETURN}, true},
        {{SDL_SCANCODE_UP, SDL_SCANCODE_RETURN}, false}, /* round the top, */
        {{SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN,
          SDL_SCANCODE_RETURN},
         true}, /* and the bottom */
        {{SDL_SCANCODE_P, SDL_SCANCODE_ESCAPE}, false},
    };
    open_launch_screen();
    for (int i = 0; i < (int)SDL_arraysize(Picks); i++) {
        for (int k = 0; k < 5 && Picks[i].keys[k]; k++) {
            press(Picks[i].keys[k], 0, false);
            release(Picks[i].keys[k]);
        }
        assert(launch() == Picks[i].play);
    }
    shell_close();
}

static void test_the_shells_keys_work_on_the_launch_screen(void)
{
    open_launch_screen();
    press(SDL_SCANCODE_Q, SDL_KMOD_LCTRL, false);
    assert(!launch());
    quit();
    assert(!launch());
    press(SDL_SCANCODE_RETURN, 0, false); /* and if the window is closed right after that */
    quit();
    assert(!launch());

    press(SDL_SCANCODE_F11, 0, false);
    press(SDL_SCANCODE_ESCAPE, 0, false);
    assert(!launch() && fullscreen());
    press(SDL_SCANCODE_RETURN, SDL_KMOD_LALT, false); /* which doesn't pick PLAY */
    press(SDL_SCANCODE_ESCAPE, 0, false);
    assert(!launch() && !fullscreen());
    shell_close();
}

static void test_a_held_key_doesnt_pick(void)
{
    open_launch_screen();
    press(SDL_SCANCODE_RETURN, 0, true);
    press(SDL_SCANCODE_SPACE, 0, true);
    press(SDL_SCANCODE_UP, 0, false);
    press(SDL_SCANCODE_RETURN, 0, false);
    assert(!launch());
    shell_close();
}

/* A letter's 8 by 8 pixels, 3 times as large */
#define LETTER (3 * 8 * 3 * 8)

/* Whether the window has PLAY, NETPLAY, OPTIONS and QUIT in the middle of it, in these colours for
   the first and the last, on black. */
static bool shows_the_first_step(const char *play, const char *quit)
{
    const Uint8 *p = (const Uint8 *)play, *q = (const Uint8 *)quit;
    return count_pixels(72, 80, p[0], p[1], p[2]) == 4 * LETTER &&
           count_pixels(88, 96, 0x77, 0x44, 0x00) == 7 * LETTER &&
           count_pixels(104, 112, 0x77, 0x44, 0x00) == 7 * LETTER &&
           count_pixels(120, 128, q[0], q[1], q[2]) == 4 * LETTER &&
           count_pixels(0, SCREEN_H, 0, 0, 0) == 3 * SCREEN_W * 3 * SCREEN_H - 22 * LETTER;
}

static void test_the_picked_line_stands_out(void)
{
    open_launch_screen();
    press(SDL_SCANCODE_RETURN, 0, false);
    assert(launch() && shows_the_first_step(PICKED, OTHER));
    press(SDL_SCANCODE_UP, 0, false);
    press(SDL_SCANCODE_RETURN, 0, false);
    assert(!launch() && shows_the_first_step(OTHER, PICKED));

    memset(ram + 0x2804 + 0x3E0 + 16 * 'P', 0xF0, 16); /* half of it isn't the letter's */
    press(SDL_SCANCODE_RETURN, 0, false);
    assert(launch() && count_pixels(72, 80, 0xAA, 0xBB, 0xDD) == 4 * LETTER - LETTER / 2);
    shell_close();
}

/* The mouse at a pixel of the picture, and with a button, a click there */
static void mouse(float x, float y, Uint8 with)
{
    SDL_WindowID window = SDL_GetWindowID(SDL_GetRenderWindow(renderer()));
    assert(SDL_RenderCoordinatesToWindow(renderer(), x, y, &x, &y));
    SDL_Event move = {
        .motion = {.type = SDL_EVENT_MOUSE_MOTION, .windowID = window, .x = x, .y = y}};
    SDL_Event click = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN,
                                  .windowID = window,
                                  .button = with,
                                  .down = true,
                                  .x = x,
                                  .y = y}};
    assert(SDL_PushEvent(with ? &click : &move));
}

static void test_the_mouse_points_and_clicks(void)
{
    static const struct {
        float x, y;
        bool on_quit;
    } Places[] = {
        {144, 120, true},  {175, 127, true},  {160, 124, true}, /* in QUIT's letters */
        {143, 124, false}, {177, 124, false}, {-60, 124, false},
        {160, 137, false}, {160, 188, false},
    };
    open_launch_screen();
    for (int full = 0; full < 2; full++) {
        for (int i = 0; i < (int)SDL_arraysize(Places); i++) {
            mouse(Places[i].x, Places[i].y, 0);
            press(SDL_SCANCODE_RETURN, 0, false);
            assert(launch() == !Places[i].on_quit);
            mouse(Places[i].x, Places[i].y, SDL_BUTTON_LEFT);
            press(SDL_SCANCODE_RETURN, 0, false);
            assert(launch() == !Places[i].on_quit);
        }
        mouse(160, 124, SDL_BUTTON_RIGHT); /* which does nothing */
        press(SDL_SCANCODE_RETURN, 0, false);
        assert(launch());
        mouse(160, 124, 0);
        mouse(150, 74, SDL_BUTTON_LEFT); /* and this picks PLAY by itself */
        assert(launch());
        press(SDL_SCANCODE_F11, 0, false);
        press(SDL_SCANCODE_ESCAPE, 0, false);
        assert(!launch() && fullscreen() == !full);
    }
    shell_close();
}

static SDL_Joystick *Pad; /* the player's only one */

/* A thread's: plugs it in and presses these buttons one after the other, each when SDL has the last
   one's. The last one stays down, and SDL_GAMEPAD_BUTTON_INVALID is after it. */
static int SDLCALL use_pad(void *buttons)
{
    const SDL_GamepadButton *b = buttons;
    SDL_Gamepad *opened;
    Pad = plug_in();
    while (!(opened = SDL_GetGamepadFromID(SDL_GetJoystickID(Pad))))
        SDL_Delay(1);
    for (bool down = true; *b != SDL_GAMEPAD_BUTTON_INVALID; down = !down) {
        button(Pad, *b, down);
        while (SDL_GetGamepadButton(opened, *b) != down)
            SDL_Delay(1);
        if (!down || b[1] == SDL_GAMEPAD_BUTTON_INVALID)
            b++;
    }
    return 0;
}

/* Whether the game starts with that */
static bool launch_with_pad(const SDL_GamepadButton *buttons)
{
    SDL_Thread *hands = SDL_CreateThread(use_pad, "hands", (void *)buttons);
    assert(hands);
    bool play = launch();
    SDL_WaitThread(hands, NULL);
    return play;
}

static void test_a_gamepad_works_on_the_launch_screen(void)
{
    static const struct {
        SDL_GamepadButton buttons[5];
        bool play;
    } Picks[] = {
        {{SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_INVALID}, true},
        {{SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_INVALID}, false},
        {{SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_INVALID}, false},
        {{SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_START,
          SDL_GAMEPAD_BUTTON_INVALID},
         true},
        {{SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
          SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_INVALID},
         false},
        {{SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_INVALID},
         false},
    };
    open_launch_screen();
    for (int i = 0; i < (int)SDL_arraysize(Picks); i++) {
        if (i == 2) /* the rest in fullscreen */
            press(SDL_SCANCODE_F11, 0, false);
        assert(launch_with_pad(Picks[i].buttons) == Picks[i].play && fullscreen() == (i >= 2));
        unplug(Pad);
    }
    shell_close();
}

/* The text in the line of letters from this one of the picture's on, in this colour. For a font
   whose letters have their own code as their first row (open_options). */
static const char *shown(int top, const char *colour)
{
    static char text[SCREEN_W / 8 + 1];
    SDL_Surface *s = SDL_RenderReadPixels(renderer(), NULL);
    int length = 0;
    assert(s && s->w == 3 * SCREEN_W);
    for (int column = 0; column < SCREEN_W / 8; column++) {
        text[column] = 0;
        for (int i = 0; i < 8; i++) {
            Uint8 is[4];
            int x = 3 * (8 * column + i);
            assert(SDL_ReadSurfacePixel(s, x, 3 * top, &is[0], &is[1], &is[2], &is[3]));
            if (!memcmp(is, colour, 3))
                text[column] |= (char)(0x80 >> i);
        }
        if (text[column])
            length = column + 1;
        else
            text[column] = ' ';
    }
    text[length] = 0;
    SDL_DestroySurface(s);
    SDL_Log("%3d: \"%s\"", top, text);
    return text;
}

/* Opens a launch screen that can be read, with these options. */
static void open_options(bool swap, bool full)
{
    start_with(swap, full);
    open_launch_screen();
    for (int c = ' '; c < 0x60; c++)
        ram[0x2804 + 0x3E0 + 16 * c] = (uint8_t)~c;
    memset(ram + 0x2804 + 0x3E0 + 16 * ' ', 0xFF, 16); /* nothing of it is to be seen */
}

/* Goes to OPTIONS, presses these keys, up to a 0, and closes the window there. */
static void in_options(const SDL_Scancode *keys)
{
    press(SDL_SCANCODE_DOWN, 0, false);
    press(SDL_SCANCODE_DOWN, 0, false);
    press(SDL_SCANCODE_RETURN, 0, false);
    while (*keys)
        press(*keys++, 0, false);
    quit();
    assert(!launch());
}

/* Whether OPTIONS has these values, and the line from 0 to 2 that's picked. Each is where it always
   is. */
static bool options_are(bool swap, bool full, int picked)
{
    const char *const lines[] = {
        swap ? "         PLAYER 1   <KEYBOARD>" : "         PLAYER 1   <GAMEPAD >",
        swap ? "         PLAYER 2   <GAMEPAD >" : "         PLAYER 2   <KEYBOARD>",
        full ? "         FULLSCREEN <ON      >" : "         FULLSCREEN <OFF     >",
    };
    for (int i = 0; i < 3; i++)
        if (strcmp(shown(80 + 16 * i, i == picked ? PICKED : OTHER), lines[i]))
            return false;
    return fullscreen() == full;
}

static void test_options_has_the_players_and_the_window(void)
{
    static const struct {
        SDL_Scancode keys[5];
        bool swap, full;
        int picked;
    } After[] = {
        {{0}, false, false, 0},
        {{SDL_SCANCODE_LEFT}, true, false, 0},
        {{SDL_SCANCODE_RIGHT}, true, false, 0},
        {{SDL_SCANCODE_RETURN}, true, false, 0},
        {{SDL_SCANCODE_SPACE}, true, false, 0},
        {{SDL_SCANCODE_LEFT, SDL_SCANCODE_LEFT}, false, false, 0},
        {{SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT}, true, false, 1}, /* either line swaps both */
        {{SDL_SCANCODE_DOWN, SDL_SCANCODE_RETURN}, true, false, 1},
        {{SDL_SCANCODE_UP, SDL_SCANCODE_LEFT}, false, true, 2},
        {{SDL_SCANCODE_UP, SDL_SCANCODE_RIGHT}, false, true, 2},
        {{SDL_SCANCODE_UP, SDL_SCANCODE_RETURN}, false, true, 2},
        {{SDL_SCANCODE_UP, SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE}, false, false, 2},
        {{SDL_SCANCODE_F11}, false, true, 0}, /* the line follows */
        {{SDL_SCANCODE_F11, SDL_SCANCODE_UP, SDL_SCANCODE_LEFT}, false, false, 2},
        /* back, where OPTIONS is still picked, and in again */
        {{SDL_SCANCODE_LEFT, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_RETURN}, true, false, 0},
    };
    static const SDL_Scancode back[] = {SDL_SCANCODE_ESCAPE, 0};
    for (int i = 0; i < (int)SDL_arraysize(After); i++) {
        open_options(false, false);
        in_options(After[i].keys);
        assert(options_are(After[i].swap, After[i].full, After[i].picked));
        shell_close();
    }
    open_options(true, true); /* as the config has them */
    in_options(After[0].keys);
    assert(options_are(true, true, 0));
    in_options(back);
    assert(!strcmp(shown(72, OTHER), "                  PLAY"));
    assert(!strcmp(shown(88, OTHER), "                NETPLAY"));
    assert(!strcmp(shown(104, PICKED), "                OPTIONS"));
    assert(!strcmp(shown(120, OTHER), "                  QUIT"));
    shell_close();
}

static void test_the_mouse_changes_the_options(void)
{
    open_options(false, false);
    mouse(160, 108, SDL_BUTTON_LEFT); /* OPTIONS */
    mouse(170, 84, SDL_BUTTON_LEFT);  /* player 1's value */
    mouse(80, 116, 0);
    quit();
    assert(!launch() && options_are(true, false, 2));
    mouse(160, 108, SDL_BUTTON_LEFT);
    mouse(239, 100, SDL_BUTTON_LEFT); /* the end of player 2's line */
    mouse(240, 84, SDL_BUTTON_LEFT);  /* next to player 1's */
    mouse(170, 84, SDL_BUTTON_RIGHT);
    quit();
    assert(!launch() && options_are(false, false, 1));
    mouse(160, 108, SDL_BUTTON_LEFT);
    mouse(75, 116, SDL_BUTTON_LEFT); /* FULLSCREEN */
    quit();
    assert(!launch() && options_are(false, true, 2));
    shell_close();
}

static void test_a_gamepad_changes_the_options(void)
{
    static const struct {
        SDL_GamepadButton buttons[9];
        bool swap, full;
    } After[] = {
        {{SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_SOUTH,
          SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_EAST,
          SDL_GAMEPAD_BUTTON_INVALID},
         true,
         false},
        {{SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_START,
          SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_EAST,
          SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_INVALID},
         false,
         true},
        {{SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_START,
          SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST,
          SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_INVALID},
         true,
         false},
    };
    for (int i = 0; i < (int)SDL_arraysize(After); i++) {
        open_options(false, false);
        assert(!launch_with_pad(After[i].buttons)); /* back, and from there it quits */
        assert(fullscreen() == After[i].full);
        unplug(Pad);
        shell_close();
        assert(config_is(CONFIG, NULL, After[i].swap, After[i].full));
    }
}

/* Goes to one of the two forms from the first step. */
static void go_to(bool join)
{
    press(SDL_SCANCODE_DOWN, 0, false);
    press(SDL_SCANCODE_RETURN, 0, false);
    if (join)
        press(SDL_SCANCODE_DOWN, 0, false);
    press(SDL_SCANCODE_RETURN, 0, false);
}

/* Whether the launch screen has had these three lines, with the one from 0 to 2 picked. */
static bool form_was(const char *const lines[3], int picked)
{
    for (int i = 0; i < 3; i++)
        if (strcmp(shown(80 + 16 * i, i == picked ? PICKED : OTHER), lines[i]))
            return false;
    return true;
}

/* ...once the window is closed there */
static bool form_is(const char *const lines[3], int picked)
{
    quit();
    assert(!launch());
    return form_was(lines, picked);
}

static void test_netplay_has_a_form_for_either_side(void)
{
    open_options(false, false);
    press(SDL_SCANCODE_DOWN, 0, false);
    press(SDL_SCANCODE_RETURN, 0, false);
    quit();
    assert(!launch());
    assert(!strcmp(shown(88, PICKED), "              HOST A GAME"));
    assert(!strcmp(shown(104, OTHER), "              JOIN A GAME"));
    go_to(false);
    assert(form_is((const char *[]){"              PORT  7777", "              DELAY <AUTO>",
                                    "              START"},
                   2));
    go_to(true);
    assert(form_is((const char *[]){"     HOST", "     PORT 7777", "     START"}, 0));
    go_to(true);
    press(SDL_SCANCODE_ESCAPE, 0, false);
    press(SDL_SCANCODE_ESCAPE, 0, false);
    press(SDL_SCANCODE_ESCAPE, 0, false); /* and that quits */
    assert(!launch() && !strcmp(shown(88, PICKED), "                NETPLAY"));
    shell_close();
}

/* Types this. It has to stay where it is until it's read. */
static void enter(const char *text)
{
    SDL_Event e = {.text = {.type = SDL_EVENT_TEXT_INPUT, .text = text}};
    assert(SDL_PushEvent(&e));
}

static bool takes_text(void)
{
    SDL_Window **windows = SDL_GetWindows(NULL);
    bool on = SDL_TextInputActive(windows[0]);
    SDL_free(windows);
    return on;
}

/* The same with just HOST and PORT, for the form to join */
static bool join_form_was(const char *address, const char *port, int picked)
{
    char lines[2][SCREEN_W / 8 + 1];
    SDL_snprintf(lines[0], sizeof lines[0], "     HOST%s%s", *address ? " " : "", address);
    SDL_snprintf(lines[1], sizeof lines[1], "     PORT%s%s", *port ? " " : "", port);
    return form_was((const char *[]){lines[0], lines[1], "     START"}, picked);
}

static bool join_form_is(const char *address, const char *port, int picked)
{
    quit();
    assert(!launch());
    return join_form_was(address, port, picked);
}

static void test_fields_take_what_is_typed(void)
{
    open_options(false, false);
    go_to(true);
    enter("x\xC3\xA4 y!");
    enter("-1.Example");
    enter("s");
    press(SDL_SCANCODE_BACKSPACE, 0, false);
    press(SDL_SCANCODE_DOWN, 0, false);
    press(SDL_SCANCODE_BACKSPACE, 0, false);
    press(SDL_SCANCODE_BACKSPACE, 0, true); /* held */
    enter("a8:9");
    enter("06");
    assert(join_form_is("XY-1.EXAMPLE", "77890", 1) && takes_text());

    go_to(true);
    press(SDL_SCANCODE_BACKSPACE, 0, false);          /* there's nothing */
    enter("2001:0db8:85a3:0000:0000:8a2e:0370:7334"); /* its end is shown */
    assert(join_form_is("0000:0000:8A2E:0370:7334", "7777", 0));

    go_to(true);
    press(SDL_SCANCODE_UP, 0, false); /* START takes none */
    enter("1");
    press(SDL_SCANCODE_BACKSPACE, 0, false);
    assert(join_form_is("", "7777", 2) && !takes_text());

    go_to(false);
    press(SDL_SCANCODE_UP, 0, false);
    press(SDL_SCANCODE_UP, 0, false);
    press(SDL_SCANCODE_BACKSPACE, 0, false);
    assert(form_is((const char *[]){"              PORT  777", "              DELAY <AUTO>",
                                    "              START"},
                   0));
    shell_close();
}

/* Into a field with something in it already */
static void test_an_address_with_its_port_pasted_into_host_fills_both(void)
{
    static const struct {
        const char *text, *address, *port;
    } Pastes[] = {
        {"192.168.1.20:7800", "192.168.1.20", "7800"},
        {"[2001:db8::20]:7800", "2001:DB8::20", "7800"},
        {"2001:db8::20", "2001:DB8::20", "7777"},
        {"[::1]", "::1", "7777"},
        {" rodland.example \r\n", "RODLAND.EXAMPLE", "7777"},
        {"rodland.example:7800 or so", "RODLAND.EXAMPLE", "7800"},
        {"", "OLD", "7777"},
        {"192.168.1.20:655350", "192.168.1.20:655350", "7777"}, /* START says what's wrong */
    };
    open_options(false, false);
    for (int i = 0; i < (int)SDL_arraysize(Pastes); i++) {
        assert(SDL_SetClipboardText(Pastes[i].text));
        go_to(true);
        enter("old");
        press(SDL_SCANCODE_V, i % 2 ? SDL_KMOD_LGUI : SDL_KMOD_RCTRL, false);
        assert(join_form_is(Pastes[i].address, Pastes[i].port, 0));
    }
    assert(SDL_SetClipboardText("7800"));
    go_to(true);
    press(SDL_SCANCODE_V, 0, false); /* without Ctrl, it's just a key */
    press(SDL_SCANCODE_DOWN, 0, false);
    press(SDL_SCANCODE_V, SDL_KMOD_LCTRL, false);
    assert(join_form_is("", "7800", 1));
    shell_close();
}

/* Goes to the form to host, picks the delay there and presses these keys, up to a 0. Whether it's
   still picked then, with this value and this line below. */
static bool delay_is(const SDL_Scancode *keys, const char *value, const char *hint)
{
    char line[SCREEN_W / 8 + 1];
    SDL_snprintf(line, sizeof line, "              DELAY <%s>", value);
    go_to(false);
    press(SDL_SCANCODE_UP, 0, false);
    while (*keys)
        press(*keys++, 0, false);
    return form_is((const char *[]){"              PORT  7777", line, "              START"}, 1) &&
           !strcmp(shown(152, HINT), hint) && !*shown(168, HINT);
}

static void test_the_delay_is_auto_or_up_to_30_frames(void)
{
    static const SDL_Scancode none[] = {0}, right[] = {SDL_SCANCODE_RIGHT, 0},
                              left[] = {SDL_SCANCODE_LEFT, 0},
                              picked[] = {SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE, 0},
                              round[] = {SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, 0},
                              back[] = {SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT, 0};
    static const char Auto[] = "    AUTO DELAY: PICKED FROM THE PING";
    open_options(false, false);
    assert(delay_is(none, "AUTO", Auto));
    assert(delay_is(right, "   1", "           INPUT DELAY: 20 MS"));
    assert(delay_is(left, "  30", "          INPUT DELAY: 600 MS"));
    assert(delay_is(picked, "   2", "           INPUT DELAY: 40 MS"));
    assert(delay_is(round, "AUTO", Auto) && delay_is(back, "AUTO", Auto));
    go_to(false);
    mouse(160, 100, SDL_BUTTON_LEFT);
    assert(form_is((const char *[]){"              PORT  7777", "              DELAY <   1>",
                                    "              START"},
                   1));
    shell_close();
}

static void test_a_line_below_says_what_the_picked_field_is_for(void)
{
    open_options(false, false);
    go_to(true);
    assert(join_form_is("", "7777", 0));
    assert(!strcmp(shown(152, HINT), "     THE HOST'S NAME OR IP ADDRESS"));
    go_to(true);
    mouse(60, 100, SDL_BUTTON_LEFT); /* which doesn't start it */
    assert(join_form_is("", "7777", 1));
    assert(!strcmp(shown(152, HINT), "            THE HOST'S PORT"));
    go_to(false);
    mouse(130, 84, SDL_BUTTON_LEFT);
    quit();
    assert(!launch() && !strcmp(shown(152, HINT), "          THE PORT TO WAIT ON"));
    go_to(false);
    memcpy(ram + 0x55B6 + 2 * 12, "\x09\x99", 2);
    press(SDL_SCANCODE_UP, 0, false);
    quit();
    assert(!launch());
    assert(count_pixels(152, 160, 255, 255, 255) > 0);    /* it's in white, */
    assert(count_pixels(152, 160, 0x99, 0x99, 0x99) > 0); /* and in grey */
    go_to(false);                                         /* START needs none */
    quit();
    assert(!launch() && !count_pixels(130, SCREEN_H, 255, 255, 255));
    shell_close();
}

/* Where the next letter goes, in the last two rows of a letter. In the picked line's colours too.
 */
static void test_a_picked_field_has_a_cursor(void)
{
    open_options(false, false);
    memset(ram + 0x2804 + 0x3E0, 0xFF, 16 * 0x60); /* no letter is to be seen */
    for (int length = 0; length < 2; length++) {
        go_to(true);
        if (length)
            enter("a");
        quit();
        assert(!launch());
        assert(count_pixels(0, SCREEN_H, 0xAA, 0xBB, 0xDD) == LETTER / 4);
        assert(count_pixels(86, 88, 0xAA, 0xBB, 0xDD) == LETTER / 4);
    }
    go_to(false);
    quit();
    assert(!launch() && !count_pixels(0, SCREEN_H, 0xAA, 0xBB, 0xDD));
    shell_close();
}

/* Before the game, so they're there though that's killed. */
static void test_the_options_are_saved_when_the_launch_screen_ends(void)
{
    static const SDL_Scancode Change[] = {
        SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN,   SDL_SCANCODE_RETURN, SDL_SCANCODE_LEFT,
        SDL_SCANCODE_UP,   SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE};
    for (int play = 0; play < 2; play++) {
        assert(config_save(CONFIG, &(ShellConfig){"/remembered.stx", false, false}));
        start_again();
        open_launch_screen();
        for (int i = 0; i < (int)SDL_arraysize(Change); i++)
            press(Change[i], 0, false);
        for (int i = 0; i < (play ? 2 : 1); i++) /* from OPTIONS */
            press(play ? SDL_SCANCODE_UP : SDL_SCANCODE_DOWN, 0, false);
        press(SDL_SCANCODE_RETURN, 0, false);
        assert(launch() == play);
        assert(config_is(CONFIG, "/remembered.stx", true, true));
        shell_close();
    }
    start_with(false, false);
    SDL_Quit();
}

/* With a folder in the config's place when the launch screen ends */
static void test_options_that_couldnt_be_saved_are_saved_when_the_shell_closes(void)
{
    static const SDL_Scancode swap[] = {SDL_SCANCODE_LEFT, 0};
    open_options(false, false);
    assert(SDL_RemovePath(CONFIG) && SDL_CreateDirectory(CONFIG));
    in_options(swap);
    assert(SDL_RemovePath(CONFIG));
    shell_close();
    assert(config_is(CONFIG, NULL, true, false));
    start_with(false, false);
    SDL_Quit();
}

/* Fires once the log has run out. */
static void a_late_player(void)
{
    if (Frame == 105)
        press(SDL_SCANCODE_LSHIFT, 0, false);
    if (Frame == 106)
        assert(Joystick[1] == FIRE && !Joystick[0]), release(SDL_SCANCODE_LSHIFT);
    nobody();
}

/* The log has the joysticks as the game got them. */
static void test_a_replay_doesnt_depend_on_the_swap(void)
{
    uint8_t played[32];
    start_with(true, false);
    assert(play_empty(a_game, NULL));
    sha256(ram, RAM_SIZE, played);
    shell_close();
    assert(file_is(SESSION,
                   "# The input log of a game in the port, in the format of tools/capture.c\n"
                   "KEY 20 19\nKEY 24 99\nJOY 30 00 80\nJOY 33 00 82\nJOY 40 00 00\nEND 100\n"));
    assert(play_empty(a_late_player, SESSION)); /* who's player 1 then, by the swap */
    shell_close();
    assert(printed_hash(100, played));
    start_with(false, false);
    assert(play_empty(nobody, SESSION));
    shell_close();
    assert(printed_hash(100, played));
}

/* a_game, and player 1's fire on the pad */
static void a_game_with_a_pad(void)
{
    if (Frame == 1 && !Pad)
        Pad = plug_in();
    if (Frame == 10) {
        release(SDL_SCANCODE_M);
        release(SDL_SCANCODE_LSHIFT);
    }
    if (Frame == 12 || Frame == 60)
        button(Pad, SDL_GAMEPAD_BUTTON_SOUTH, false);
    if (Frame == 50)
        button(Pad, SDL_GAMEPAD_BUTTON_SOUTH, true);
    a_game();
}

/* Though what was pressed there is still held when the game starts. The pad works in both. */
static void test_the_launch_screen_makes_no_difference_to_the_game(void)
{
    static const SDL_GamepadButton Fire[] = {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_INVALID};
    static const char Log[] =
        "# The input log of a game in the port, in the format of tools/capture.c\n"
        "KEY 20 19\nKEY 24 99\nJOY 30 80 00\nJOY 33 82 00\nJOY 40 00 00\n"
        "JOY 50 00 80\nJOY 60 00 00\nEND 100\n";
    uint8_t without[32], with[32];
    Pad = NULL;
    assert(play_empty(a_game_with_a_pad, NULL));
    sha256(ram, RAM_SIZE, without);
    unplug(Pad);
    shell_close();
    assert(file_is(SESSION, Log));

    in_a_hurry(a_game_with_a_pad);
    memset(ram, 0, RAM_SIZE);
    assert(shell_open());
    press(SDL_SCANCODE_M, 0, false);
    press(SDL_SCANCODE_LSHIFT, 0, false);
    assert(launch_with_pad(Fire));
    assert(!SDL_WasInit(SDL_INIT_AUDIO)); /* the sound starts with the game */
    assert(shell_play(NULL, false, NULL, &Places));
    game_over();
    sha256(ram, RAM_SIZE, with);
    unplug(Pad);
    shell_close();
    assert(file_is(SESSION, Log));
    assert(!memcmp(with, without, sizeof with));
}

/* --- Network games. This process is the netplay host, and the joiner is another one of it, which
   runs the function with the same name in Joiners. They need no disk image. --- */

#define NET_TEST_PORT 47778 /* test_net has another one */
#define QUOTED(number) QUOTED_AS_IT_IS(number)
#define QUOTED_AS_IT_IS(number) #number
#define NET_TEST_ADDRESS "127.0.0.1:" QUOTED(NET_TEST_PORT)

static const char *Self;  /* this program */
static uint8_t Noted[32]; /* a hash of the memory at a frame that both get to */
static const uint8_t Packs[32] = {1, 2, 3};

static void set_drop(const char *percent)
{
#ifdef _WIN32
    _putenv_s("RODLAND_NET_DROP", percent);
#else
    setenv("RODLAND_NET_DROP", percent, 1);
#endif
}

static Net *open_netplay_host(void)
{
    char err[200];
    Net *n =
        net_host(NET_TEST_PORT, 2, Packs, disk + HISCORE_SECTOR * SECTOR_SIZE, err, sizeof err);
    if (!n)
        SDL_Log("%s", err);
    assert(n);
    return n;
}

static Net *open_joiner(const uint8_t packs[32])
{
    char err[200];
    Net *n = net_join(NET_TEST_ADDRESS, packs, err, sizeof err);
    assert(n);
    return n;
}

/* Starts the joiner's side of a test. */
static FILE *start_joiner(const char *test, const char *drop)
{
    char command[2048];
    SDL_snprintf(command, sizeof command, COMMAND, Self, test, drop);
    FILE *joiner = popen(command, "r");
    assert(joiner);
    return joiner;
}

static const char *hex(const uint8_t hash[32])
{
    static char text[65];
    for (int i = 0; i < 32; i++)
        SDL_snprintf(text + 2 * i, 3, "%02x", hash[i]);
    return text;
}

/* Waits until the joiner is through, and nothing of its own has failed. Whether it has noted the
   same memory as this process. */
static bool joiner_ends(FILE *joiner)
{
    char line[256];
    bool same = fgets(line, sizeof line, joiner) && !strncmp(line, hex(Noted), 64);
    while (fgets(line, sizeof line, joiner))
        ;
    assert(pclose(joiner) == 0);
    return same;
}

/* One that doesn't come, because its process has failed, can't hold up the test for good. */
static Uint32 SDLCALL too_long(void *userdata, SDL_TimerID id, Uint32 interval)
{
    (void)userdata, (void)id, (void)interval;
    quit();
    return 0;
}

static bool netplay_host_game(void (*player)(void))
{
    SDL_TimerID timer = SDL_AddTimer(60000, too_long, NULL);
    bool ok = play_in(open_netplay_host(), player, NULL);
    SDL_RemoveTimer(timer);
    return ok;
}

/* ...and from here on, the same from the launch screen. These pick START in a form. */
static void enter_test_port(void)
{
    for (int i = 0; i < 4; i++)
        press(SDL_SCANCODE_BACKSPACE, 0, false);
    enter(QUOTED(NET_TEST_PORT));
}

/* With the same delay as open_netplay_host */
static void host_on_the_launch_screen(void)
{
    go_to(false);
    press(SDL_SCANCODE_UP, 0, false);
    press(SDL_SCANCODE_RIGHT, 0, false);
    press(SDL_SCANCODE_RIGHT, 0, false);
    press(SDL_SCANCODE_UP, 0, false);
    enter_test_port();
    press(SDL_SCANCODE_UP, 0, false);
    press(SDL_SCANCODE_RETURN, 0, false);
}

/* From the field, with the port typed after the address */
static void join_on_the_launch_screen(void)
{
    go_to(true);
    enter(NET_TEST_ADDRESS);
    press(SDL_SCANCODE_RETURN, 0, false);
}

static bool play_from_the_launch_screen(void (*start)(void), void (*player)(void))
{
    Net *net;
    SDL_TimerID timer = SDL_AddTimer(60000, too_long, NULL);
    in_a_hurry(player);
    memset(ram, 0, RAM_SIZE);
    assert(shell_open());
    start();
    assert(shell_launch(&net) && net && net_connected(net));
    assert(!takes_text());
    bool ok = shell_play(NULL, false, net, &Places);
    game_over();
    SDL_RemoveTimer(timer);
    return ok;
}

/* On either side: a key and both pads, with these frames after the start, and the memory's hash.
   The key for the game is pressed on both at once. */
static void play_a_bit(long start, SDL_Scancode key)
{
    static SDL_Joystick *pads[2];
    if (Frame == 1)
        pads[0] = plug_in(), pads[1] = plug_in();
    if (Frame == 20)
        press(key, 0, false);
    if (Frame == 24)
        release(key);
    switch (Frame - start) {
    case 0:
        press(SDL_SCANCODE_LSHIFT, 0, false);
        break;
    case 10:
        release(SDL_SCANCODE_LSHIFT);
        break;
    case 20:
        button(pads[0], SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
        break;
    case 24:
        button(pads[1], SDL_GAMEPAD_BUTTON_DPAD_UP, true);
        break;
    case 30:
        unplug(pads[0]);
        unplug(pads[1]);
    }
    if (Frame == 140)
        sha256(ram, RAM_SIZE, Noted);
}

/* What both have of that, two frames later */
#define NET_GAME                                                                                   \
    "# The input log of a game in the port, in the format of tools/capture.c\n"                    \
    "KEY 22 19\nKEY 23 32\nKEY 26 99\nKEY 27 B2\n"                                                 \
    "JOY 32 00 80\nJOY 36 80 80\nJOY 42 80 00\nJOY 46 00 00\n"                                     \
    "JOY 52 00 04\nJOY 56 04 05\nJOY 60 05 05\nJOY 62 05 00\nJOY 66 00 00\nEND "

static bool file_starts(const char *path, const char *text)
{
    char *file = SDL_LoadFile(path, NULL);
    bool same = file && !strncmp(file, text, strlen(text));
    SDL_Log("%s: %s", path, file ? file : SDL_GetError());
    SDL_free(file);
    return same;
}

static void netplay_hosts_bit(void)
{
    play_a_bit(30, SDL_SCANCODE_P);
    if (Frame == 150)
        quit();
}

static void joiners_bit(void) { play_a_bit(34, SDL_SCANCODE_M); }

/* The netplay host's high scores in test_two_processes_play_the_same_game */
#define NETPLAY_HOSTS_HISCORES 0x5A

static void joiner_has_played_the_same_game(void)
{
    shell_close();
    assert(strstr(Said, "delay 2 frames (40 ms)") && strstr(Said, GONE));
    for (unsigned i = 0; i < SECTOR_SIZE; i++)
        assert(disk[HISCORE_SECTOR * SECTOR_SIZE + i] == NETPLAY_HOSTS_HISCORES);
    puts(hex(Noted));
}

/* The netplay host quits first. */
static void join_the_same_game(void)
{
    assert(!play_in(open_joiner(Packs), joiners_bit, NULL));
    joiner_has_played_the_same_game();
}

static void join_the_same_game_from_the_launch_screen(void)
{
    assert(!play_from_the_launch_screen(join_on_the_launch_screen, joiners_bit));
    joiner_has_played_the_same_game();
}

/* The netplay host has the players swapped, and the joiner doesn't. */
static void test_two_processes_play_the_same_game(const char *drop, bool launched)
{
    char log[256];
    remove_stop_logs();
    start_with(true, false);
    memset(disk + HISCORE_SECTOR * SECTOR_SIZE, NETPLAY_HOSTS_HISCORES, SECTOR_SIZE);
    set_drop(drop);
    FILE *joiner = start_joiner(launched ? "launch" : "play", drop);
    assert(launched ? play_from_the_launch_screen(host_on_the_launch_screen, netplay_hosts_bit)
                    : netplay_host_game(netplay_hosts_bit));
    set_drop("0");
    assert(joiner_ends(joiner));
    shell_close();
    assert(strstr(Said, "delay 2 frames (40 ms)") && !strstr(Said, GONE));
    assert(file_starts(FOLDER "net-host.log", NET_GAME));
    assert(stop_logs("stop-*.log", log) == 1 && stop_logs("stop-join-*.log", log) == 1);
    assert(file_starts(log, NET_GAME));
    remove_stop_logs();
    SDL_RemovePath(FOLDER "net-host.log");
    start_with(false, false);
    SDL_Quit();
}

static void idle(void) {}

/* Plays until the joiner's process has something happen, and looks at how the game has stopped for
   both: with this reason, over the picture, and with a log for each. */
static void both_stop(const char *test, void (*player)(void), const char *why)
{
    char log[256];
    remove_stop_logs();
    FILE *joiner = start_joiner(test, "0");
    assert(!netplay_host_game(player));
    assert(count_pixels(0, 40, 255, 255, 255) > 1000);
    joiner_ends(joiner);
    shell_close();
    assert(strstr(Said, why));
    assert(stop_logs("stop-host-*.log", log) == 1 && stop_logs("stop-join-*.log", log) == 1);
    remove_stop_logs();
}

static void leave_at_100(void)
{
    if (Frame == 100)
        quit();
}

static void join_and_leave(void)
{
    SDL_RemovePath(FOLDER "net-join.log");
    assert(play_in(open_joiner(Packs), leave_at_100, NULL));
    shell_close();
    assert(file_starts(FOLDER "net-join.log", "# The input log of a game in the port, in the "
                                              "format of tools/capture.c\nEND 100\n"));
    SDL_RemovePath(FOLDER "net-join.log");
}

static void go_ones_own_way(void)
{
    if (Frame == 120)
        ram[0x60000] ^= 1;
}

static void join_one_that_parts(void)
{
    assert(!play_in(open_joiner(Packs), idle, NULL));
    shell_close();
    assert(strstr(Said, PARTED "150"));
}

static void join_one_that_stops(void)
{
    assert(!play_in(open_joiner(Packs), a_game_that_stops, NULL));
    shell_close();
    assert(strstr(Said, STOP));
}

static void test_a_network_game_stops_for_both_with_the_reason(void)
{
    char log[256];
    remove_stop_logs();
    FILE *joiner = start_joiner("leave", "0");
    assert(!netplay_host_game(idle));
    joiner_ends(joiner);
    shell_close();
    assert(strstr(Said, GONE) && stop_logs("stop-*.log", log) == 1);
    both_stop("part", go_ones_own_way, PARTED "150");
    both_stop("stop", firing_stops_it, STOP);
}

static SDL_AtomicInt Pumping;

/* A thread's: the other end of a connection, without a game */
static int SDLCALL pump(void *net)
{
    while (SDL_GetAtomicInt(&Pumping)) {
        net_pump(net, SDL_GetTicks());
        SDL_Delay(1);
    }
    return 0;
}

static void test_a_joiner_that_is_turned_away_is_told_why(void)
{
    static const uint8_t other[32] = {9};
    Net *netplay_host = open_netplay_host();
    SDL_SetAtomicInt(&Pumping, 1);
    SDL_Thread *thread = SDL_CreateThread(pump, "netplay host", netplay_host);
    SDL_RemovePath(FOLDER "net-join.log");
    assert(!play_in(open_joiner(other), idle, NULL));
    SDL_SetAtomicInt(&Pumping, 0);
    SDL_WaitThread(thread, NULL);
    net_close(netplay_host, NULL);
    shell_close();
    assert(strstr(Said, "the host has another disk image"));
    assert(!SDL_GetPathInfo(FOLDER "net-join.log", NULL)); /* there was no game */
}

/* To the form, where START is still picked */
static void test_going_back_from_the_wait_frees_the_port(void)
{
    static const SDL_GamepadButton Pads[] = {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST,
                                             SDL_GAMEPAD_BUTTON_EAST,  SDL_GAMEPAD_BUTTON_EAST,
                                             SDL_GAMEPAD_BUTTON_EAST,  SDL_GAMEPAD_BUTTON_INVALID};
    open_options(false, false);
    host_on_the_launch_screen();
    press(SDL_SCANCODE_ESCAPE, 0, false);
    press(SDL_SCANCODE_RETURN, 0, false);
    quit();
    assert(!launch() && !strcmp(shown(96, PICKED), "          WAITING FOR A PLAYER"));
    host_on_the_launch_screen();
    press(SDL_SCANCODE_ESCAPE, 0, false);
    assert(form_is((const char *[]){"              PORT  " QUOTED(NET_TEST_PORT),
                                    "              DELAY <   2>", "              START"},
                   2));
    host_on_the_launch_screen();
    press(SDL_SCANCODE_ESCAPE, 0, false);
    assert(!launch_with_pad(Pads)); /* from the form there, the third one back quits */
    unplug(Pad);

    join_on_the_launch_screen(); /* where nobody is */
    quit();
    assert(!launch() && !strcmp(shown(96, PICKED), "         CONNECTING TO THE HOST"));
    join_on_the_launch_screen();
    press(SDL_SCANCODE_ESCAPE, 0, false);
    assert(join_form_is("127.0.0.1", QUOTED(NET_TEST_PORT), 0));
    shell_close();
}

/* Whether that's in the line below the form, in red */
static bool wrong_is(const char *why, const char *more)
{
    const char *line = shown(152, WRONG);
    if (strcmp(line + strspn(line, " "), why))
        return false;
    line = shown(168, WRONG);
    return !strcmp(line + strspn(line, " "), more);
}

static Net *InTheWay; /* the connection that has the port, or NULL */

/* The player, when START has failed: picks it again if they can do something about it, and then
   closes the window. */
static void SDLCALL see_it_fail(void *userdata, int category, SDL_LogPriority priority,
                                const char *text)
{
    SDL_GetDefaultLogOutputFunction()(userdata, category, priority, text);
    if (strncmp(text, "rodland: ", 9) != 0)
        return;
    if (InTheWay) {
        net_close(InTheWay, NULL);
        press(SDL_SCANCODE_RETURN, 0, false);
    }
    InTheWay = NULL;
    quit();
}

static void fill_in_and_start(const char *address, const char *port)
{
    go_to(address);
    if (address)
        enter(address);
    press(address ? SDL_SCANCODE_DOWN : SDL_SCANCODE_UP, 0, false);
    if (!address)
        press(SDL_SCANCODE_UP, 0, false);
    for (int i = 0; i < 4; i++)
        press(SDL_SCANCODE_BACKSPACE, 0, false);
    enter(port);
    press(SDL_SCANCODE_RETURN, 0, false);
}

#define BAD_PORT "THE PORT HAS TO BE FROM 1 TO 65535"

/* One of them takes 5 seconds. */
static void test_what_goes_wrong_is_on_the_form_with_the_fields_as_they_were(void)
{
    static const struct {
        const char *address, *port, *why;
        bool at_once; /* without trying */
    } Tries[] = {
        {"", "7777", "TYPE THE HOST'S ADDRESS", true},
        {":7800", "7777", "THAT ISN'T AN ADDRESS", true},
        {"127.0.0.1:655350", "7777", BAD_PORT, true},
        {"127.0.0.1:78X00", "7777", BAD_PORT, true},
        {"127.0.0.1:", "7777", BAD_PORT, true},
        {"127.0.0.1", "0", BAD_PORT, true},
        {"127.0.0.1", "", BAD_PORT, true},
        {"127.0.0.1", "65536", BAD_PORT, true},
        {"NOBODY.INVALID", "7777", "CAN'T FIND NOBODY.INVALID", false},
        {"127.0.0.1", "47779", "NO ANSWER FROM THE HOST", false},
        {"127.0.0.1", QUOTED(NET_TEST_PORT), "THE HOST HAS ANOTHER DISK IMAGE", false},
    };
    Net *netplay_host = open_netplay_host();
    SDL_SetAtomicInt(&Pumping, 1);
    SDL_Thread *thread = SDL_CreateThread(pump, "netplay host", netplay_host);
    open_options(false, false);
    SDL_SetLogOutputFunction(see_it_fail, NULL);
    for (int i = 0; i < (int)SDL_arraysize(Tries); i++) {
        fill_in_and_start(Tries[i].address, Tries[i].port);
        if (Tries[i].at_once)
            quit();
        assert(!launch() && join_form_was(Tries[i].address, Tries[i].port, 1));
        assert(wrong_is(Tries[i].why, ""));
    }
    SDL_SetAtomicInt(&Pumping, 0);
    SDL_WaitThread(thread, NULL);

    fill_in_and_start(NULL, QUOTED(NET_TEST_PORT));
    InTheWay = NULL;
    assert(!launch());
    assert(wrong_is("UDP PORT " QUOTED(NET_TEST_PORT) " IS TAKEN BY ANOTHER", "PROGRAM"));
    fill_in_and_start(NULL, QUOTED(NET_TEST_PORT));
    InTheWay = netplay_host;
    assert(!launch() && !strcmp(shown(96, PICKED), "          WAITING FOR A PLAYER"));
    assert(wrong_is("", ""));
    SDL_SetLogOutputFunction(SDL_GetDefaultLogOutputFunction(), NULL);

    fill_in_and_start(NULL, "0");
    press(SDL_SCANCODE_DOWN, 0, false); /* it stays there */
    quit();
    assert(!launch() && wrong_is(BAD_PORT, ""));
    fill_in_and_start(NULL, "0");
    press(SDL_SCANCODE_BACKSPACE, 0, false); /* until it's corrected */
    assert(form_is(
        (const char *[]){"              PORT", "              DELAY <AUTO>", "              START"},
        0));
    assert(wrong_is("", "") && !strcmp(shown(152, HINT), "          THE PORT TO WAIT ON"));
    fill_in_and_start(NULL, "0");
    press(SDL_SCANCODE_BACKSPACE, 0, false);
    enter(QUOTED(NET_TEST_PORT));
    press(SDL_SCANCODE_RETURN, 0, false);
    quit();
    assert(!launch() && !strcmp(shown(96, PICKED), "          WAITING FOR A PLAYER"));
    fill_in_and_start(NULL, "0");
    press(SDL_SCANCODE_ESCAPE, 0, false);
    press(SDL_SCANCODE_RETURN, 0, false); /* in again */
    quit();
    assert(!launch() && wrong_is("", ""));
    shell_close();
}

static void test_the_window_works_while_it_waits_for_a_joiner(void)
{
    SDL_RemovePath(FOLDER "net-host.log");
    headless("none");
    assert(shell_open());
    quit();
    assert(shell_play(NULL, false, open_netplay_host(), &Places));
    assert(count_pixels(0, 40, 255, 255, 255) > 1000); /* it says that it waits */
    press(SDL_SCANCODE_F11, 0, false);
    press(SDL_SCANCODE_Q, SDL_KMOD_LCTRL, false);
    assert(shell_play(NULL, false, open_netplay_host(), &Places)); /* the port is free again */
    assert(fullscreen());
    shell_close();
    assert(!SDL_GetPathInfo(FOLDER "net-host.log", NULL));
    start_with(false, false);
    SDL_Quit();
}

/* A thread's: a joiner that has no inputs, and a moment later the netplay host's player at the
   window */
static int SDLCALL hold_up(void *unused)
{
    Net *joiner = open_joiner(Packs);
    Uint64 since = 0;
    bool pressed = false;
    (void)unused;
    while (!net_over(joiner)) {
        net_pump(joiner, SDL_GetTicks());
        if (!since && net_connected(joiner))
            since = SDL_GetTicks();
        if (since && !pressed && SDL_GetTicks() - since > 300) {
            press(SDL_SCANCODE_F11, 0, false);
            quit();
            pressed = true;
        }
        SDL_Delay(1);
    }
    net_close(joiner, NULL);
    return 0;
}

static void test_the_window_works_while_the_game_waits_for_the_other_one(void)
{
    unsigned times = 0, all = 0, longest = 0;
    SDL_Thread *joiner = SDL_CreateThread(hold_up, "joiner", NULL);
    assert(netplay_host_game(idle) && fullscreen());
    shell_close();
    SDL_WaitThread(joiner, NULL);
    const char *waits = strstr(Said, "waits for the other player: ");
    assert(waits && SDL_sscanf(waits, "waits for the other player: %u, %u ms in all, %u ms at most",
                               &times, &all, &longest) == 3);
    assert(times == 1 && all > 0 && longest == all);
    SDL_RemovePath(FOLDER "net-host.log");
    start_with(false, false);
    SDL_Quit();
}

static void join_a_real_game(void);
static void join_a_real_game_from_the_launch_screen(void);

static const struct {
    const char *test;
    void (*run)(void);
} Joiners[] = {
    {"play", join_the_same_game},
    {"real", join_a_real_game},
    {"leave", join_and_leave},
    {"part", join_one_that_parts},
    {"stop", join_one_that_stops},
    {"launch", join_the_same_game_from_the_launch_screen},
    {"real-launch", join_a_real_game_from_the_launch_screen},
};

static int run_joiner(const char *test, const char *drop)
{
    set_drop(drop);
    for (int i = 0; i < (int)SDL_arraysize(Joiners); i++)
        if (!strcmp(Joiners[i].test, test)) {
            Joiners[i].run();
            return 0;
        }
    return 1;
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
    static const char *const Wrong[][7] = {
        {"--nothing"},
        {"--log"},
        {"--log", "--hash-at-end"},
        {"--hash-at-end"},
        {"--hash-at-end", BAD},
        {BAD, BAD},
        {"--log", SESSION, "--log", SESSION, BAD},
        {"--host", "0"},
        {"--host", "65536"},
        {"--host", "99999999999999999999"},
        {"--host", "7800", BAD, BAD},
        {"--host", "--delay"},
        {"--host", "--delay", "31"},
        {"--host", "--delay", "-1"},
        {"--host", "--delay", BAD},
        {"--host", "--delay", "3", "--delay", "9", BAD},
        {"--delay", "5", BAD},
        {"--join"},
        {"--join", "--delay", "5"},
        /* these don't go together */
        {"--host", "--join", "127.0.0.1", BAD},
        {"--join", "127.0.0.1", "--delay", "5", BAD},
        {"--join", "127.0.0.1", "--no-hiscores", BAD},
        {"--host", "--log", SESSION, BAD},
        {"--join", "127.0.0.1", "--log", SESSION, BAD},
        {"--host", "--hash-at-end", BAD},
    };
    static const char *const Right[][7] = {
        {BAD},
        {"--no-hiscores", BAD},
        {"--log", SESSION, BAD},
        {BAD, "--no-hiscores", "--hash-at-end", "--log", SESSION},
        {"--host", BAD},
        {"--host", "65535", "--delay", "0", "--no-hiscores", BAD},
        {BAD, "--delay", "30", "--host"},
        {"--join", "127.0.0.1", BAD},
        {BAD, "--join", "[::1]:7800"},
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
    assert(shell_disk(Image, &Places, true));
    open_shell();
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
    assert(shell_disk(Image, &Places, true));
    open_shell();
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

typedef struct {
    long frame;
    SDL_Scancode key;
    bool down;
} key_at;

/* Presses and releases those that are for this frame. */
static void type(const key_at *keys, int n)
{
    for (int i = 0; i < n; i++)
        if (keys[i].frame == Frame)
            keys[i].down ? press(keys[i].key, 0, false) : release(keys[i].key);
}

/* Del while the game starts has it write a new table of high scores. Then player 2 starts a game,
   and pauses it in the first level. */
static void a_real_game(void)
{
    static const key_at Keys[] = {
        {1, SDL_SCANCODE_DELETE, true},    {1000, SDL_SCANCODE_DELETE, false},
        {1900, SDL_SCANCODE_RSHIFT, true}, {1908, SDL_SCANCODE_RSHIFT, false},
        {3700, SDL_SCANCODE_LEFT, true},   {3760, SDL_SCANCODE_LEFT, false},
        {3770, SDL_SCANCODE_LSHIFT, true}, {3774, SDL_SCANCODE_LSHIFT, false},
        {3790, SDL_SCANCODE_P, true},      {3794, SDL_SCANCODE_P, false},
    };
    type(Keys, (int)SDL_arraysize(Keys));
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

/* A key for the launch screen, before run_main */
static void press_first(SDL_Scancode k)
{
    assert(SDL_Init(SDL_INIT_EVENTS));
    press(k, 0, false);
    release(k);
}

static void test_quit_leaves_no_session_log(void)
{
    const char *args[] = {Image, NULL};
    SDL_RemovePath(SESSION);
    press_first(SDL_SCANCODE_ESCAPE);
    assert(run_main(nobody, args) == 0);
    assert(!SDL_GetPathInfo(SESSION, NULL));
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
    press_first(SDL_SCANCODE_RETURN);
    assert(run_main(a_real_game, args) == 0);
    assert(rd32(rd32(HISCORE_LIST) + 0x12) == 100000 &&
           !memcmp(sector + 10, "\x00\x01\x86\xA0", 4));
    assert(saved((const uint8_t *)Mine));
    sha256(ram, RAM_SIZE, played);

    memcpy(args, Replayed, sizeof Replayed);
    args[3] = Image;
    press_first(SDL_SCANCODE_ESCAPE); /* it would quit on the launch screen */
    assert(run_main(until_3810, args) == 0);
    assert(printed_hash(3800, played));
    assert(!memcmp(sector + 10, "\x00\x01\x86\xA0", 4) && saved((const uint8_t *)Mine));

    args[0] = Image, args[1] = NULL; /* and without either, they're saved */
    press_first(SDL_SCANCODE_RETURN);
    assert(run_main(a_real_game, args) == 0);
    assert(saved(sector));
    SDL_RemovePath(HISCORES);
}

/* --- A network game with the disk image, where each side may start from the command line or from
   the launch screen --- */

static const char NetplayHostsTable[SECTOR_SIZE] = "the netplay host's high scores";

/* On either side, in the first level, where the joiner has paused it */
static void note_a_real_game(void)
{
    if (Frame != 3800)
        return;
    assert(rd16(PLAYER_1_IN) == 0xFF00 && rd16(PLAYER_2_IN) == 0xFF00);
    sha256(ram, RAM_SIZE, Noted);
}

static void netplay_hosts_real_game(void)
{
    static const key_at Keys[] = {
        {1900, SDL_SCANCODE_LSHIFT, true},
        {1908, SDL_SCANCODE_LSHIFT, false},
        {3700, SDL_SCANCODE_RIGHT, true},
        {3760, SDL_SCANCODE_RIGHT, false},
    };
    type(Keys, (int)SDL_arraysize(Keys));
    note_a_real_game();
    if (Frame == 3810)
        press(SDL_SCANCODE_Q, SDL_KMOD_LCTRL, false);
}

static void joiners_real_game(void)
{
    static const key_at Keys[] = {
        {1, SDL_SCANCODE_DELETE, true},    {1000, SDL_SCANCODE_DELETE, false},
        {1900, SDL_SCANCODE_RSHIFT, true}, {1908, SDL_SCANCODE_RSHIFT, false},
        {3700, SDL_SCANCODE_LEFT, true},   {3760, SDL_SCANCODE_LEFT, false},
        {3790, SDL_SCANCODE_P, true},      {3794, SDL_SCANCODE_P, false},
    };
    if (Frame == 1)
        assert(!memcmp(disk + HISCORE_SECTOR * SECTOR_SIZE, NetplayHostsTable, SECTOR_SIZE));
    type(Keys, (int)SDL_arraysize(Keys));
    note_a_real_game();
}

#define JOINERS_FOLDER FOLDER "joiner/"

static void play_the_joiners_real_game(const char *const *args)
{
    static const char Mine[SECTOR_SIZE] = "the joiner's own";
    size_t size;
    Places.prefs = JOINERS_FOLDER;
    assert(SDL_CreateDirectory(JOINERS_FOLDER));
    assert(SDL_SaveFile(JOINERS_FOLDER "hiscores.dat", Mine, sizeof Mine));
    assert(run_main(joiners_real_game, args) == 1);
    assert(strstr(Said, GONE) && strstr(Said, "delay 2 frames") && !strstr(Said, "ping "));
    void *file = SDL_LoadFile(JOINERS_FOLDER "hiscores.dat", &size);
    assert(file && size == sizeof Mine && !memcmp(file, Mine, size));
    SDL_free(file);
    puts(hex(Noted));
}

static void join_a_real_game(void)
{
    const char *args[] = {"--join", NET_TEST_ADDRESS, SDL_getenv("RODLAND_DISK"), NULL};
    play_the_joiners_real_game(args);
}

static void join_a_real_game_from_the_launch_screen(void)
{
    const char *args[] = {SDL_getenv("RODLAND_DISK"), NULL};
    assert(SDL_Init(SDL_INIT_EVENTS));
    join_on_the_launch_screen();
    play_the_joiners_real_game(args);
}

/* Each side has keys for its own player. The joiner's Del has the game write a new table of high
   scores on both, which is only for the netplay host's file. */
static void test_a_real_network_game(bool launched, const char *joiners)
{
    const char *flags[] = {"--host", QUOTED(NET_TEST_PORT), Image, NULL};
    const char *const *args = launched ? flags + 2 : flags;
    const uint8_t *sector = disk + HISCORE_SECTOR * SECTOR_SIZE;
    assert(SDL_SaveFile(HISCORES, NetplayHostsTable, sizeof NetplayHostsTable));
    if (launched) {
        assert(SDL_Init(SDL_INIT_EVENTS));
        fill_in_and_start(NULL, QUOTED(NET_TEST_PORT));
    }
    FILE *joiner = start_joiner(joiners, "0");
    assert(run_main(netplay_hosts_real_game, args) == 0);
    assert(strstr(Said, "ping ") && strstr(Said, "delay 2 frames")); /* it has measured */
    assert(joiner_ends(joiner));
    assert(!memcmp(sector + 10, "\x00\x01\x86\xA0", 4) && saved(sector)); /* 100,000 */
    SDL_RemovePath(HISCORES);
}

/* The reason is for the player, and the exit code is 1. The last one takes 5 seconds. */
static void test_a_network_game_that_cant_start_says_why(void)
{
    static const struct {
        const char *flag, *value, *why;
    } Tries[] = {
        {"--host", QUOTED(NET_TEST_PORT), "UDP port " QUOTED(NET_TEST_PORT) " is taken by another"},
        {"--join", "nobody.invalid", "can't find nobody.invalid"},
        {"--join", "127.0.0.1:0", "the port has to be from 1 to 65535"},
        {"--join", "127.0.0.1:47779", "no answer from the host"},
    };
    Net *other = open_netplay_host();
    SDL_RemovePath(SESSION);
    for (int i = 0; i < (int)SDL_arraysize(Tries); i++) {
        const char *args[] = {Tries[i].flag, Tries[i].value, Image, NULL};
        assert(run_main(idle, args) == 1 && strstr(Said, Tries[i].why));
    }
    net_close(other, NULL);
    assert(!SDL_GetPathInfo(SESSION, NULL)); /* and no other game has started */
}

/* With a folder where the new file goes first. It's tried again after a while, and when the shell
   closes. */
static void test_high_scores_last_though_a_save_fails(void)
{
    uint8_t *sector = disk + HISCORE_SECTOR * SECTOR_SIZE;
    SDL_RemovePath(HISCORES);
    assert(shell_disk(Image, &Places, true));
    open_shell();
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
    Self = argv[0];
    if (argc > 3 && !strcmp(argv[1], "joiner"))
        return run_joiner(argv[2], argv[3]);
    if (argc > 1 && !strcmp(argv[1], "data")) {
        Image = SDL_getenv("RODLAND_DISK");
        if (!Image || !*Image)
            return 77;
        Image = SDL_strdup(Image); /* SDL_Quit frees the other one */
        headless("none");
        test_the_first_place_with_the_disk_image_wins();
        test_another_disk_image_keeps_the_options();
        test_a_relative_path_is_remembered_as_an_absolute_one();
        SDL_Quit();
        headless("none");
        test_the_game_can_be_played();
        headless("none");
        test_high_scores_last();
        headless("none");
        test_high_scores_last_though_a_save_fails();
        test_quit_leaves_no_session_log();
        test_a_replay_and_no_hiscores_leave_the_high_scores_alone();
        test_a_real_network_game(false, "real");
        test_a_real_network_game(true, "real");
        test_a_real_network_game(false, "real-launch");
        test_a_network_game_that_cant_start_says_why();
        return 0;
    }
    static const char *const Drivers[] = {"none", "dummy"}; /* SDL's timer paces, and the device */
    for (int i = 0; i < 2; i++) {
        headless(Drivers[i]);
        Clock = 0;
        open_shell();
        test_a_frame_takes_its_time();
        shell_close();
    }
    headless("none");
    open_shell();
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
    test_the_config_keeps_the_path_and_the_options();
    headless("none");
    test_a_bad_file_on_the_command_line_is_an_error();
    test_with_no_file_anywhere_the_player_is_asked();
    test_a_file_that_cant_be_used_leads_to_the_next_place();
    SDL_Quit();
    test_swapped_the_first_pad_plays_player_2_and_the_rest_player_1();
    test_the_window_opens_as_it_was_left();
    test_a_game_is_written_down();
    test_a_replay_has_the_games_memory();
    test_the_player_takes_over_when_the_log_runs_out();
    test_a_log_that_cant_be_played_is_an_error();
    test_a_log_with_what_the_port_doesnt_write_is_played();
    test_a_stop_shows_why_and_can_be_replayed();
    test_keys_pick_play_or_quit();
    test_the_shells_keys_work_on_the_launch_screen();
    test_a_held_key_doesnt_pick();
    test_the_picked_line_stands_out();
    test_the_mouse_points_and_clicks();
    test_a_gamepad_works_on_the_launch_screen();
    test_options_has_the_players_and_the_window();
    test_the_mouse_changes_the_options();
    test_a_gamepad_changes_the_options();
    test_netplay_has_a_form_for_either_side();
    test_fields_take_what_is_typed();
    test_an_address_with_its_port_pasted_into_host_fills_both();
    test_a_picked_field_has_a_cursor();
    test_the_delay_is_auto_or_up_to_30_frames();
    test_a_line_below_says_what_the_picked_field_is_for();
    test_the_options_are_saved_when_the_launch_screen_ends();
    test_options_that_couldnt_be_saved_are_saved_when_the_shell_closes();
    test_a_replay_doesnt_depend_on_the_swap();
    test_the_launch_screen_makes_no_difference_to_the_game();
    test_two_processes_play_the_same_game("0", false);
    test_two_processes_play_the_same_game("20", false);
    test_two_processes_play_the_same_game("0", true);
    test_going_back_from_the_wait_frees_the_port();
    test_what_goes_wrong_is_on_the_form_with_the_fields_as_they_were();
    test_a_network_game_stops_for_both_with_the_reason();
    test_a_joiner_that_is_turned_away_is_told_why();
    test_the_window_works_while_it_waits_for_a_joiner();
    test_the_window_works_while_the_game_waits_for_the_other_one();
    test_wrong_flags_print_the_usage();
    return 0;
}
