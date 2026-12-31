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
