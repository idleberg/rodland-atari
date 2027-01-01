/* The launch screen, cut down from the Amiga port's: its lines in the middle of a black picture,
   in the look of the game's high scores. Their font and colours come from the entry image (ADR
   0002), because the game hasn't started yet. */
#include "launcher.h"

#include "mem.h"
#include "net.h"

/* 16 bytes for a letter: its rows, and a mask with each. This is the second font. */
#define FONT (0x2804u + 0x3E0)
#define PALETTE 0x55B6u /* HiScoreShow's, with the lowest bit of each digit last */
/* HiScoreText's colours: for each row of a letter, a byte for each plane */
#define HEADING 0xE156u
#define TOP_ENTRY 0xE176u
#define OTHER_ENTRIES 0xE196u
#define LETTER 8 /* its width and its height */
#define PITCH 16 /* from line to line, as in HiScoreText */
#define COLUMNS (SCREEN_W / LETTER)
/* Where the line below a form is. If it needs another one, that's a PITCH further down. */
#define BELOW 152

/* For what a field is for, as the entry image's three are: from white, 13, to grey, 12 */
static const uint8_t Hint[4 * LETTER] = {
    0xFE, 0, 0xFF, 0xFF, 0xFC, 0, 0xFF, 0xFF, 0xF8, 0, 0xFF, 0xFF, 0xF0, 0, 0xFF, 0xFF,
    0xE0, 0, 0xFF, 0xFF, 0xC0, 0, 0xFF, 0xFF, 0x80, 0, 0xFF, 0xFF, 0x00, 0, 0xFF, 0xFF,
};

typedef enum { FIRST, OPTIONS, NETPLAY, HOSTING, JOINING, WAITING, CONNECTING, STEPS } step;
#define LINES 4      /* at most, in a step */
#define DELAY_LINE 1 /* in HOSTING, */
#define START_LINE 2 /* and there too */

#define ADDRESS_SHOWN 24 /* letters of an address: its end */
#define ADDRESS_LETTERS "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-:%[]"

/* The fields, as the player has them. With []:65535, the address is still one for net_join. */
static char Address[NET_ADDRESS_SIZE - 8], Port[6];
static int Delay;                   /* in frames, or 0 for AUTO */
static char Wrong[2 * COLUMNS + 2]; /* with them, or empty. More wouldn't fit in the two lines */

/* A line with a value has room for the longest, and a field for a cursor too, so that nothing
   moves. */
static const struct {
    const char *text; /* NULL after the last */
    launch does;
    step opens;
    int value; /* where that is */
    char *field;
    const char *hint; /* what the line is for */
} Lines[STEPS][LINES] = {
    [FIRST] = {{"PLAY", .does = LAUNCH_PLAY},
               {"NETPLAY", .opens = NETPLAY},
               {"OPTIONS", .opens = OPTIONS},
               {"QUIT", .does = LAUNCH_QUIT}},
    [OPTIONS] = {{"PLAYER 1   <        >", .does = LAUNCH_SWAP, .value = 12},
                 {"PLAYER 2   <        >", .does = LAUNCH_SWAP, .value = 12},
                 {"FULLSCREEN <        >", .does = LAUNCH_FULLSCREEN, .value = 12}},
    [NETPLAY] = {{"HOST A GAME", .opens = HOSTING}, {"JOIN A GAME", .opens = JOINING}},
    [HOSTING] = {{"PORT        ", .does = LAUNCH_NETPLAY, .value = 6, .field = Port,
                  .hint = "THE PORT TO WAIT ON"},
                 {"DELAY <    >", .value = 7},
                 {"START       ", .does = LAUNCH_NETPLAY}},
    [JOINING] = {{"HOST                          ", .does = LAUNCH_NETPLAY, .value = 5,
                  .field = Address, .hint = "THE HOST'S NAME OR IP ADDRESS"},
                 {"PORT                          ", .does = LAUNCH_NETPLAY, .value = 5,
                  .field = Port, .hint = "THE HOST'S PORT"},
                 {"START                         ", .does = LAUNCH_NETPLAY}},
    [WAITING] = {{.text = "WAITING FOR A PLAYER"}},
    [CONNECTING] = {{.text = "CONNECTING TO THE HOST"}},
};

static step Step;
static int Picked[STEPS]; /* the line in each */

static void go_to(step to)
{
    Step = to;
    *Wrong = 0;
}

static int count_lines(void)
{
    int n = 0;
    while (n < LINES && Lines[Step][n].text)
        n++;
    return n;
}

void launcher_start(void)
{
    go_to(FIRST);
    SDL_memset(Picked, 0, sizeof Picked);
    Picked[HOSTING] = START_LINE; /* the defaults will do */
    SDL_snprintf(Port, sizeof Port, "%d", NET_PORT);
    *Address = 0;
    Delay = 0;
}

static char *field(void) { return Lines[Step][Picked[Step]].field; }
static bool on_delay(void) { return Step == HOSTING && Picked[HOSTING] == DELAY_LINE; }

bool launcher_takes_text(void) { return field(); }

/* What fits of the letters that the field is for */
static void type(char *to, const char *text)
{
    const char *letters = to == Port ? "0123456789" : ADDRESS_LETTERS;
    size_t length = SDL_strlen(to), size = to == Port ? sizeof Port : sizeof Address;
    for (; *text && length + 1 < size; text++)
        if (SDL_strchr(letters, *text))
            to[length++] = *text;
    to[length] = 0;
    *Wrong = 0;
}

/* If HOST has a port too, or an address in brackets, each goes where it belongs. Otherwise nothing
   changes, and it gives back what's wrong, if anything. */
static const char *split_address(void)
{
    char copy[sizeof Address], *name, *port;
    SDL_strlcpy(copy, Address, sizeof copy);
    if (!*Address)
        return "type the host's address";
    if (!net_split(copy, &name, &port))
        return "that isn't an address";
    if (port && !net_is_port(port))
        return NET_BAD_PORT;
    SDL_strlcpy(Address, name, sizeof Address);
    if (port)
        SDL_strlcpy(Port, port, sizeof Port);
    return NULL;
}

/* The first word of it, in place of what's there */
static void paste(char *to)
{
    char *text = SDL_GetClipboardText(), *rest;
    const char *word = SDL_strtok_r(text, " \t\r\n", &rest);
    if (word) {
        *to = 0;
        type(to, word);
        if (to == Address)
            split_address(); /* what's wrong is for START */
    }
    SDL_free(text);
}

/* Where a line starts */
static int line_x(int i) { return (COLUMNS - (int)SDL_strlen(Lines[Step][i].text)) / 2 * LETTER; }
static int line_y(int i)
{
    return (SCREEN_H - LETTER - (count_lines() - 1) * PITCH) / 2 + i * PITCH;
}

/* A row of a letter, where the mask has a 0 */
static void row(video_line *to, int x, const uint8_t colours[4], uint8_t mask)
{
    for (int plane = 0; plane < 4; plane++)
        to->planes[x / 16 * 8 + (x >> 3 & 1) + 2 * plane] = (uint8_t)(colours[plane] & ~mask);
}

/* As BigGlyph. The shadow is black, and so is all that's around it: nothing to draw. The font
   has no small letters, and after its capitals there are other things. */
static void glyph(video_line *to, int x, char c, const uint8_t *colours)
{
    c = c == '[' ? '(' : c == ']' ? ')' : (char)SDL_toupper(c);
    if (c < ' ' || c > 'Z')
        return;
    for (int y = 0; y < LETTER; y++)
        row(to + y, x, colours + 4 * y, ram[FONT + c * 16 + 2 * y]);
}

static void print(video_line *to, int x, const char *s, const uint8_t *colours)
{
    for (; *s; s++, x += LETTER)
        glyph(to, x, *s, colours);
}

/* In the middle of the line below, and if it's too long, of the next one too. The rest is cut. */
static void print_below(video_line picture[SCREEN_H], const char *s, const uint8_t *colours)
{
    char line[COLUMNS + 1];
    for (int y = BELOW; *s && y <= BELOW + PITCH; y += PITCH) {
        int length = (int)SDL_strlen(s), end = COLUMNS;
        if (length > COLUMNS) {
            while (end && s[end] != ' ')
                end--;
            length = end ? end : COLUMNS;
        }
        SDL_strlcpy(line, s, (size_t)length + 1);
        print(picture + y, (COLUMNS - length) / 2 * LETTER, line, colours);
        s += length;
        s += *s == ' ';
    }
}

void launcher_draw(video_line picture[SCREEN_H], bool swap, bool fullscreen)
{
    char delay[5], hint[COLUMNS + 1] = "";
    SDL_snprintf(delay, sizeof delay, "%4d", Delay);
    const char *const values[STEPS][LINES] = {
        [OPTIONS] = {swap ? "KEYBOARD" : "GAMEPAD", swap ? "GAMEPAD" : "KEYBOARD",
                     fullscreen ? "ON" : "OFF"},
        [HOSTING] = {Port, Delay ? delay : "AUTO"},
        [JOINING] = {Address + SDL_max(SDL_strlen(Address), ADDRESS_SHOWN) - ADDRESS_SHOWN, Port},
    };
    SDL_memset(picture, 0, SCREEN_H * sizeof *picture);
    for (int y = 0; y < SCREEN_H; y++)
        for (uint32_t i = 0; i < 32; i++) { /* as ColorToSte */
            uint8_t digits = rd8(PALETTE + i);
            picture[y].palette[i] = (uint8_t)((digits & 0xEE) >> 1 | (digits & 0x11) << 3);
        }
    for (int i = 0; i < count_lines(); i++) {
        const uint8_t *colours = ram + (i == Picked[Step] ? TOP_ENTRY : OTHER_ENTRIES);
        print(picture + line_y(i), line_x(i), Lines[Step][i].text, colours);
        if (Lines[Step][i].value) {
            int x = line_x(i) + Lines[Step][i].value * LETTER;
            print(picture + line_y(i), x, values[Step][i], colours);
            if (i == Picked[Step] && field()) /* the cursor: a line under the next letter */
                for (int y = LETTER - 2; y < LETTER; y++)
                    row(picture + line_y(i) + y, x + (int)SDL_strlen(values[Step][i]) * LETTER,
                        colours + 4 * y, 0);
        }
    }
    if (on_delay())
        Delay ? SDL_snprintf(hint, sizeof hint, "INPUT DELAY: %d MS", Delay * NET_FRAME_MS)
              : SDL_strlcpy(hint, "AUTO DELAY: PICKED FROM THE PING", sizeof hint);
    else if (Lines[Step][Picked[Step]].hint)
        SDL_strlcpy(hint, Lines[Step][Picked[Step]].hint, sizeof hint);
    *Wrong ? print_below(picture, Wrong, ram + HEADING) : print_below(picture, hint, Hint);
}

/* The line at a place in the picture, or -1. A line is as high as the pitch. */
static int line_at(float x, float y)
{
    for (int i = 0; i < count_lines(); i++) {
        float left = (float)line_x(i), top = (float)(line_y(i) - (PITCH - LETTER) / 2);
        if (x >= left && x < left + (float)SDL_strlen(Lines[Step][i].text) * LETTER && y >= top &&
            y < top + PITCH)
            return i;
    }
    return -1;
}

static void move(int by)
{
    int lines = count_lines();
    Picked[Step] = (Picked[Step] + by + lines) % lines;
}

static void change_delay(int by) { Delay = (Delay + by + NET_MAX_DELAY + 1) % (NET_MAX_DELAY + 1); }

/* START, and Return in a field */
static launch start(void)
{
    const char *why = Step == JOINING ? split_address() : NULL; /* it may be typed like that too */
    if (!why && !net_is_port(Port))
        why = NET_BAD_PORT;
    if (why) {
        SDL_strlcpy(Wrong, why, sizeof Wrong);
        return LAUNCH_NOTHING_YET;
    }
    go_to(Step == HOSTING ? WAITING : CONNECTING);
    return LAUNCH_NETPLAY;
}

static launch pick(void)
{
    step opens = Lines[Step][Picked[Step]].opens;
    launch does = Lines[Step][Picked[Step]].does;
    if (does == LAUNCH_NETPLAY)
        return start();
    if (on_delay())
        change_delay(1);
    if (opens == JOINING)
        Picked[JOINING] = 0; /* from HOST on */
    if (opens)
        go_to(opens);
    return does;
}

/* Left or right: a line of OPTIONS has just two values, so it's as if it was picked. */
static launch turn(int by)
{
    if (Step == OPTIONS)
        return pick();
    on_delay() ? change_delay(by) : move(by);
    return LAUNCH_NOTHING_YET;
}

static launch back(void)
{
    static const step Before[STEPS] = {
        [HOSTING] = NETPLAY, [JOINING] = NETPLAY, [WAITING] = HOSTING, [CONNECTING] = JOINING};
    step from = Step;
    if (from == FIRST)
        return LAUNCH_QUIT;
    go_to(Before[from]);
    return from == WAITING || from == CONNECTING ? LAUNCH_BACK : LAUNCH_NOTHING_YET;
}

launch launcher_event(const SDL_Event *e)
{
    int at;
    char *to = field();
    switch (e->type) {
    case SDL_EVENT_TEXT_INPUT:
        if (to)
            type(to, e->text.text);
        break;
    case SDL_EVENT_KEY_DOWN:
        switch (e->key.key) {
        case SDLK_UP:
            move(-1);
            break;
        case SDLK_DOWN:
            move(1);
            break;
        case SDLK_LEFT:
            return turn(-1);
        case SDLK_RIGHT:
            return turn(1);
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
        case SDLK_SPACE:
            return pick();
        case SDLK_ESCAPE:
            return back();
        case SDLK_BACKSPACE:
            if (to && *to)
                to[SDL_strlen(to) - 1] = 0;
            if (to)
                *Wrong = 0;
            break;
        case SDLK_V:
            if (to && e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI))
                paste(to);
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        switch (e->gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP:
            move(-1);
            break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
            move(1);
            break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
            return turn(-1);
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
            return turn(1);
        case SDL_GAMEPAD_BUTTON_SOUTH:
        case SDL_GAMEPAD_BUTTON_START:
            return pick();
        case SDL_GAMEPAD_BUTTON_EAST:
            return back();
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if ((at = line_at(e->motion.x, e->motion.y)) >= 0)
            Picked[Step] = at;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button == SDL_BUTTON_LEFT && (at = line_at(e->button.x, e->button.y)) >= 0) {
            Picked[Step] = at;
            return field() ? LAUNCH_NOTHING_YET : pick();
        }
    }
    return LAUNCH_NOTHING_YET;
}

const char *launcher_netplay(uint16_t *port, int *delay)
{
    static char address[NET_ADDRESS_SIZE];
    *port = (uint16_t)SDL_atoi(Port);
    *delay = Delay ? Delay : NET_AUTO_DELAY;
    SDL_snprintf(address, sizeof address, SDL_strchr(Address, ':') ? "[%s]:%s" : "%s:%s", Address,
                 Port);
    return Step == CONNECTING ? address : NULL;
}

void launcher_fail(const char *why)
{
    back();
    SDL_strlcpy(Wrong, why, sizeof Wrong);
}
