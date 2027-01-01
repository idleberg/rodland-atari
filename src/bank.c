/* From the disk to frames that can be drawn: loads, packs and the banks of graphics. From the Amiga
   port's src/bank.c. */
#include "game.h"

#include "disk.h"

/* --- The disk --- */

/* $F4EA: until it succeeds */
void DiskReadRetry(uint16_t sector, uint16_t count, uint16_t flags, uint32_t to)
{
    if (ORIGINAL(0xF4EA, D0, 0, D1, sector, D2, count, D3, flags, A0, to))
        return;
    bool failed;
    charge(0xF4EA, 48);
    do {
        charge(0xF4EE, 72);
        failed = DiskIo(sector, count, flags, to);
        charge(0xF4F4, 16);
    } while (failed);
    charge(0xF4F8, -4 + 24);
}

/* $F4FE: reads nothing, and then the motor goes off */
void DiskMotorOff(void)
{
    if (ORIGINAL(0xF4FE))
        return;
    charge(0xF4FE, 24);
    if (rd8(DiskDriveInUse)) {
        charge(0xF504, -4 + 48);
        DiskIo(0, 0, DISK_MOTOR_OFF, 0);
        charge(0xF512, 16);
        wr8(DiskDriveInUse, 0);
    }
    charge(0xF516, 16);
}

/* $FB8E */
pack_place PackLookup(uint16_t pack)
{
    if (ORIGINAL(0xFB8E, D0, pack))
        return (pack_place){cpu_reg(D0), (uint16_t)cpu_reg(D1), (uint16_t)cpu_reg(D2)};
    charge(0xFB8E, 80);
    uint32_t at = PackTable + 8u * pack;
    return (pack_place){rd32(at + 4), rd16(at), rd16(at + 2)};
}

/* --- Packs --- */

/* Its numbers have a few bits each, and those come with something added. How many bits, and what's
   added, is in tables of the original's. */
#define LITERAL_BITS 0xFADEu
#define LITERAL_BASE 0xFAE2u
#define LENGTH_BITS 0xFB1Au
#define LENGTH_BASE 0xFB1Fu
#define OFFSET_BITS 0xFB66u /* one less */
#define OFFSET_BASE 0xFB6Au /* words */

/* src/disk.c unpacks the same format, but not with the original's charges, and not in one piece of
   memory. A pack is read from its end to its start, and unpacked from the end, too: $100 bytes
   after where it ends, so that it isn't overtaken. */
typedef struct {
    uint32_t in, out; /* the last byte that was read, and written */
    uint8_t bits;     /* those to come, from the top, and then a 1 */
} unpacker;

/* $FA8E */
static uint32_t read_long(uint32_t at)
{
    uint32_t v = 0;
    charge(0xFA8E, 4);
    for (int i = 0; i < 4; i++) {
        charge(0xFA90, 44);
        v = v << 8 | rd8(at++);
    }
    charge(0xFA98, 4 + 16);
    return v;
}

/* $FAE6 */
static unsigned next_bit(unpacker *u)
{
    charge(0xFAE6, 20);
    unsigned bit = u->bits >> 7;
    u->bits = (uint8_t)(u->bits << 1);
    if (!u->bits) { /* that was the 1 at the end */
        charge(0xFAEA, -4 + 20);
        uint8_t next = rd8(--u->in);
        u->bits = (uint8_t)(next << 1 | bit);
        bit = next >> 7;
    }
    charge(0xFAEE, 16);
    return bit;
}

/* A number of n bits, by the loop at at. What comes after it has 4 cycles more to charge. */
static uint16_t next_bits(unpacker *u, int n, uint32_t at)
{
    unsigned v = 0;
    for (; n; n--) {
        charge(at, 20);
        v = v << 1 | next_bit(u);
        charge(at + 2, 20);
    }
    return (uint16_t)v;
}

/* How many bits are 1 before one is 0, but only up to most, by the loop at at. Then what comes
   after it has 4 cycles more to charge. */
static uint32_t count_ones(unpacker *u, uint32_t most, uint32_t at)
{
    for (uint32_t n = 0; n < most; n++) {
        charge(at, 20);
        unsigned bit = next_bit(u);
        charge(at + 2, 12);
        if (!bit)
            return n;
        charge(at + 4, -4 + 12);
    }
    return most;
}

/* $FA9A: bytes that are in the pack as they are, if there are any here */
static void copy_literals(unpacker *u)
{
    charge(0xFA9A, 24);
    unsigned bit = next_bit(u);
    charge(0xFA9E, 12);
    if (bit) {
        uint32_t more = 0; /* than one */
        charge(0xFAA0, -4 + 24);
        bit = next_bit(u);
        charge(0xFAA4, 12);
        if (bit) { /* a longer number each time that all of its bits are 1 */
            uint32_t i = 3;
            charge(0xFAA6, -4 + 4);
            for (;; i--) {
                int n = rd8(LITERAL_BITS + i);
                charge(0xFAA8, 44 + ((2 * n + 1) & ~3)); /* a shift by n */
                more = next_bits(u, n, 0xFAB8);
                charge(0xFAC0, 4 + 16);
                if (!i)
                    break;
                charge(0xFAC4, -4 + 16);
                if (more != (1u << n) - 1)
                    break;
            }
            charge(0xFACA, 24);
            more += rd8(LITERAL_BASE + i);
        }
        charge(0xFAD2, 8);
        for (uint32_t n = 0; n <= more; n++) {
            charge(0xFAD4, 28);
            wr8(--u->out, rd8(--u->in));
        }
        charge(0xFADA, 4 + 8);
    }
    charge(0xFADC, 16);
}

/* $FAF0: how many bytes are copied from what's unpacked already */
static uint16_t match_length(unpacker *u)
{
    charge(0xFAF0, 4);
    uint32_t i = 4 - count_ones(u, 4, 0xFAF2);
    charge(0xFAFA, (i ? 0 : 4) + 36);
    int n = rd8(LENGTH_BITS + i);
    uint16_t length = 0;
    if (n) {
        charge(0xFB04, -4 + 8);
        length = next_bits(u, n, 0xFB08);
    }
    charge(0xFB10, (n ? 4 : 0) + 40);
    return (uint16_t)(length + rd8(LENGTH_BASE + i));
}

/* $FB24: and how far that is from where they go, with a length of its own between the two */
static uint16_t match_offset(unpacker *u, uint16_t length)
{
    uint16_t offset;
    charge(0xFB24, 24);
    if (length == 2) {
        charge(0xFB4E, 28);
        unsigned bit = next_bit(u);
        charge(0xFB54, 12);
        if (bit)
            charge(0xFB56, -4 + 8);
        offset = next_bits(u, bit ? 9 : 6, 0xFB5A);
        charge(0xFB62, 4 + 20);
        return (uint16_t)(offset + (bit ? 0x40 : 0));
    }
    charge(0xFB2C, -4 + 4);
    uint32_t i = 2 - count_ones(u, 2, 0xFB2E);
    charge(0xFB36, (i ? 0 : 4) + 24);
    offset = next_bits(u, rd8(OFFSET_BITS + i) + 1, 0xFB3E);
    charge(0xFB46, 4 + 40);
    return (uint16_t)(offset + rd16(OFFSET_BASE + 2 * i));
}

/* $FA22: unpacks the pack at `at` to the same place, and clears the $10C bytes after it. It returns
   the size, or 0 if there's no pack. */
uint32_t Unpack(uint32_t at)
{
    if (ORIGINAL(0xFA22, A0, at))
        return cpu_reg(D0);
    uint32_t size = 0, from = 0;
    charge(0xFA22, 44);
    charge(0xFA2E, 144);
    uint32_t magic = read_long(at);
    charge(0xFA36, 24);
    if (magic == PACK_MAGIC) {
        uint32_t start = at + PACK_HEADER_SIZE;
        charge(0xFA3E, 20);
        uint32_t end = start + read_long(at + 4) + 0x100;
        charge(0xFA40, 60);
        unpacker u = {start + read_long(at + 8), end, 0};
        charge(0xFA50, 28);
        u.bits = rd8(--u.in);
        for (;;) {
            charge(0xFA56, 20);
            copy_literals(&u);
            charge(0xFA58, 20);
            if (u.in <= start)
                break;
            charge(0xFA5E, 20);
            uint16_t length = match_length(&u);
            charge(0xFA62, 20);
            uint16_t offset = match_offset(&u, length);
            charge(0xFA66, 48);
            from = u.out + offset + length - 1u;
            if (!offset) { /* the last byte again */
                charge(0xFA74, -4 + 8);
                from = u.out + 1;
            }
            for (; length; length--) {
                charge(0xFA78, 28);
                wr8(--u.out, rd8(--from));
            }
            charge(0xFA7E, 4 + 12);
        }
        charge(0xFA80, 28);
        from = u.out;
        size = end - from;
    } else {
        charge(0xFA88, 4);
    }
    charge(0xFA8A, 12);
    charge(0xFB72, 28);
    if (size) { /* down to where the pack was */
        uint32_t to = at, moved = from - at;
        for (uint32_t n = 0; n < size; n++) {
            charge(0xFB7A, (n ? 0 : -4) + 32);
            wr8(to++, rd8(from++));
        }
        for (uint32_t n = 0; n < moved; n++) {
            charge(0xFB80, (n ? 0 : -4) + 32);
            wr8(to++, 0);
        }
    }
    charge(0xFB86, (size ? -4 : 0) + 140);
    charge(0xFA28, 44);
    return size;
}

/* --- Frames --- */

#define ReverseBits 0xC206u /* each byte, from right to left */

/* $C0AA: what the pack leaves out of the header, and the mask: a pixel is drawn where any plane
   differs from the colour that isn't */
static void FrameInit(uint32_t frame)
{
    uint16_t width = rd16(frame + F_WIDTH), height = rd16(frame + F_HEIGHT);
    uint16_t words = (uint16_t)((int16_t)(width + 15) >> 4);
    uint16_t plane = (uint16_t)(2 * words * height);
    charge(0xC0AA, 168 + mulu_cycles(height, 8));
    wr32(frame + F_MIRROR, frame);
    wr16(frame + F_WORDS, words);
    wr16(frame + F_PLANE, plane);
    wr16(frame + F_SPARE, (uint16_t)(16 * words - width));
    uint32_t mask = AllocMemWait((uint32_t)(int16_t)plane), from = frame + F_DATA;
    charge(0xC0DA, 176);
    uint16_t key = rd16(frame + F_KEY);
    wr32(frame + F_MASK, mask);
    for (uint16_t n = plane / 2;; n--, from += 2, mask += 2) {
        charge(0xC126, 12);
        if (!n)
            break;
        charge(0xC10C, 72);
        uint16_t drawn = 0;
        for (uint32_t i = 0; i < 4; i++)
            drawn |= rd16(from + i * plane) ^ (key >> i & 1 ? 0xFFFF : 0);
        wr16(mask, drawn);
    }
    charge(0xC12A, 4 + 16);
    cpu_set_a3(from + 2u * plane), cpu_set_a4(from + 3u * plane);
}

/* $CBFC: from one plane after the other to all four of them in each row, as SpriteDraw32 wants it.
   A frame that's wider than two words has them in each word, as the screen does. */
void FrameInterleave(uint32_t frame)
{
    if (ORIGINAL(0xCBFC, A0, frame))
        return;
    uint32_t task = CurrentTask;
    uint16_t plane = rd16(frame + F_PLANE), words = rd16(frame + F_WORDS);
    charge(0xCBFC, 16);
    cpu_set_task(frame); /* the original has it in A5, and a VBL is found by that */
    charge(0xCC00, 44);
    uint32_t size = (uint16_t)(4 * plane), copy = AllocMemWait(size);
    uint32_t from = frame + F_DATA, to = copy, end = copy + 4u * plane;
    charge(0xCC0C, 12);
    charge(0xCC0E, -4 + 72);
    if (words > 2) {
        charge(0xCC24, -4 + 4);
        words = 1;
    }
    charge(0xCC26, 80);
    for (;; from += 2u * words) {
        charge(0xCC64, (to == copy ? 0 : 4) + 16);
        if (to >= end)
            break;
        for (uint32_t i = 0; i < 4; i++) {
            uint32_t block = 0xCC3C + 10 * i;
            charge(block, (i ? 4 : 0) + 16);
            for (uint32_t n = 0;; n++, to += 2) {
                charge(block + 6, 12);
                if (n == words)
                    break;
                charge(block + 4, 12);
                wr16(to, rd16(from + i * plane + 2 * n));
            }
        }
    }
    cpu_set_a3(from + 2u * plane), cpu_set_a4(from + 3u * plane);
    charge(0xCC68, 44);
    for (uint32_t n = 0;; n += 2) {
        charge(0xCC78, 12);
        if (n == size)
            break;
        charge(0xCC76, 12);
        wr16(frame + F_DATA + n, rd16(copy + n));
    }
    charge(0xCC7C, 4 + 52);
    FreeMem(copy, size);
    charge(0xCC8A, 16);
    cpu_set_task(task);
    charge(0xCC8E, 16);
}

/* $C1C4: a plane, or the mask. In a frame of up to two words, a quarter of the picture is as long
   as a plane, and has whole rows too. $C39A is the same for a plane of a wider frame, which has
   every fourth word there. */
static void MirrorPlane(uint32_t frame, uint32_t from, uint32_t to, bool wide)
{
    uint16_t words = rd16(frame + F_WORDS), spare = rd16(frame + F_SPARE); /* 0 to 15 */
    uint32_t step = wide ? 8 : 2;
    charge(wide ? 0xC39A : 0xC1C4, wide ? 64 : 48);
    if (wide)
        cpu_set_a4(ReverseBits);
    for (uint16_t rows = rd16(frame + F_HEIGHT); rows; rows--) {
        uint16_t before = 0;
        charge(wide ? 0xC3B0 : 0xC1D6, 20);
        to += step * words;
        for (uint16_t n = words; n; n--, from += step) {
            /* a rol.l by spare */
            charge(wide ? 0xC3B8 : 0xC1DE, (wide ? 148 : 132) + ((2 * spare + 3) & ~3));
            uint16_t v =
                (uint16_t)(rd8(ReverseBits + rd8(from + 1)) << 8 | rd8(ReverseBits + rd8(from)));
            wr16(to -= step, (uint16_t)(v << spare | before >> (16 - spare)));
            before = v;
        }
        charge(wide ? 0xC3DC : 0xC1FE, 4 + 20);
        to += step * words;
        if (rows == 1)
            charge(wide ? 0xC3E2 : 0xC204, 4 + 16);
    }
    cpu_set_a3(to);
}

/* $C156 */
static void FrameMirror(uint32_t frame)
{
    static const uint8_t same[] = {F_WIDTH, F_HEIGHT, F_Y, F_WORDS, F_PLANE, F_SPARE};
    uint16_t plane = rd16(frame + F_PLANE);
    bool wide = rd16(frame + F_WORDS) > 2;
    charge(0xC156, 28);
    charge(wide ? 0xC306 : 0xC160, 68);
    uint32_t mirror = AllocMemWait((uint32_t)(int16_t)(F_DATA + 5 * plane));
    charge(wide ? 0xC31C : 0xC176, wide ? 252 : 228);
    for (uint32_t i = 0; i < sizeof same; i++)
        wr16(mirror + same[i], rd16(frame + same[i]));
    wr16(mirror + F_X, (uint16_t)(rd16(frame + F_WIDTH) - rd16(frame + F_X)));
    wr32(frame + F_MIRROR, mirror);
    wr32(mirror + F_MIRROR, frame);
    uint32_t from = frame + F_DATA, to = mirror + F_DATA;
    for (uint32_t i = 0; i < 4; i++) {
        if (i)
            charge(wide ? 0xC356 + 10 * i : 0xC1B4 + 2 * i, wide ? 64 : 20);
        uint32_t at = i * (wide ? 2 : plane);
        MirrorPlane(frame, from + at, to + at, wide);
    }
    if (wide)
        charge(0xC37E, 84 + mulu_cycles(rd16(frame + F_HEIGHT), 8));
    else
        charge(0xC1BC, 32);
    to += 4u * plane;
    wr32(mirror + F_MASK, to);
    MirrorPlane(frame, rd32(frame + F_MASK), to, false);
}

/* $C148: makes it the first time */
uint32_t FrameMirrorGet(uint32_t frame)
{
    if (ORIGINAL(0xC148, A0, frame))
        return cpu_reg(A0);
    charge(0xC148, 28);
    if (rd32(frame + F_MIRROR) == frame) {
        charge(0xC14E, 20);
        FrameMirror(frame);
    }
    charge(0xC150, 32);
    return rd32(frame + F_MIRROR);
}

/* --- Banks --- */

/* A bank is a pack in memory, with a table of 32 frames before it. */
#define BANKS 32
#define BANK_DATA 0x80

#define LOW_MEMORY 0x10000 /* with less than that, all banks go */

/* $BF38 */
void BankRef(uint16_t bank)
{
    if (ORIGINAL(0xBF38, D0, bank))
        return;
    charge(0xBF38, 48);
    wr16(BankRefs + 2u * bank, (uint16_t)(rd16(BankRefs + 2u * bank) + 1));
}

/* $BF44 */
void BankUnref(uint16_t bank)
{
    if (ORIGINAL(0xBF44, D0, bank))
        return;
    charge(0xBF44, 48);
    wr16(BankRefs + 2u * bank, (uint16_t)(rd16(BankRefs + 2u * bank) - 1));
}

/* $BF16: index has the bank and the frame, a byte each */
uint32_t BankFrame(uint16_t index)
{
    if (ORIGINAL(0xBF16, D0, index))
        return cpu_reg(SR) & Z ? 0 : cpu_reg(A0);
    charge(0xBF16, 72);
    uint32_t frame = 0, bank = rd32(BankPtrs + 4 * (index >> 8 & 0x1F));
    if (bank) {
        charge(0xBF28, -4 + 40);
        frame = rd32(bank + 4 * (index & 0x1F));
    }
    charge(0xBF36, 16);
    return frame;
}

/* The size of a frame, and of the four planes after it */
static uint32_t frame_size(uint32_t frame)
{
    return F_DATA + (uint32_t)(int16_t)(4 * rd16(frame + F_PLANE));
}

/* $C428: its mask, and the mirrored one, which has that at its own end */
static void FrameFree(uint32_t frame)
{
    charge(0xC428, 64);
    FreeMem(rd32(frame + F_MASK), (uint32_t)(int16_t)rd16(frame + F_PLANE));
    charge(0xC438, 44);
    uint32_t mirror = rd32(frame + F_MIRROR);
    if (mirror != frame) {
        charge(0xC442, 60);
        FreeMem(mirror, (uint32_t)(int16_t)(F_DATA + 5 * rd16(mirror + F_PLANE)));
    }
    charge(0xC458, 16);
}

/* $C3E4 */
void BankFree(uint16_t bank, uint32_t at)
{
    if (ORIGINAL(0xC3E4, D0, bank, A0, at))
        return;
    charge(0xC3E4, 32);
    uint32_t size = BANK_DATA + PackLookup(bank).size, frame = at + BANK_DATA;
    charge(0xC3EA, 72);
    for (;; frame += frame_size(frame)) {
        charge(0xC410, 16);
        if (frame >= at + size)
            break;
        charge(0xC3FA, 44);
        FrameFree(frame);
        charge(0xC400, 64);
    }
    charge(0xC414, 72);
    FreeMem(at, size + PACK_SPACE);
}

/* $BF50: also those that something refers to, which BankLoadPending gets back */
void BankFreeAll(void)
{
    if (ORIGINAL(0xBF50))
        return;
    charge(0xBF50, 12);
    for (uint16_t i = 0; i < BANKS; i++) {
        charge(0xBF56, 24);
        uint32_t bank = rd32(BankPtrs + 4u * i);
        if (bank) {
            charge(0xBF5A, -4 + 48);
            BankFree(i, bank);
            charge(0xBF64, 48);
            wr32(BankPtrs + 4u * i, 0);
        }
        charge(0xBF6A, 32);
    }
    charge(0xBF74, -4 + 16);
}

/* From the cmpi.l at at: whether there's little memory. Then all banks go, and the border shows
   it. */
static bool memory_is_low(uint32_t at)
{
    uint32_t largest = MemLargest();
    charge(at, 24);
    if (largest >= LOW_MEMORY)
        return false;
    charge(at + 8, 36);
    hw_wr16(IO_PALETTE, 0x0F0F);
    BankFreeAll();
    return true;
}

/* $BF76: the banks that are loaded, and that nothing refers to */
void BankFreeUnused(void)
{
    if (ORIGINAL(0xBF76))
        return;
    charge(0xBF76, 20);
    if (memory_is_low(0xBF7A)) {
        charge(0xBF8A, 12);
        charge(0xBFBA, 16);
        return;
    }
    charge(0xBF8C, 20);
    for (uint16_t i = 0; i < BANKS; i++) {
        charge(0xBF96, 20);
        if (!rd16(BankRefs + 2u * i)) {
            charge(0xBF9A, -4 + 24);
            uint32_t bank = rd32(BankPtrs + 4u * i);
            if (bank) {
                charge(0xBF9E, -4 + 56);
                BankFree(i, bank);
                charge(0xBFA8, 56);
                wr32(BankPtrs + 4u * i, 0);
            }
        }
        charge(0xBFAE, 40);
    }
    charge(0xBFBA, -4 + 16);
}

/* $C018 */
static uint32_t BankLoad(uint16_t i)
{
    charge(0xC018, 20);
    pack_place pack = PackLookup(i);
    charge(0xC01C, 84);
    uint32_t size = BANK_DATA + pack.size, bank = AllocMemWait(size + PACK_SPACE), frame = bank;
    charge(0xC030, 48);
    charge(0xC036, -4 + 60);
    DiskReadRetry(pack.sector, pack.count, 0, bank + BANK_DATA);
    charge(0xC046, 44);
    charge(0xC04E, -4 + 52);
    Unpack(bank + BANK_DATA);
    charge(0xC05A, 64);
    for (; frame < bank + BANK_DATA; frame += 4) {
        charge(0xC068, 32);
        wr32(frame, 0);
    }
    charge(0xC06E, 4 + 12);
    for (uint32_t entry = bank;; entry += 4) {
        charge(0xC090, 16);
        if (frame >= bank + size)
            break;
        charge(0xC070, 64);
        wr32(entry, frame);
        FrameInit(frame);
        charge(0xC078, 56);
        FrameInterleave(frame);
        charge(0xC080, 72);
        frame += frame_size(frame);
    }
    charge(0xC094, 32);
    return bank;
}

/* $C12C */
void BankMirror(uint16_t bank)
{
    if (ORIGINAL(0xC12C, D0, bank))
        return;
    charge(0xC12C, 40);
    for (int i = 0x1F; i >= 0; i--) {
        charge(0xC134, 28);
        uint32_t frame = BankFrame((uint16_t)(bank << 8 | i));
        charge(0xC13A, 12);
        if (frame) {
            charge(0xC13C, -4 + 20);
            FrameMirrorGet(frame);
        }
        charge(0xC13E, 28);
    }
    charge(0xC144, -4 + 24);
}

/* $BFBC: the banks that something refers to, and that aren't loaded. Three of them get all their
   mirrored frames, and the others when those are first drawn. */
void BankLoadPending(void)
{
    static const uint16_t mirrored[] = {0, 1, 0x17};
    if (ORIGINAL(0xBFBC))
        return;
    charge(0xBFBC, 20);
    memory_is_low(0xBFC0);
    charge(0xBFD0, 20);
    for (uint16_t i = 0; i < BANKS; i++) {
        uint16_t refs = rd16(BankRefs + 2u * i);
        charge(0xBFDA, 20);
        if (refs) {
            charge(0xBFDE, -4 + 24);
            if (!rd32(BankPtrs + 4u * i)) {
                charge(0xBFE2, -4 + 76);
                wr16(BankRefs + 2u * i, 0);
                uint32_t bank = BankLoad(i);
                charge(0xBFEE, 64);
                wr32(BankPtrs + 4u * i, bank);
                wr16(BankRefs + 2u * i, refs);
            }
        }
        charge(0xBFF8, 40);
    }
    for (uint32_t i = 0; i < 3; i++) {
        charge(0xC004 + 6 * i, (i ? 0 : -4) + 24);
        BankMirror(mirrored[i]);
    }
    charge(0xC016, 16);
}
