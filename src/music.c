/* Music and sound, from the Amiga port's src/music.c. The sound chip has three channels, and the
   Amiga four. */
#include "game.h"

/* A channel's record, 14 bytes. Its own registers in the chip are the first byte of a word, and the
   value to write there goes in the second. */
#define CH_OWNER 0x0 /* a word. 0: nothing plays on it */
#define CH_PRIORITY 0x2
#define CH_TONE_ON 0x4  /* a mask for PsgMixer, where 0 is on */
#define CH_TONE_OFF 0x5 /* and the bit to set there */
#define CH_NOISE_ON 0x6
#define CH_NOISE_OFF 0x7
#define CH_PERIOD_HIGH 0x8
#define CH_PERIOD_LOW 0xA
#define CH_VOLUME 0xC
#define SOUND_CHIP 0xFFFF8800 /* in A4, from $8800.w */

/* $EFDE */
void ChannelStop(uint32_t channel)
{
    if (ORIGINAL(0xEFDE, A1, channel))
        return;
    charge(0xEFDE, 20);
    charge(0xEFE6, 16);
    psg_write(rd8(channel + CH_VOLUME), rd8(channel + CH_VOLUME + 1));
    cpu_set_a4(SOUND_CHIP);
    charge(0xEFEA, 44);
    wr16(channel + CH_PRIORITY, 0);
    wr16(channel + CH_OWNER, 0);
}

/* $EFA0 */
static void ChannelInit(uint32_t channel, uint8_t n)
{
    uint8_t tone = (uint8_t)(1 << n), noise = (uint8_t)(tone << 3);
    charge(0xEFA0, 216);
    wr8(channel + CH_TONE_OFF, tone);
    wr8(channel + CH_TONE_ON, (uint8_t)~tone);
    wr8(channel + CH_NOISE_ON, (uint8_t)~noise);
    wr8(channel + CH_NOISE_OFF, noise);
    wr16(channel + CH_VOLUME, (uint16_t)((8 + n) << 8));
    wr16(channel + CH_PERIOD_LOW, (uint16_t)(2 * n << 8));
    wr16(channel + CH_PERIOD_HIGH, (uint16_t)((2 * n + 1) << 8));
    ChannelStop(channel);
    charge(0xEFDA, 24);
}

/* $EF80 */
void AudioInit(void)
{
    if (ORIGINAL(0xEF80))
        return;
    charge(0xEF80, 40);
    wr16(PsgMixer, 0x07FF); /* register 7, with all of it off */
    for (uint8_t n = 0; n < 3; n++) {
        charge(0xEF92, 20);
        ChannelInit(AudioChannels + 14u * n, n);
        charge(0xEF94, 24);
    }
    charge(0xEF9E, 4 + 16);
}

/* $EFF2: gives a sound the channel with the lowest priority, without its noise. Or 0, if all of
   them have a higher one than the sound. */
uint32_t ChannelAlloc(uint16_t priority, uint16_t owner)
{
    if (ORIGINAL(0xEFF2, D0, priority, D1, owner))
        return cpu_reg(A1);
    uint32_t channel = AudioChannels, second = channel + 14, third = second + 14;
    charge(0xEFF2, 68);
    cpu_set_a4(SOUND_CHIP);
    if (rd16(second + CH_PRIORITY) < rd16(channel + CH_PRIORITY)) {
        charge(0xF00C, -4 + 8);
        channel = second;
    }
    charge(0xF00E, 36);
    if (rd16(third + CH_PRIORITY) < rd16(channel + CH_PRIORITY)) {
        uint32_t higher = channel;
        charge(0xF018, -4 + 8);
        channel = third, third = higher;
    }
    cpu_set_a3(third);
    charge(0xF01A, 24);
    if (priority < rd16(channel + CH_PRIORITY)) {
        charge(0xF056, 28);
        return 0;
    }
    charge(0xF020, -4 + 32);
    wr16(channel + CH_PRIORITY, priority);
    wr16(channel + CH_OWNER, owner);
    charge(0xF02A, 28);
    psg_write(rd8(channel + CH_VOLUME), rd8(channel + CH_VOLUME + 1));
    charge(0xF032, 28);
    psg_write(rd8(channel + CH_PERIOD_HIGH), rd8(channel + CH_PERIOD_HIGH + 1));
    charge(0xF03A, 64);
    psg_write(rd8(channel + CH_PERIOD_LOW), rd8(channel + CH_PERIOD_LOW + 1));
    uint8_t on = rd8(PsgMixer + 1) & rd8(channel + CH_TONE_ON);
    wr8(PsgMixer + 1, on | rd8(channel + CH_NOISE_OFF));
    charge(0xF04E, 36);
    psg_write(rd8(PsgMixer), rd8(PsgMixer + 1));
    return channel;
}

#define PeriodTable 0xF090u /* a word for each note of the lowest octave */
#define OCTAVE 0xC0         /* notes, 16 for a semitone */

/* $F05C */
static void ChannelPeriodSet(uint32_t channel, uint16_t period)
{
    charge(0xF05C, 24);
    cpu_set_a4(SOUND_CHIP);
    charge(0xF066, 56);
    psg_write(rd8(channel + CH_PERIOD_LOW), (uint8_t)period);
    charge(0xF072, 32);
    psg_write(rd8(channel + CH_PERIOD_HIGH), (uint8_t)(period >> 8));
}

/* $F078 */
void ChannelNoteSet(uint32_t channel, uint16_t note)
{
    if (ORIGINAL(0xF078, D0, note, A1, channel))
        return;
    int octave = 0;
    charge(0xF078, 12);
    charge(0xF07E, 20);
    for (; note >= OCTAVE; note -= OCTAVE, octave++)
        charge(0xF07E, 20);
    octave &= 63; /* a shift by a register */
    charge(0xF084, -4 + 40 + ((2 * octave + 3) & ~3));
    ChannelPeriodSet(channel, octave < 16 ? rd16(PeriodTable + 2u * note) >> octave : 0);
}

/* $F210 */
void ChannelVolumeSet(uint32_t channel, uint8_t volume)
{
    if (ORIGINAL(0xF210, D0, volume, A1, channel))
        return;
    charge(0xF210, 24);
    cpu_set_a4(SOUND_CHIP);
    charge(0xF21A, 32);
    psg_write(rd8(channel + CH_VOLUME), volume);
}

/* PsgMixer, and the chip's register with it */
static void mixer_set(uint8_t v, uint32_t at)
{
    cpu_set_a4(SOUND_CHIP);
    wr8(PsgMixer + 1, v);
    charge(at, 32);
    psg_write(rd8(PsgMixer), v);
}

/* $F236 */
void ChannelToneOff(uint32_t channel)
{
    if (ORIGINAL(0xF236, A1, channel))
        return;
    charge(0xF236, 44);
    mixer_set(rd8(PsgMixer + 1) | rd8(channel + CH_TONE_OFF), 0xF246);
}

/* $F24C */
void ChannelNoiseOn(uint32_t channel)
{
    if (ORIGINAL(0xF24C, A1, channel))
        return;
    charge(0xF24C, 44);
    mixer_set(rd8(PsgMixer + 1) & rd8(channel + CH_NOISE_ON), 0xF25C);
}

/* --- Sound effects --- */

/* Each is a task in the frame list, with its channel. It watches CH_OWNER there, and ends once that
   has changed. */
#define SFX_CHANNEL 0x116
#define SFX_NOTE 0x11A   /* how much higher it is: always 0 */
#define SfxTable 0xEEC0u /* the task of each */
#define SFX_COUNT 13
#define PSG_NOISE 6 /* the chip's register for how low the noise is */

/* $EEF4. SpawnTaskFrame always has memory, so there's no way out for that. */
uint16_t PlaySfx(uint16_t sound)
{
    if (ORIGINAL(0xEEF4, D1, sound))
        return (uint16_t)cpu_reg(D0);
    uint16_t prio = 100;
    uint32_t a3 = cpu_reg(A3), a4 = cpu_reg(A4);
    charge(0xEEF4, 28);
    if (sound < SFX_COUNT) {
        charge(0xEEFE, -4 + 184);
        IntsOff();
        wr16(SfxSerial, (uint16_t)(rd16(SfxSerial) + 1));
        uint32_t channel = ChannelAlloc(prio, rd16(SfxSerial) | 0x8000);
        charge(0xEF24, 40);
        prio = 0;
        if (channel) {
            charge(0xEF2C, -4 + 52);
            prio = 127;
            uint32_t task = SpawnTaskFrame((int16_t)prio, 0x11C, rd32(SfxTable + 4u * sound));
            charge(0xEF3A, 40);
            charge(0xEF42, -4 + 64);
            wr16(task + SFX_NOTE, 0);
            wr32(task + SFX_CHANNEL, channel);
            wr32(task + OBJ_WATCH, channel + CH_OWNER);
            wr16(task + OBJ_WATCHED, rd16(channel + CH_OWNER));
        }
        charge(0xEF54, 52);
        cpu_set_a3(a3), cpu_set_a4(a4);
        IntsOn(0xEF58);
    }
    charge(0xEF62, 16);
    return prio;
}

/* $EF68 */
uint32_t SfxCheck(void)
{
    if (ORIGINAL(0xEF68))
        return cpu_reg(A1);
    charge(0xEF68, 20);
    bool expired = ObjectExpired();
    charge(0xEF6C, 12);
    if (expired) {
        charge(0xEF7C, 12);
        TaskExit();
    }
    charge(0xEF6E, -4 + 40);
    cpu_set_a4(SOUND_CHIP);
    return rd32(CurrentTask + SFX_CHANNEL);
}

/* $EF64 */
uint32_t SfxWaitFrame(void)
{
    if (ORIGINAL(0xEF64))
        return cpu_reg(A1);
    charge(0xEF64, 20);
    Yield();
    return SfxCheck();
}

/* $EF78 */
void SfxEnd(uint32_t channel)
{
    if (ORIGINAL(0xEF78, A1, channel))
        return;
    charge(0xEF78, 20);
    ChannelStop(channel);
    charge(0xEF7C, 12);
    TaskExit();
}

/* $F278: the rod. Three times the same four notes: the lowest, and then down from the highest. */
void TaskSfxRod(void)
{
    charge(0xF278, 20);
    uint32_t channel = SfxCheck();
    charge(0xF27C, 24);
    ChannelVolumeSet(channel, 12);
    charge(0xF280, 12);
    for (uint16_t n = 12; n; n--) {
        charge(0xF284, 72);
        ChannelNoteSet(channel, (uint16_t)((n & 3) * 0x40 + 0x180 + rd16(CurrentTask + SFX_NOTE)));
        charge(0xF296, 20);
        channel = SfxWaitFrame();
        charge(0xF29A, 24);
    }
    charge(0xF29E, -4 + 20);
    SfxEnd(channel);
}

/* $F2A4: a player falls. 12 notes down, a frame each. */
void TaskSfxFall(void)
{
    charge(0xF2A4, 20);
    uint32_t channel = SfxCheck();
    charge(0xF2A8, 24);
    ChannelVolumeSet(channel, 12);
    charge(0xF2AE, 12);
    for (uint16_t n = 12; n; n--) {
        charge(0xF2B2, 48);
        ChannelNoteSet(channel, (uint16_t)(n * 8 + 0x300));
        charge(0xF2BE, 20);
        channel = SfxWaitFrame();
        charge(0xF2C2, 24);
    }
    charge(0xF2C6, -4 + 20);
    SfxEnd(channel);
}

/* $F2CC: a bonus jumps out. Six times two notes, each time higher. */
void TaskSfxBonusOut(void)
{
    charge(0xF2CC, 20);
    uint32_t channel = SfxCheck();
    charge(0xF2D0, 24);
    ChannelVolumeSet(channel, 14);
    charge(0xF2D6, 12);
    for (uint16_t n = 0; n < 6; n++) {
        uint16_t note = (uint16_t)(n * 0x80 + 0x240);
        charge(0xF2DA, 68);
        ChannelNoteSet(channel, note);
        charge(0xF2EA, 20);
        channel = SfxWaitFrame();
        charge(0xF2EE, 36);
        ChannelNoteSet(channel, (uint16_t)(note - 0x70));
        charge(0xF2F8, 20);
        channel = SfxWaitFrame();
        charge(0xF2FC, 24);
    }
    charge(0xF300, -4 + 20);
    SfxEnd(channel);
}

/* $F31A, $F356 and $F390: the notes of a table, a frame each. The first one has them with SFX_NOTE.
 */
static uint32_t notes_run(uint32_t at, uint32_t channel, uint8_t volume)
{
    uint32_t table = at == 0xF356 ? 0xF372 : 0xF3AC, wait = at + 0x12;
    uint16_t by = 0;
    int cycles = 32;
    if (at == 0xF31A) {
        table = 0xF33A, wait = at + 0x16;
        by = rd16(CurrentTask + SFX_NOTE);
        cycles = 44;
    }
    charge(at, 20);
    ChannelVolumeSet(channel, volume);
    charge(at + 0x4, 8);
    for (;; table += 2) {
        uint16_t note = rd16(table);
        charge(at + 0x8, 20);
        if (note & 0x8000)
            break;
        charge(at + 0xC, -4 + cycles);
        ChannelNoteSet(channel, (uint16_t)(note + by));
        charge(wait, 20);
        channel = SfxWaitFrame();
        charge(wait + 0x4, 24);
    }
    charge(wait + 0x8, 16);
    return channel;
}

/* $F306: a smash. The same notes three times, less and less loud. */
void TaskSfxSmash(void)
{
    charge(0xF306, 20);
    uint32_t channel = SfxCheck();
    charge(0xF30A, 24);
    channel = notes_run(0xF31A, channel, 15);
    charge(0xF30E, 24);
    channel = notes_run(0xF31A, channel, 13);
    charge(0xF312, 24);
    channel = notes_run(0xF31A, channel, 8);
    charge(0xF316, 12);
    SfxEnd(channel);
}

/* $F346: the last one */
void TaskSfxLastSmash(void)
{
    charge(0xF346, 20);
    uint32_t channel = SfxCheck();
    charge(0xF34A, 24);
    channel = notes_run(0xF356, channel, 15);
    charge(0xF34E, 24);
    channel = notes_run(0xF356, channel, 13);
    charge(0xF352, 12);
    SfxEnd(channel);
}

/* $F380: a player has a bonus. Two times six notes. */
void TaskSfxBonusTaken(void)
{
    charge(0xF380, 20);
    uint32_t channel = SfxCheck();
    charge(0xF384, 24);
    channel = notes_run(0xF390, channel, 13);
    charge(0xF388, 24);
    channel = notes_run(0xF390, channel, 8);
    charge(0xF38C, 12);
    SfxEnd(channel);
}

/* $F3BC: the shot of a lift. Noise that fades out. */
void TaskSfxLiftShot(void)
{
    charge(0xF3BC, 20);
    uint32_t channel = SfxCheck();
    charge(0xF3C0, 20);
    ChannelNoiseOn(channel);
    charge(0xF3C4, 20);
    ChannelToneOff(channel);
    charge(0xF3C8, 12);
    for (uint8_t n = 15; n; n--) {
        charge(0xF3CC, 28);
        ChannelVolumeSet(channel, n);
        charge(0xF3D2, 8);
        charge(0xF3D6, 36);
        psg_write(PSG_NOISE, 0x1F);
        channel = SfxWaitFrame();
        charge(0xF3DE, 24);
    }
    charge(0xF3E2, -4 + 20);
    SfxEnd(channel);
}

/* $F3E8: a blast. Noise that stays loud for a while, and then fades out. */
void TaskSfxBlast(void)
{
    charge(0xF3E8, 20);
    uint32_t channel = SfxCheck();
    charge(0xF3EC, 20);
    ChannelNoiseOn(channel);
    charge(0xF3F0, 20);
    ChannelToneOff(channel);
    charge(0xF3F4, 12);
    for (uint8_t n = 40; n; n--) {
        uint8_t volume = n >> 1;
        charge(0xF3F8, 36);
        if (volume >= 15) {
            charge(0xF402, -4 + 4);
            volume = 15;
        }
        charge(0xF404, 20);
        ChannelVolumeSet(channel, volume);
        charge(0xF408, 8);
        charge(0xF40C, 36);
        psg_write(PSG_NOISE, 0x1F);
        channel = SfxWaitFrame();
        charge(0xF414, 24);
    }
    charge(0xF418, -4 + 20);
    SfxEnd(channel);
}

/* $F41E: a boss is hit. 16 notes, a frame each: up to the seventh, and then down. */
void TaskSfxBossHit(void)
{
    charge(0xF41E, 20);
    uint32_t channel = SfxCheck();
    charge(0xF422, 24);
    ChannelVolumeSet(channel, 15);
    charge(0xF428, 12);
    for (uint16_t n = 16; n; n--) {
        charge(0xF42C, 24);
        if (n <= 10)
            charge(0xF432, -4 + 4);
        charge(0xF434, 44);
        ChannelNoteSet(channel, (uint16_t)((n <= 10 ? n : 20 - n) << 6));
        charge(0xF43E, 20);
        channel = SfxWaitFrame();
        charge(0xF442, 24);
    }
    charge(0xF446, -4 + 20);
    SfxEnd(channel);
}

/* $F470: a note for a frame */
static uint32_t note_frame(uint32_t channel, uint16_t note)
{
    charge(0xF470, 20);
    ChannelNoteSet(channel, note);
    charge(0xF474, 12);
    return SfxWaitFrame();
}

/* $F45C: three notes, a frame each */
static uint32_t SfxReboundRun(uint32_t channel, uint8_t volume)
{
    charge(0xF45C, 20);
    ChannelVolumeSet(channel, volume);
    charge(0xF460, 28);
    channel = note_frame(channel, 0x430);
    charge(0xF466, 28);
    channel = note_frame(channel, 0x3C0);
    charge(0xF46C, 8);
    return note_frame(channel, 0x300);
}

/* $F44C: a ball turns around at a wall. The same three notes twice. */
void TaskSfxRebound(void)
{
    charge(0xF44C, 20);
    uint32_t channel = SfxCheck();
    charge(0xF450, 24);
    channel = SfxReboundRun(channel, 12);
    charge(0xF454, 24);
    channel = SfxReboundRun(channel, 10);
    charge(0xF458, 12);
    SfxEnd(channel);
}

/* $F478: a bounce. The same two notes 15 times, less and less loud. */
void TaskSfxBounce(void)
{
    charge(0xF478, 20);
    uint32_t channel = SfxCheck();
    charge(0xF47C, 12);
    for (uint8_t n = 15; n; n--) {
        charge(0xF480, 28);
        ChannelVolumeSet(channel, n);
        charge(0xF486, 28);
        ChannelNoteSet(channel, 0x2B0);
        charge(0xF48E, 20);
        channel = SfxWaitFrame();
        charge(0xF492, 28);
        ChannelNoteSet(channel, 0x370);
        charge(0xF49A, 20);
        channel = SfxWaitFrame();
        charge(0xF49E, 24);
    }
    charge(0xF4A2, -4 + 20);
    SfxEnd(channel);
}

/* $F4A8: a ladder. Noise that gets higher. */
void TaskSfxLadder(void)
{
    charge(0xF4A8, 20);
    uint32_t channel = SfxCheck();
    charge(0xF4AC, 20);
    ChannelNoiseOn(channel);
    charge(0xF4B0, 20);
    ChannelToneOff(channel);
    charge(0xF4B4, 24);
    ChannelVolumeSet(channel, 10);
    charge(0xF4BA, 12);
    for (uint16_t n = 12; n; n--) {
        charge(0xF4BE, 24);
        charge(0xF4C8, 36);
        psg_write(PSG_NOISE, (uint8_t)(2 * n + 7));
        channel = SfxWaitFrame();
        charge(0xF4D0, 24);
    }
    charge(0xF4D4, -4 + 20);
    SfxEnd(channel);
}

#define MusicTempoAcc 0x13910u
#define MusicTempo 0x13912u    /* 12: a step in each frame */
#define MusicCmdTable 0x10070u /* where each command from $80 on is */
#define FULL_VOLUME 200

/* A voice's record. The songs' commands set most of it. */
#define VOICE_SIZE 0xC2u
#define V_ON 0x0
#define V_VIBRATO 0x1
#define V_TRILL 0x5 /* an octave up in every other frame */
#define V_WAIT 0x8  /* frames until the track goes on */
#define V_TRACK 0xA
#define V_STACK_LEFT 0xE /* bytes, for loops, down from V_NOTE */
#define V_STACK 0x10
#define V_NOTE 0x94 /* its high byte is a semitone, and 0 is a rest */
#define V_TRANSPOSE 0x96
#define V_VOLUME 0x98
#define V_PRIORITY 0x9A
#define V_OWNER 0x9C /* its number, for CH_OWNER */
#define V_SIDE 0x9E
#define V_VIBRATO_DELAY 0xA0 /* after a note's start, and what's left of it */
#define V_VIBRATO_STEP 0xA2
#define V_VIBRATO_LENGTH 0xA4 /* steps in one direction */
#define V_VIBRATO_WAITS 0xA6
#define V_VIBRATO_BY 0xA8
#define V_VIBRATO_LEFT 0xAA
#define V_VIBRATO_AT 0xAC
#define V_RELEASE_SHIFT 0xAE /* the release starts at this part of a note's end */
#define V_RELEASE_STEP 0xB0
#define V_RELEASE_WAIT 0xB2
#define V_RELEASE_AT 0xB4
#define V_CHANNEL 0xB6

/* $FE84 */
static void VoiceInit(uint32_t voice, uint32_t track, uint16_t side, uint16_t owner)
{
    charge(0xFE84, 380);
    wr8(voice + V_ON, 0xFF);
    wr8(voice + V_VIBRATO, 0);
    wr8(voice + 0x2, 0);
    wr8(voice + V_TRILL, 0);
    wr16(voice + V_WAIT, 1);
    wr32(voice + V_TRACK, track);
    wr16(voice + V_NOTE, 0x100);
    wr16(voice + V_VOLUME, 0x40);
    wr16(voice + V_PRIORITY, 50);
    wr16(voice + V_OWNER, owner);
    wr16(voice + V_SIDE, side);
    wr16(voice + V_VIBRATO_DELAY, 6);
    wr16(voice + V_VIBRATO_STEP, 0x40);
    wr16(voice + V_VIBRATO_LENGTH, 4);
    wr16(voice + V_VIBRATO_WAITS, 1);
    wr16(voice + V_VIBRATO_BY, 0x100);
    wr16(voice + V_VIBRATO_LEFT, 1);
    wr16(voice + V_VIBRATO_AT, 0);
    wr16(voice + V_RELEASE_SHIFT, 1);
    wr16(voice + V_RELEASE_STEP, 8);
    wr16(voice + V_TRANSPOSE, 0);
    wr32(voice + V_STACK, voice + V_NOTE);
    wr16(voice + V_STACK_LEFT, 0x80);
}

/* $FE46 */
static void MusicInitVoices(const uint32_t *track)
{
    charge(0xFE46, 120);
    wr16(MusicTempoAcc, 1);
    wr16(MusicTempo, 12);
    VoiceInit(MusicVoices, track[0], 2, 1);
    charge(0xFE62, 48);
    VoiceInit(MusicVoices + VOICE_SIZE, track[1], 2, 2);
    charge(0xFE6E, 48);
    VoiceInit(MusicVoices + 2 * VOICE_SIZE, track[2], 3, 3);
    charge(0xFE7A, 28);
    VoiceInit(MusicVoices + 3 * VOICE_SIZE, track[3], 3, 4);
}

/* $FD7A */
static void MusicSetSong(uint16_t song)
{
    charge(0xFD7A, 24);
    if (song != rd16(SongCurrent)) {
        uint32_t track[4];
        charge(0xFD80, -4 + 136);
        wr16(SongCurrent, song);
        for (uint32_t i = 0; i < 4; i++)
            track[i] = rd32(SongTable + 16u * song + 4 * i);
        cpu_set_a3(track[2]), cpu_set_a4(track[3]);
        IntsOff();
        MusicInitVoices(track);
        IntsOn(0xFD9A);
    }
    charge(0xFDA4, 16);
}

/* A voice lets go of its channel, if that's still its own. Two routines have the same code for it,
   and at is where they look at the channel. */
static void leave_channel(uint32_t voice, uint32_t at)
{
    uint32_t channel = rd32(voice + V_CHANNEL);
    if (!channel)
        return;
    charge(at, -4 + 36);
    if (rd16(channel + CH_OWNER) == rd16(voice + V_OWNER)) {
        charge(at + 10, -4 + 20);
        ChannelStop(channel);
        charge(at + 14, 24);
        wr32(voice + V_CHANNEL, 0);
    }
}

/* $101A6: a track's end */
void MusicCmdEnd(uint32_t voice)
{
    if (ORIGINAL(0x101A6, A0, voice))
        return;
    charge(0x101A6, 40);
    wr8(voice + V_ON, 0);
    leave_channel(voice, 0x101AE);
    charge(0x101C0, 16);
}

#define LOOP 0x4C4D /* what each one on the voice's stack starts with */

/* $10170: a loop from here on, so many times. It's on the voice's stack until MusicCmdLoopEnd. */
static void MusicCmdLoop(uint32_t voice, uint8_t times, uint32_t at)
{
    charge(0x10170, 28);
    uint16_t left = (uint16_t)(rd16(voice + V_STACK_LEFT) - 8);
    wr16(voice + V_STACK_LEFT, left);
    if (left & 0x8000) {
        MusicCmdEnd(voice);
        return;
    }
    charge(0x10176, -4 + 88);
    uint32_t loop = rd32(voice + V_STACK) - 8;
    wr32(voice + V_STACK, loop);
    wr16(loop, LOOP);
    wr16(loop + 2, times);
    wr32(loop + 4, at);
}

/* $10188: once more from the loop's start, or on from here. It returns where. */
static uint32_t MusicCmdLoopEnd(uint32_t voice, uint32_t at)
{
    charge(0x10188, 40);
    uint32_t loop = rd32(voice + V_STACK);
    if (rd16(loop) != LOOP) {
        MusicCmdEnd(voice);
        return at;
    }
    charge(0x10192, -4 + 24);
    uint16_t left = (uint16_t)(rd16(loop + 2) - 1);
    wr16(loop + 2, left);
    if (left) {
        charge(0x10196, -4 + 32);
        return rd32(loop + 4);
    }
    charge(0x1019C, 56);
    wr32(voice + V_STACK, loop + 8);
    wr16(voice + V_STACK_LEFT, (uint16_t)(rd16(voice + V_STACK_LEFT) + 8));
    return at;
}

/* One of MusicCmdTable's, with the track at `at` after it. It returns where that goes on. The
   others just set something in the voice's record. */
static uint32_t MusicCmd(uint32_t command, uint32_t voice, uint32_t at, uint8_t arg)
{
    switch (command) {
    case 0x10170:
        MusicCmdLoop(voice, arg, at);
        break;
    case 0x10188:
        return MusicCmdLoopEnd(voice, at);
    case 0x101A6:
        MusicCmdEnd(voice);
        break;
    case 0x101C2: /* V_VIBRATO to V_TRILL: off or on */
    case 0x101C8:
    case 0x101CE:
    case 0x101D4:
    case 0x101DA:
        charge(command, 32);
        wr8(voice + V_VIBRATO + (command - 0x101C2) / 6, arg ? 0xFF : 0);
        break;
    case 0x101E0: /* V_VOLUME to V_VIBRATO_LENGTH */
    case 0x101E6:
    case 0x101EC:
    case 0x101F2:
    case 0x101F8:
    case 0x101FE:
    case 0x10204:
        charge(command, 28);
        wr16(voice + V_VOLUME + (command - 0x101E0) / 3, arg);
        break;
    case 0x1020A:
        charge(command, 28);
        wr16(voice + V_RELEASE_SHIFT, arg);
        break;
    case 0x10210:
        charge(command, 28);
        wr16(voice + V_RELEASE_STEP, arg);
        break;
    case 0x10216:
        charge(command, 28);
        wr8(voice + V_TRANSPOSE, arg);
        break;
    case 0x1021C:
        charge(command, 28);
        wr16(MusicTempo, arg);
        break;
    case 0x10222: /* no song has this one, or the next, which makes the border green */
        charge(command, 16);
        break;
    case 0x10224:
        charge(command, 32);
        hw_wr16(IO_PALETTE, 0x00F0);
        break;
    default:
        stop("the music has no command at $%06X", (unsigned)command);
    }
    return at;
}

/* $FF6A: a note starts, on a new channel, or a rest */
void VoiceNoteOn(uint32_t voice)
{
    if (ORIGINAL(0xFF6A, A0, voice))
        return;
    charge(0xFF6A, 28);
    leave_channel(voice, 0xFF70);
    charge(0xFF82, 24);
    if (rd16(voice + V_NOTE)) {
        charge(0xFF88, -4 + 56);
        uint32_t channel = ChannelAlloc(rd16(voice + V_PRIORITY), rd16(voice + V_OWNER));
        charge(0xFF98, 28);
        wr32(voice + V_CHANNEL, channel);
        if (channel) {
            int shift = rd16(voice + V_RELEASE_SHIFT) & 63;
            charge(0xFF9E, -4 + 148 + ((2 * shift + 1) & ~3));
            wr16(voice + V_VIBRATO_WAITS, rd16(voice + V_VIBRATO_DELAY));
            wr16(voice + V_VIBRATO_BY, rd16(voice + V_VIBRATO_STEP));
            wr16(voice + V_VIBRATO_LEFT, (uint16_t)((int16_t)rd16(voice + V_VIBRATO_LENGTH) >> 1));
            wr16(voice + V_VIBRATO_AT, 0);
            wr16(voice + V_RELEASE_WAIT, shift < 16 ? rd16(voice + V_WAIT) >> shift : 0);
            wr16(voice + V_RELEASE_AT, 0);
        }
    }
    charge(0xFFCA, 16);
}

/* $FF34: the track's commands up to its next note */
static void VoiceSequence(uint32_t voice)
{
    charge(0xFF34, 28);
    uint16_t wait = (uint16_t)(rd16(voice + V_WAIT) - 1);
    wr16(voice + V_WAIT, wait);
    if (!wait) {
        charge(0xFF3A, -4 + 16);
        uint32_t at = rd32(voice + V_TRACK);
        cpu_set_a3(at);
        for (;;) {
            charge(0xFF3E, 20);
            if (!rd8(voice + V_ON))
                break;
            charge(0xFF42, -4 + 24);
            uint8_t next = rd8(at);
            if (next < 0x80) {
                charge(0xFF5A, 64);
                wr8(voice + V_NOTE, next);
                wr8(voice + V_WAIT + 1, rd8(at + 1));
                wr32(voice + V_TRACK, at + 2);
                cpu_set_a3(at + 2);
                VoiceNoteOn(voice);
                break;
            }
            charge(0xFF48, -4 + 60);
            at = MusicCmd(rd32(MusicCmdTable + (uint8_t)(4 * next)), voice, at + 2, rd8(at + 1));
            cpu_set_a3(at);
            charge(0xFF58, 12);
        }
    }
    charge(0xFF68, 16);
}

/* How far the vibrato is from the note. It starts after a delay. */
static uint16_t vibrato(uint32_t voice)
{
    charge(0xFFF8, -4 + 24);
    uint16_t waits = rd16(voice + V_VIBRATO_WAITS);
    if (waits) {
        charge(0x1001C, 16);
        wr16(voice + V_VIBRATO_WAITS, (uint16_t)(waits - 1));
        return 0;
    }
    charge(0xFFFE, -4 + 28);
    uint16_t left = (uint16_t)(rd16(voice + V_VIBRATO_LEFT) - 1), by = rd16(voice + V_VIBRATO_BY);
    if (!left) {
        charge(0x10004, -4 + 36);
        left = rd16(voice + V_VIBRATO_LENGTH);
        by = (uint16_t)-by;
        wr16(voice + V_VIBRATO_BY, by);
    }
    wr16(voice + V_VIBRATO_LEFT, left);
    charge(0x1000E, 52);
    uint16_t at = (uint16_t)(rd16(voice + V_VIBRATO_AT) + by);
    wr16(voice + V_VIBRATO_AT, at);
    return at;
}

/* The voice's channel while it plays and has one, or 0. */
static uint32_t playing_on(uint32_t voice)
{
    charge(0xFFCC, 20);
    if (!rd8(voice + V_ON))
        return 0;
    charge(0xFFD2, 28);
    uint32_t channel = rd32(voice + V_CHANNEL);
    if (!channel)
        return 0;
    charge(0xFFDA, 36);
    return rd16(channel + CH_OWNER) == rd16(voice + V_OWNER) ? channel : 0;
}

/* $FFCC: a frame of a note */
void VoiceUpdate(uint32_t voice)
{
    if (ORIGINAL(0xFFCC, A0, voice))
        return;
    uint32_t channel = playing_on(voice);
    if (channel) {
        charge(0xFFE6, 64);
        wr16(channel + CH_PRIORITY, (uint16_t)(rd16(channel + CH_PRIORITY) - 1));
        uint16_t note = (uint16_t)(rd16(voice + V_NOTE) + rd16(voice + V_TRANSPOSE));
        if (rd8(voice + V_VIBRATO))
            note += vibrato(voice);
        charge(0x10020, 24);
        if (rd8(voice + V_TRILL)) {
            charge(0x10026, -4 + 28);
            if (rd16(VblCount) & 1) {
                charge(0x1002E, -4 + 8);
                note += 0xC00;
            }
        }
        charge(0x10032, 44);
        ChannelNoteSet(channel, (uint16_t)((note >> 4) - 0x180));

        charge(0x1003C, 48);
        uint16_t volume = rd16(voice + V_VOLUME), all = rd16(MusicVolume);
        if (rd16(voice + V_WAIT) <= rd16(voice + V_RELEASE_WAIT)) {
            charge(0x1004A, -4 + 52);
            uint16_t less = (uint16_t)(rd16(voice + V_RELEASE_AT) + rd16(voice + V_RELEASE_STEP));
            wr16(voice + V_RELEASE_AT, less);
            volume -= less;
            if (volume & 0x8000) {
                charge(0x10058, -4 + 4);
                volume = 0;
            }
        }
        charge(0x1005A, 56 + mulu_cycles(all, 8));
        volume = (uint16_t)((uint16_t)(volume * (uint32_t)all) >> 10);
        if (volume > 15) {
            charge(0x10068, -4 + 4);
            volume = 15;
        }
        charge(0x1006A, 20);
        ChannelVolumeSet(channel, (uint8_t)volume);
    }
    charge(0x1006E, 16);
}

/* $FF14 */
static void MusicStep(void)
{
    static const uint32_t at[] = {0xFF14, 0xFF1A, 0xFF20, 0xFF26};
    for (uint32_t i = 0; i < 4; i++) {
        uint32_t voice = MusicVoices + i * VOICE_SIZE;
        charge(at[i], i < 3 ? 28 : 8);
        charge(0xFF2A, 20);
        VoiceSequence(voice);
        charge(0xFF2E, 20);
        VoiceUpdate(voice);
        charge(0xFF32, 16);
    }
}

/* $FEFE */
static void MusicTick(void)
{
    charge(0xFEFE, 40);
    wr16(MusicTempoAcc, (uint16_t)(rd16(MusicTempoAcc) - rd16(MusicTempo)));
    for (;;) {
        charge(0xFF10, 12);
        if (!(rd16(MusicTempoAcc) & 0x8000))
            break;
        charge(0xFF08, 20);
        MusicStep();
        charge(0xFF0A, 20);
        wr16(MusicTempoAcc, (uint16_t)(rd16(MusicTempoAcc) + 12));
    }
    charge(0xFF12, -4 + 16);
}

/* MusicOff is for the songs of the levels, and not for the jingles. */
static bool song_is_off(uint16_t song)
{
    static const uint16_t songs[] = {1, 2, 3, 4, 8};
    charge(0xFD1C, 24);
    if (!rd8(MusicOff))
        return false;
    for (uint32_t i = 0; i < 5; i++) {
        charge(i ? 0xFD26 + 6 * i : 0xFD22, -4 + (i ? 20 : 32));
        if (song == songs[i]) {
            charge(0xFD44, i < 4 ? 44 : -4 + 44);
            return true;
        }
    }
    return false;
}

/* $FD0A: a new SongRequest fades the song out first */
void TaskMusic(void)
{
    charge(0xFD0A, 56);
    wr16(MusicVolume, FULL_VOLUME);
    wr16(SongCurrent, 0xFFFF);
    MusicSetSong(0);
    for (;;) {
        uint16_t song = rd16(SongRequest);
        if (song_is_off(song)) {
            wr16(MusicVolume, 0);
            wr16(SongCurrent, 0);
        } else {
            bool fades = false;
            charge(0xFD4E, 36);
            uint16_t current = rd16(SongCurrent);
            if (current != song) {
                int before = 0;
                charge(0xFD58, -4 + 16);
                if (current) {
                    charge(0xFD5C, -4 + 28);
                    uint16_t volume = rd16(MusicVolume);
                    wr16(MusicVolume, (uint16_t)(volume - 4));
                    fades = volume >= 4;
                    before = -4;
                }
                if (!fades) {
                    charge(0xFD62, before + 32);
                    MusicSetSong(song);
                }
            }
            if (!fades) {
                charge(0xFD6A, 16);
                wr16(MusicVolume, FULL_VOLUME);
            }
        }
        charge(0xFD70, 20);
        Yield();
        charge(0xFD74, 20);
        MusicTick();
        charge(0xFD78, 12);
    }
}
