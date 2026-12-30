/* The HUD, from the Amiga port's src/hud.c. */
#include "game.h"

#define HUD_COLOURS 0xD87Cu

/* The draws that use the second font save and restore its flag. */
static uint8_t FontAltOn(void)
{
    uint8_t was = rd8(FontAlt);
    wr8(FontAlt, 0xFF);
    return was;
}

/* $BA28: 6-digit score, or RECORD while recording a demo */
void HudDrawScore(uint32_t player)
{
    charge(0xBA28, 56);
    IntsOff();
    if (rd8(HudOn)) {
        charge(0xBA36, -4 + 124);
        uint8_t font = FontAltOn();
        wr32(TextColours, HUD_COLOURS);
        wr16(TextCol, 1); /* bit 0: lead with a space */
        wr16(TextRow, (uint16_t)(rd16(player + P_HUD_ROW) + 2));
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
