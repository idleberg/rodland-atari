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

/* $EFDE */
void ChannelStop(uint32_t channel)
{
    if (ORIGINAL(0xEFDE, A1, channel))
        return;
    charge(0xEFDE, 20);
    charge(0xEFE6, 16);
    psg_write(rd8(channel + CH_VOLUME), rd8(channel + CH_VOLUME + 1));
    cpu_set_a4(0xFFFF8800); /* the sound chip, from $8800.w */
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

/* $101A6: a track's end */
void MusicCmdEnd(uint32_t voice)
{
    if (ORIGINAL(0x101A6, A0, voice))
        return;
    charge(0x101A6, 40);
    wr8(voice + V_ON, 0);
    uint32_t channel = rd32(voice + V_CHANNEL);
    if (channel) {
        charge(0x101AE, -4 + 36);
        if (rd16(channel + CH_OWNER) == rd16(voice + V_OWNER)) {
            charge(0x101B8, -4 + 20);
            ChannelStop(channel);
            charge(0x101BC, 24);
            wr32(voice + V_CHANNEL, 0);
        }
    }
    charge(0x101C0, 16);
}

/* $10222 and $10224, which no song has: the second makes the border green */
void MusicCmdNone(void) { charge(0x10222, 16); }
void MusicCmdGreen(void)
{
    charge(0x10224, 32);
    hw_wr16(IO_PALETTE, 0x00F0);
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
