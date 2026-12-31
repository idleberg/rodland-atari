/* The start of the game, and what comes in every frame: the interrupts, the keys and the joysticks.
   From the Amiga port's src/frame.c. */
#include "game.h"

/* --- The keyboard controller --- */

#define KEY_JOYSTICKS 0xFDu /* the reply to $16: a byte for port 0, and one for port 1 */
#define KEY_PACKETS 0xF8u   /* from here on, two bytes follow. The game asks for none of these */

/* $C4E8: puts the directions as JoyPort0 and JoyPort1 have them, by JoyDirTable */
static uint8_t JoyReplyByte(uint32_t at)
{
    charge(0xC4E8, 64);
    uint8_t v = hw_rd8(ACIA_DATA), low = v & 0x7F;
    wr8(at, (v & 0x80) | rd8(JoyDirTable + low));
    return low;
}

/* $C490: a key goes down, or up with bit 7 */
static uint8_t KeyDecoded(uint8_t code)
{
    uint32_t at = KeyMatrix + ((code & 0x7F) >> 3);
    uint8_t bit = (uint8_t)(1 << (code & 7));
    charge(0xC490, -4 + 28);
    wr16(LastKeyCode, (uint16_t)(int8_t)code);
    if (code & 0x80) {
        charge(0xC4A4, 60);
        wr8(at, rd8(at) & (uint8_t)~bit);
    } else {
        charge(0xC498, -4 + 52);
        wr8(at, rd8(at) | bit);
    }
    return code & 7;
}

/* $C47E, $C4BA, $C4C4, $C4D2, $C4DE: takes the byte that has come, after those before it. It
   returns D1, which the handler looks at once more: the MIDI port's state, or what the byte left
   there. */
static uint8_t KeyboardByte(uint8_t d1)
{
    charge(0xC474, 28);
    uint32_t next = rd32(KeyboardIntNext);
    if (next)
        charge(0xC47A, -4 + 12);
    switch (next) {
    case 0: {
        charge(0xC47E, 32);
        uint8_t v = hw_rd8(ACIA_DATA);
        if (v == KEY_JOYSTICKS) {
            charge(0xC4CC, 20);
            next = 0xC4D2;
            break;
        }
        charge(0xC48A, 20);
        if (v < KEY_PACKETS)
            return KeyDecoded(v);
        charge(0xC4B4, 20);
        next = 0xC4BA;
        break;
    }
    case 0xC4BA:
        charge(0xC4BA, 32);
        hw_rd8(ACIA_DATA);
        next = 0xC4C4;
        break;
    case 0xC4C4:
        charge(0xC4C4, 32);
        hw_rd8(ACIA_DATA);
        next = 0;
        break;
    case 0xC4D2:
        charge(0xC4D2, 28);
        d1 = JoyReplyByte(JoyPort0Reply + 1);
        charge(0xC4D8, 20);
        next = 0xC4DE;
        break;
    case 0xC4DE:
        charge(0xC4DE, 28);
        d1 = JoyReplyByte(JoyPort1 + 1);
        charge(0xC4E4, 20);
        next = 0;
        break;
    default:
        stop("KeyboardInt goes on at $%06X", (unsigned)next);
    }
    charge(0xC4FA, 16);
    wr32(KeyboardIntNext, next);
    return d1;
}

/* $C45A */
void KeyboardInt(void)
{
    charge(0xC45A, 88);
    cpu_store(KeyboardRegSave, 0x0107); /* D0-D2 and A0 */
    uint8_t d1 = hw_rd8(ACIA_MIDI_CTRL);
    if (d1 & 0x80) {
        charge(0xC46C, -4 + 24);
        hw_rd8(ACIA_MIDI_DATA);
    } else {
        d1 = KeyboardByte(d1);
        charge(0xC4FE, 20);
        if (d1 & 0x20) {
            charge(0xC504, 12);
            hw_rd8(ACIA_DATA);
        }
    }
    charge(0xC508, 100);
    hw_clear(MFP_ISRB, KEYBOARD);
}

/* $C55A: once the last byte is out. MainInit also calls the rts behind it. */
void KeyboardSend(uint8_t byte)
{
    if (ORIGINAL(0xC55A, D0, byte))
        return;
    for (;;) {
        charge(0xC55A, 16);
        if (hw_rd8(ACIA_CTRL) & 2)
            break;
        charge(0xC560, 12);
    }
    charge(0xC560, 8);
    charge(0xC562, 28);
    hw_wr8(ACIA_DATA, byte);
}

/* $C528 */
void KeyboardInit(void)
{
    if (ORIGINAL(0xC528))
        return;
    charge(0xC528, 152);
    wr32(VEC_KEYBOARD, 0xC45A);
    hw_clear(MFP_IPRB, KEYBOARD);
    hw_clear(MFP_ISRB, KEYBOARD);
    hw_set(MFP_IMRB, KEYBOARD);
    hw_set(MFP_IERB, KEYBOARD);
    hw_rd8(ACIA_DATA);
    hw_rd8(ACIA_MIDI_DATA);
    KeyboardSend(0x12); /* no mouse */
    charge(0xC554, 24);
    KeyboardSend(0x15); /* joysticks only when asked for ($16) */
    charge(0xC558, 16);
}

/* $C56A: the cursor keys and either Shift are player 2's joystick, too */
void ReadJoysticks(void)
{
    static const struct {
        uint32_t tst;
        int cycles;
        uint8_t key, bit;
    } keys[] = {
        {0xC56A, 40, 0x4B, 1}, /* left */
        {0xC57A, 28, 0x4D, 3}, /* right */
        {0xC586, 28, 0x50, 2}, /* down */
        {0xC592, 28, 0x48, 0}, /* up */
    };
    if (ORIGINAL(0xC56A))
        return;
    uint16_t joy = 0;
    for (int i = 0; i < 4; i++) {
        charge(keys[i].tst, keys[i].cycles);
        if (i == 0)
            joy = rd16(JoyPort0Reply);
        if (rd8(KeyMatrix + (keys[i].key >> 3)) >> (keys[i].key & 7) & 1) {
            charge(keys[i].tst + (i ? 8 : 12), -4 + 12);
            joy |= (uint16_t)(1 << keys[i].bit);
        }
    }
    charge(0xC59E, 28);
    bool fire = rd8(KeyMatrix + 6) >> 6 & 1; /* the right Shift, $36 */
    if (fire) {
        charge(0xC5AE, 12);
    } else {
        charge(0xC5A6, -4 + 28);
        fire = rd8(KeyMatrix + 5) >> 2 & 1; /* and the left one, $2A */
        if (fire)
            charge(0xC5AE, -4 + 12);
    }
    charge(0xC5B2, 28);
    wr16(JoyPort0, fire ? joy | 0x80 : joy);
}

/* --- The VBL --- */

/* $C940: ends the game, or the demo */
static void QuitGame(void)
{
    charge(0xC940, 112);
    wr8(AttractAbort, 0xFF);
    wr16(Player1 + P_LIVES, 0);
    wr16(Player2 + P_LIVES, 0);
    wr16(PlayerEpoch, (uint16_t)(rd16(PlayerEpoch) + 1));
    wr16(EnemyEpoch, (uint16_t)(rd16(EnemyEpoch) + 1));
    wr8(GameQuit, 0xFF);
}

/* $C97E: a key in a pause */
static void paused_key(uint16_t key)
{
    charge(0xC97E, 20);
    if (key == 0x19) { /* P */
        charge(0xC964, 44);
        wr8(Paused, 0);
        if (rd8(CheatHelps) != 5) {
            charge(0xC970, -4 + 16);
            return;
        }
        charge(0xC972, 32);
        wr8(CheatOn, 0xFF);
        return;
    }
    charge(0xC984, -4 + 20);
    if (key != 0x62) { /* Help */
        charge(0xC98A, -4 + 16);
        return;
    }
    charge(0xC98C, 48);
    wr8(CheatHelps, (uint8_t)(rd8(CheatHelps) + 1));
    wr8(CheatOn, 0);
}

/* $C8D4 */
void VblKeyCommands(void)
{
    int before = 0;
    if (ORIGINAL(0xC8D4))
        return;
    charge(0xC8D4, 24);
    if (rd8(DemoMode)) {
        charge(0xC8DA, -4 + 36);
        if (!(rd8(Player1 + P_RECORDING) | rd8(Player2 + P_RECORDING))) {
            charge(0xC8E4, -4 + 36);
            if ((rd8(JoyPort1 + 1) | rd8(JoyPort0 + 1)) & 0x80) {
                QuitGame();
                return;
            }
            before = -4;
        }
    }
    charge(0xC8EE, before + 52);
    before = 0;
    wr8(Paused, rd8(Paused) & rd8(HudOn));
    uint16_t key = rd16(LastKeyCode);
    if (key) {
        charge(0xC8FC, -4 + 40);
        wr16(LastKeyCode, 0);
        if (rd8(Paused)) {
            paused_key(key);
            return;
        }
        charge(0xC908, 20);
        if (key == 0x19) { /* P */
            charge(0xC934, 52);
            wr8(Paused, 0xFF);
            wr8(CheatHelps, 0);
            return;
        }
        charge(0xC90E, -4 + 20);
        if (key == 0x53) { /* Del */
            charge(0xC978, 32);
            wr8(HiScoreReset, 0xFF);
            return;
        }
        charge(0xC914, -4 + 20);
        if (key == 0x32) { /* M */
            charge(0xC92E, 32);
            wr8(MusicOff, (uint8_t)~rd8(MusicOff));
            return;
        }
        charge(0xC91A, -4 + 20);
        if (key == 0x01) { /* Esc */
            QuitGame();
            return;
        }
        charge(0xC920, -4 + 24);
        if (rd8(CheatOn)) {
            charge(0xC926, -4 + 20);
            if (key == 0x39) { /* Space */
                charge(0xC95A, 48);
                wr16(EnemyEpoch, (uint16_t)(rd16(EnemyEpoch) + 1));
                wr8(GameQuit, 0xFF);
                return;
            }
            before = -4;
        }
    }
    charge(0xC92C, before + 16);
}

/* $EDBC: the colours for this frame, and those that change on its way down for TimerBInt */
void VblPalette(void)
{
    if (ORIGINAL(0xEDBC))
        return;
    charge(0xEDBC, 44);
    hw_wr8(MFP_TBCR, 0);
    uint32_t splits = rd32(PaletteSplits);
    if (splits) {
        charge(0xEDC6, -4 + 112);
        wr16(PaletteSplitsLeft, rd16(splits));
        wr32(PaletteSplitNext, splits + 4);
        hw_wr8(MFP_TBDR, rd8(splits + 3)); /* after so many lines */
        hw_wr8(MFP_TBCR, 8);
        hw_set(MFP_IERA, TIMER_B);
        hw_set(MFP_IMRA, TIMER_B);
    }
    charge(0xEDE8, 172);
    for (uint32_t i = 0; i < 32; i++)
        hw_wr8(IO_PALETTE + i, rd8(PaletteNext + i));
}

/* $EDA8: from the next frame on */
void PaletteSplitsSet(uint32_t splits)
{
    if (ORIGINAL(0xEDA8, A0, splits))
        return;
    charge(0xEDA8, 56);
    wr32(PaletteSplits, splits);
    wr32(VEC_TIMER_B, 0xEDF6);
}

/* $EDB6 */
void PaletteSplitsClear(void)
{
    if (ORIGINAL(0xEDB6))
        return;
    charge(0xEDB6, 40);
    wr32(PaletteSplits, 0);
}

/* $EDF6: the end of a line after which colours change. What the next line gets depends on when
   each of them is written, and so does the line that Timer B counts from. */
void TimerBInt(void)
{
    charge(0xEDF6, 112);
    cpu_store(TimerBRegSave, 0x4383); /* D0-D1, D7, A0-A1 and A6 */
    uint32_t at = rd32(PaletteSplitNext);
    for (uint16_t left = rd16(PaletteSplitsLeft); left; left--, at += 4) {
        charge(0xEE20, 12);
        charge(0xEE0C, 56);
        uint16_t colour = rd16(at + 2), low = colour & 0x111;
        charge(0xEE1E, 8);
        hw_wr16(rd16(at) & 0x7FFF, (uint16_t)((colour ^ low) >> 1 | low << 3)); /* STE */
    }
    charge(0xEE20, 16);
    charge(0xEE24, 44);
    hw_wr8(MFP_TBCR, 0);
    uint16_t next = rd16(at);
    wr16(PaletteSplitsLeft, next);
    if (next) {
        charge(0xEE2E, -4 + 20);
        hw_wr8(MFP_TBDR, rd8(at + 3));
        charge(0xEE34, 32);
        hw_wr8(MFP_TBCR, 8);
        wr32(PaletteSplitNext, at + 4);
    }
    charge(0xEE3E, 104);
    hw_clear(MFP_ISRA, TIMER_B);
}

/* $C8A6: what every frame has, also while the last one's ticks still run */
static void VblFrame(void)
{
    charge(0xC8A6, 20);
    VblPalette();
    charge(0xC8AA, 20);
    VblKeyCommands();
    charge(0xC8AE, 20);
    ReadJoysticks();
    charge(0xC8B2, 44);
    wr32(FrameCount, rd32(FrameCount) + 1);
    cpu_push(0xC8BA);
    RunTaskListFrame();
    cpu_drop(4);
    charge(0xC8BA, 24);
    KeyboardSend(0x16); /* asks for the joysticks */
    charge(0xC8C0, 16);
}

/* $C89A, from the bsr at at */
static void VblRunTick(uint32_t at)
{
    charge(at, 20);
    charge(0xC89A, 24);
    if (rd8(Paused)) {
        charge(0xC8A4, 16);
        return;
    }
    charge(0xC8A0, -4 + 12);
    cpu_push(at + 2);
    RunTaskListVbl();
    cpu_drop(4);
}

/* $C820. The lists' heads save A7, so it's kept as the original has it. The ticks let the next VBL
   in, and that one only has a frame. */
void VblHandler(void)
{
    charge(0xC820, 72);
    cpu_set_sp(cpu_sp() - 8); /* A6 and A5 */
    wr16(VblCount, (uint16_t)(rd16(VblCount) + 1));
    if (rd8(VblRunning)) {
        charge(0xC886, 136);
        cpu_store(VblRegSaveNested, 0x1FFF); /* D0-A4 */
        cpu_push(0xC88E);
        VblFrame();
        charge(0xC88E, 164);
        return;
    }
    charge(0xC832, -4 + 152);
    wr8(VblRunning, 0xFF);
    cpu_store(VblRegSave, 0x1FFF);
    cpu_push(0xC83E);
    VblFrame();
    cpu_drop(4);
    charge(0xC83E, 48);
    uint16_t ticks = (uint16_t)(rd16(FrameCount + 2) - rd16(TicksRun));
    if (ticks >= rd16(FramesPerPicture)) {
        charge(0xC84C, -4 + 44);
        wr16(TicksRun, (uint16_t)(rd16(TicksRun) + ticks));
        cpu_set_sp(cpu_sp() - 2); /* it counts the ticks here */
        ticks--;
        cpu_mask(3);
        VblRunTick(0xC858);
        charge(0xC85A, 44);
        wr32(PictureCount, rd32(PictureCount) + 1);
        if ((int16_t)ticks > 0) {
            charge(0xC862, -4 + 16);
            wr8(FrameSkip, 0xFF);
            do {
                VblRunTick(0xC866);
                charge(0xC868, 24);
            } while (--ticks);
            charge(0xC86C, -4 + 16);
            wr8(FrameSkip, 0);
        }
        charge(0xC870, 24);
        cpu_mask(4);
    }
    charge(0xC876, 180);
    wr8(VblRunning, 0);
}

/* $C8C2 */
void InstallVblHandler(void)
{
    if (ORIGINAL(0xC8C2))
        return;
    charge(0xC8C2, 20);
    KeyboardInit();
    charge(0xC8C6, 40);
    wr32(VEC_VBL, 0xC820);
    cpu_mask(0);
    charge(0xC8D2, 16);
}

/* --- The start --- */

/* $F4DA */
void DiskInit(void)
{
    if (ORIGINAL(0xF4DA))
        return;
    charge(0xF4DA, 32);
    uint32_t block = AllocMemWait(0x1888);
    charge(0xF4E4, 32);
    wr32(DiskTrackBuf, block);
}

/* $4EFE */
void MainLoop(void)
{
    for (;;) {
        charge(0x4EFE, 20);
        cpu_push(0x4F02); /* the list's head saves A7 */
        RunTaskListMain();
        cpu_drop(4);
        charge(0x4F02, 12);
    }
}

/* $4EB4, the entry point. A7 is MainStack's end here. */
void MainInit(void)
{
    charge(0x4EB4, 60);
    IntsOff();
    MemInit();
    charge(0x4EC4, 20);
    DiskInit();
    charge(0x4ECA, 20);
    CopperInit();
    charge(0x4ECE, 20);
    TaskListsInit();
    charge(0x4ED2, 20);
    charge(0xC568, 16); /* there's only an rts */
    charge(0x4ED6, 20);
    TextInit();
    charge(0x4EDC, 20);
    AudioInit();
    charge(0x4EE2, 20);
    InstallVblHandler();
    IntsOn(0x4EE6);
    charge(0x4EF0, 40);
    SpawnTaskMain(0, 0x116, 0x4F04); /* TaskGameFlow */
    go_on(0x4EFE);
}
