/* The HUD, from the Amiga port's src/hud.c. Each draw holds the VBL back while it works. */
#include "game.h"

/* The draws that use the second font save and restore its flag. */
static uint8_t FontAltOn(void)
{
    uint8_t was = rd8(FontAlt);
    wr8(FontAlt, 0xFF);
    return was;
}

static void text_at(uint32_t colours, uint16_t col, uint16_t row)
{
    wr32(TextColours, colours);
    wr16(TextCol, col);
    wr16(TextRow, row);
}

/* $B9A2: level number, or DEMO */
static void HudDrawLevel(void)
{
    charge(0xB9A2, 56);
    IntsOff();
    if (rd8(HudOn)) {
        charge(0xB9B0, -4 + 112);
        uint8_t font = FontAltOn();
        text_at(HUD_COLOURS, 2, 2);
        if (rd8(DemoMode)) {
            charge(0xB9F8, 28);
            TextPrint(0xBA10);
        } else {
            charge(0xB9D2, -4 + 40);
            if (rd16(LevelIndex) >= 40) {
                charge(0xB9EE, 28);
                TextPrint(0xBA17); /* blanks */
                charge(0xB9F6, 12);
            } else {
                charge(0xB9DE, -4 + 44);
                TextNumber(rd16(LevelIndex) + 1u, 5);
                charge(0xB9EC, 12);
            }
        }
        charge(0xBA00, 16);
        wr8(FontAlt, font);
    }
    IntsOn(0xBA04);
    charge(0xBA0E, 16);
}

/* $BA28: 6-digit score, or RECORD while recording a demo */
static void HudDrawScore(uint32_t player)
{
    charge(0xBA28, 56);
    IntsOff();
    if (rd8(HudOn)) {
        charge(0xBA36, -4 + 124);
        uint8_t font = FontAltOn();
        text_at(HUD_COLOURS, 1, (uint16_t)(rd16(player + P_HUD_ROW) + 2));
        if (rd8(player + P_RECORDING)) {
            charge(0xBA6E, 44);
            wr16(TextCol, 0);
            TextPrint(0xBA8A);
        } else {
            charge(0xBA5C, -4 + 24);
            if (!rd8(DemoMode)) {
                charge(0xBA62, -4 + 40);
                TextNumber(rd32(player + P_SCORE), 6);
                charge(0xBA6C, 12);
            }
        }
        charge(0xBA7A, 16);
        wr8(FontAlt, font);
    }
    IntsOn(0xBA7E);
    charge(0xBA88, 16);
}

static bool shows_lives(uint32_t player)
{
    if (!rd8(HudOn))
        return false;
    charge(0xBAAC, 24);
    if (rd8(DemoMode))
        return false;
    charge(0xBAB4, 24);
    return !rd8(player + P_OUT);
}

/* $BA9C: one life character per life in the player's colours, or from 7 on, one and how many */
static void HudDrawLivesOne(uint32_t player)
{
    charge(0xBA9C, 56);
    IntsOff();
    if (shows_lives(player)) {
        charge(0xBABC, 32);
        uint16_t lives = rd16(player + P_LIVES);
        if (lives > 6) {
            charge(0xBAC6, -4 + 144);
            wr8(TextBuf, rd8(player + P_LIFE_CHAR + 1));
            wr8(TextBuf + 1, 0);
            text_at(rd32(player + P_LIFE_COLOURS), 6, (uint16_t)(rd16(player + P_HUD_ROW) + 4));
            TextPrint(TextBuf);
            charge(0xBAEE, 140);
            uint8_t font = FontAltOn();
            text_at(HUD_COLOURS, 0, (uint16_t)(rd16(TextRow) - 1));
            TextNumber((uint32_t)(int16_t)lives, 6);
            charge(0xBB14, 28);
            wr8(FontAlt, font);
        } else {
            charge(0xBB1A, 88);
            wr32(TextBuf, 0x20202020);
            wr32(TextBuf + 4, 0x20202000);
            for (uint32_t at = TextBuf + 7; lives; lives--) {
                charge(0xBB34, 12);
                charge(0xBB32, 8);
                wr8(--at, rd8(player + P_LIFE_CHAR + 1));
            }
            charge(0xBB34, 16);
            charge(0xBB38, 100);
            text_at(rd32(player + P_LIFE_COLOURS), 0, (uint16_t)(rd16(player + P_HUD_ROW) + 4));
            TextPrint(TextBuf);
        }
    }
    IntsOn(0xBB54);
    charge(0xBB5E, 16);
}

/* $BB6A: the collected letters of EXTRA. With all of them, one at a time blinks. */
static void HudDrawExtra(uint32_t player)
{
    charge(0xBB6A, 56);
    IntsOff();
    if (rd8(HudOn)) {
        charge(0xBB78, -4 + 24);
        if (!rd8(DemoMode)) {
            charge(0xBB7E, -4 + 80);
            uint8_t font = FontAltOn(), got = rd8(player + P_EXTRA);
            if (got == 0x1F) {
                charge(0xBB98, -4 + 184);
                got &= (uint8_t)~(1u << (rd16(VblCount) >> 2) % 5);
            }
            charge(0xBBA8, 4);
            for (uint32_t i = 0; i < 5; i++) {
                bool has = got >> i & 1;
                charge(0xBBAA, 20);
                if (has)
                    charge(0xBBB6, 12);
                else
                    charge(0xBBAE, -4 + 32);
                wr8(TextBuf + i, has ? rd8(0xBBEE + i) : ' ');
                charge(0xBBB8, i < 4 ? 12 : 16);
            }
            charge(0xBBBC, 108);
            wr8(TextBuf + 5, 0);
            text_at(HUD_COLOURS, 2, (uint16_t)(rd16(player + P_HUD_ROW) + 6));
            TextPrint(TextBuf);
            charge(0xBBDE, 16);
            wr8(FontAlt, font);
        }
    }
    IntsOn(0xBBE2);
    charge(0xBBEC, 16);
}

/* $BA1E, $BA92, $BB60 */
static void both_players(uint32_t at, void (*draw)(uint32_t player))
{
    charge(at, 28);
    cpu_set_a4(Player1);
    draw(Player1);
    charge(at + 6, 8);
    cpu_set_a4(Player2);
    draw(Player2);
}

/* $BBF4: PAUSED, and $BC56: # while the Help cheat is on. They blink. */
static void blinking(uint32_t at, uint32_t flag, uint16_t row, int bit, uint32_t text,
                     uint32_t blanks)
{
    charge(at, 56);
    IntsOff();
    if (rd8(HudOn)) {
        charge(at + 0xE, -4 + 120);
        uint8_t font = FontAltOn();
        text_at(HUD_COLOURS, 0, row);
        if (rd8(flag)) {
            charge(at + 0x32, -4 + 28);
            if (!(rd16(VblCount) >> bit & 1)) {
                charge(at + 0x3A, -4 + 8);
                blanks = text;
            }
        }
        charge(at + 0x3E, 20);
        TextPrint(blanks);
        charge(at + 0x42, 16);
        wr8(FontAlt, font);
    }
    IntsOn(at + 0x46);
    charge(at + 0x50, 16);
}

/* A bsr to $B99E, which goes on to Yield. */
static void next_turn(uint32_t at)
{
    charge(at, 20);
    charge(0xB99E, 12);
    Yield();
}

/* $B978 */
void TaskHud(void)
{
    for (;;) {
        next_turn(0xB978);
        charge(0xB97A, 20);
        HudDrawLevel();
        next_turn(0xB97C);
        charge(0xB97E, 20);
        both_players(0xBA92, HudDrawLivesOne);
        next_turn(0xB982);
        charge(0xB984, 20);
        both_players(0xBA1E, HudDrawScore);
        next_turn(0xB988);
        charge(0xB98A, 20);
        both_players(0xBB60, HudDrawExtra);
        next_turn(0xB98E);
        charge(0xB990, 20);
        blinking(0xBBF4, Paused, 4, 5, 0xBC46, 0xBC4E);
        next_turn(0xB994);
        charge(0xB996, 20);
        blinking(0xBC56, CheatOn, 2, 4, 0xBCA8, 0xBCAB);
        next_turn(0xB99A);
        charge(0xB99C, 12);
    }
}
