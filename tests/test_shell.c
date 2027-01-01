/* The shell, headless: SDL's dummy drivers and virtual gamepads. From the arcade port's.
   test_shell data plays the game itself through it. It exits with 77 without RODLAND_DISK. */
#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "disk.h"
#include "host.h"
#include "mem.h"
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
    SDL_Event e = {
        .key = {
            .type = SDL_EVENT_KEY_DOWN, .scancode = k, .mod = mod, .down = true, .repeat = repeat}};
    assert(SDL_PushEvent(&e));
}

static void release(SDL_Scancode k)
{
    SDL_Event e = {.key = {.type = SDL_EVENT_KEY_UP, .scancode = k}};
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

static void test_closing_the_window_quits(void)
{
    SDL_Event quit = {.type = SDL_EVENT_QUIT};
    assert(SDL_PushEvent(&quit));
    assert(!shell_frame());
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

static void SDLCALL note(void *userdata, int category, SDL_LogPriority priority, const char *text)
{
    SDL_strlcat(Said, text, sizeof Said);
    SDL_GetDefaultLogOutputFunction()(userdata, category, priority, text);
}

/* Looks for the disk image, with path on the command line or NULL. */
static bool find(const char *path)
{
    Asked = 0;
    Said[0] = 0;
    SDL_SetLogOutputFunction(note, NULL);
    bool ok = shell_disk(path, &Places);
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
    assert(shell_disk(Image, &Places) && shell_open());
    pads[0] = plug_in(), pads[1] = plug_in();
    for (int with = 0; with < 3; with++) {
        assert(shell_disk(Image, &Places)); /* the game has changed the memory */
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
    assert(shell_disk(Image, &Places) && shell_open());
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
    assert(shell_disk(Image, &Places));
    start_and_load_hiscores();
    assert(rd32(rd32(HISCORE_LIST) + 0x12) == 999999);

    assert(SDL_SaveFile(HISCORES, "cut short", 9));
    assert(shell_disk(Image, &Places));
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

/* With a folder where the new file goes first. It's tried again after a while, and when the shell
   closes. */
static void test_high_scores_last_though_a_save_fails(void)
{
    uint8_t *sector = disk + HISCORE_SECTOR * SECTOR_SIZE;
    SDL_RemovePath(HISCORES);
    assert(shell_disk(Image, &Places) && shell_open());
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
    test_closing_the_window_quits();
    shell_close();
    test_the_config_keeps_the_disk_images_path();
    headless("none");
    test_a_bad_file_on_the_command_line_is_an_error();
    test_with_no_file_anywhere_the_player_is_asked();
    test_a_file_that_cant_be_used_leads_to_the_next_place();
    SDL_Quit();
    return 0;
}
