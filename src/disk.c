#include "disk.h"

#include <stdio.h>
#include <string.h>

#include "mem.h"
#include "sha256.h"

/* "RNC\1", unpacked size, packed size; all big-endian. Despite the magic this
   is not ProPack's Huffman method 1, and there are no CRCs. */
#define PACK_HEADER_SIZE 12
#define PACK_MAGIC 0x524E4301u

/* Translation of the bootblock unpacker at $16C. The stream is read backwards
   from the end of the packed data, and the output is written backwards from
   the end of the unpacked data. Bits come MSB-first from a byte buffer whose
   lowest set bit is a sentinel. Labels name the 68k routines. */

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

typedef struct {
    const uint8_t *start, *p; /* p moves down towards start */
    unsigned buf;
    int err;
} Bits;

/* $224 */
static int getbit(Bits *b)
{
    int c = b->buf >> 7 & 1;
    b->buf = b->buf << 1 & 0xFF;
    if (b->buf)
        return c;
    if (b->p == b->start) {
        b->err = 1;
        return 0;
    }
    unsigned next = *--b->p;
    b->buf = (next << 1 | (unsigned)c) & 0xFF;
    return next >> 7;
}

static unsigned getbits(Bits *b, int n)
{
    unsigned v = 0;
    while (n--)
        v = v << 1 | (unsigned)getbit(b);
    return v;
}

/* $1D8: number of literal bytes that follow */
static unsigned literal_count(Bits *b)
{
    static const uint8_t bits[4] = {10, 3, 2, 2}, base[4] = {14, 7, 4, 1};
    if (!getbit(b))
        return 0;
    if (!getbit(b))
        return 1;
    int i = 3;
    unsigned n;
    for (;;) {
        n = getbits(b, bits[i]);
        if (i == 0 || n != (1u << bits[i]) - 1)
            break;
        i--;
    }
    return n + base[i] + 1;
}

/* $22E: match length */
static unsigned match_length(Bits *b)
{
    static const uint8_t bits[5] = {10, 2, 1, 0, 0}, base[5] = {10, 6, 4, 3, 2};
    int i = 4;
    while (i > 0 && getbit(b))
        i--;
    return getbits(b, bits[i]) + base[i];
}

/* $262: match offset */
static unsigned match_offset(Bits *b, unsigned length)
{
    static const uint8_t bits[3] = {12, 5, 8};
    static const uint16_t base[3] = {0x120, 0, 0x20};
    if (length == 2)
        return getbit(b) ? getbits(b, 9) + 0x40 : getbits(b, 6);
    int i = 2;
    while (i > 0 && getbit(b))
        i--;
    return getbits(b, bits[i]) + base[i];
}

long disk_unpack(const uint8_t *in, size_t in_len, uint8_t *out, size_t out_cap)
{
    if (in_len < PACK_HEADER_SIZE || be32(in) != PACK_MAGIC)
        return DISK_ERR_FORMAT;
    uint32_t unpacked = be32(in + 4), packed = be32(in + 8);
    if (packed == 0 || packed > in_len - PACK_HEADER_SIZE || unpacked > out_cap)
        return DISK_ERR_FORMAT;

    Bits b = {in + PACK_HEADER_SIZE, in + PACK_HEADER_SIZE + packed, 0, 0};
    b.buf = *--b.p;
    size_t o = unpacked;
    for (;;) {
        unsigned n = literal_count(&b);
        if (b.err || n > o || n > (size_t)(b.p - b.start))
            return DISK_ERR_DATA;
        while (n--)
            out[--o] = *--b.p;
        if (b.p == b.start)
            break;

        unsigned length = match_length(&b), offset = match_offset(&b, length);
        size_t from = offset ? o + offset + length - 1 : o + 1;
        if (b.err || length > o || from > unpacked)
            return DISK_ERR_DATA;
        while (length--)
            out[--o] = out[--from];
    }
    return o == 0 ? (long)unpacked : DISK_ERR_DATA;
}

/* --- The disk image --- */

#define PACKS 46

/* The main program, which is the first pack. */
#define PROGRAM 0x1000u
#define PROGRAM_SIZE 78888

/* Its SHA-256: what a disk image is accepted by. */
static const uint8_t Accepted[32] = {
    0x82, 0x63, 0x5b, 0x38, 0x9f, 0xe0, 0xac, 0x7a, 0x26, 0xcd, 0x58, 0xef, 0x53, 0xb3, 0xbf, 0xe6,
    0x32, 0x98, 0xb2, 0x0b, 0x0e, 0xb4, 0xb4, 0xc0, 0x7c, 0xff, 0xd6, 0xec, 0x60, 0x66, 0x5c, 0x88};

#define REFUSED "not Rod-Land's disk image, or a damaged one: "

uint8_t disk[DISK_SIZE];

/* What's left of the file, or of one of its track records. */
typedef struct {
    const uint8_t *p;
    size_t left;
} span;

/* The next n bytes, or NULL if there are fewer left. */
static const uint8_t *take(span *s, size_t n)
{
    const uint8_t *p = s->p;
    if (n > s->left)
        return NULL;
    s->p += n;
    s->left -= n;
    return p;
}

/* A little-endian number of n bytes, up to 4. */
static uint32_t le(const uint8_t *p, int n)
{
    uint32_t v = 0;
    while (n--)
        v = v << 8 | p[n];
    return v;
}

/* Copies a track record's sectors to disk, but not the ones that the floppy controller couldn't
   read, and marks each one in good. False if a length in it is wrong. */
static bool read_track(span *file, bool good[DISK_SIZE / SECTOR_SIZE])
{
    const uint8_t *head = take(file, 16);
    size_t size = head ? le(head, 4) : 0;
    if (size < 16)
        return false;
    span rest = {take(file, size - 16), size - 16};
    size_t sectors = le(head + 10, 2) & 1 ? le(head + 8, 2) : 0;
    const uint8_t *d = rest.p ? take(&rest, 16 * sectors) : NULL;
    if (!d || !take(&rest, le(head + 4, 4))) /* the fuzzy mask */
        return false;

    unsigned track = head[14] & 0x7F, side = head[14] >> 7;
    for (; track < 80 && sectors--; d += 16) {
        size_t at = le(d, 4);
        unsigned sector = d[10];
        if (d[14] != 0 || d[8] != track || sector < 1 || sector > 10 || d[11] != 2 ||
            at > rest.left || rest.left - at < SECTOR_SIZE)
            continue;
        unsigned n = (track + 80 * side) * 10 + sector - 1;
        memcpy(disk + n * SECTOR_SIZE, rest.p + at, SECTOR_SIZE);
        good[n] = true;
    }
    return true;
}

/* All of memory for the entry point, $4EB4. The numbers are what the original has there. */
static void build_entry_image(const uint8_t *program)
{
    memset(ram, 0, sizeof ram);
    /* The game draws a second screen at the address in $0 when it has none. In the system ROM,
       which the Atari shows there, that's past the end of memory. So it is here. */
    wr32(0, 0x200000);
    for (uint32_t a = 0x28; a < 0x80; a += 4)
        wr32(a, 0xC898); /* an rte */
    for (uint32_t a = 0x100; a < 0x200; a += 4)
        wr32(a, 0xC898);
    wr32(0x118, 0xC45A); /* the keyboard controller's interrupt */
    memcpy(&ram[PROGRAM], program, PROGRAM_SIZE);
    wr8(0x136E4, 0xFF); /* as the code at $55E8 sets it */
}

bool disk_load(const uint8_t *file, size_t size, char *err, size_t errlen)
{
    static uint8_t program[PROGRAM_SIZE], unpacked[RAM_SIZE];
    bool good[DISK_SIZE / SECTOR_SIZE] = {false};
    span left = {file, size};
    const uint8_t *head = take(&left, 16);
    if (!head || memcmp(head, "RSY\0\3\0", 6) != 0) {
        snprintf(err, errlen, "not a .stx disk image");
        return false;
    }
    memset(disk, 0, sizeof disk);
    for (int i = 0; i < head[10]; i++)
        if (!read_track(&left, good)) {
            snprintf(err, errlen, REFUSED "track record %d is cut short", i + 1);
            return false;
        }
    for (unsigned n = PACKS_START / SECTOR_SIZE; n * SECTOR_SIZE < PACKS_END; n++)
        if (!good[n]) {
            snprintf(err, errlen, REFUSED "track %u, side %u, sector %u is missing or has an error",
                     n / 10 % 80, n / 800, n % 10 + 1);
            return false;
        }

    uint8_t sum[32];
    if (disk_unpack(disk + PACKS_START, PACKS_END - PACKS_START, program, PROGRAM_SIZE) !=
        PROGRAM_SIZE) {
        snprintf(err, errlen, REFUSED "the main program is damaged");
        return false;
    }
    sha256(program, PROGRAM_SIZE, sum);
    if (memcmp(sum, Accepted, sizeof sum) != 0) {
        snprintf(err, errlen, REFUSED "the main program isn't the one the port is made for");
        return false;
    }

    /* The game unpacks the others as it needs them, when it's too late to refuse them. */
    int packs = 0;
    for (uint32_t at = PACKS_START; at < PACKS_END; at += SECTOR_SIZE) {
        if (be32(disk + at) != PACK_MAGIC)
            continue;
        packs++;
        if (disk_unpack(disk + at, PACKS_END - at, unpacked, sizeof unpacked) < 0) {
            snprintf(err, errlen, REFUSED "the pack at $%X is damaged", (unsigned)at);
            return false;
        }
    }
    if (packs != PACKS) {
        snprintf(err, errlen, REFUSED "it has %d packs and not %d", packs, PACKS);
        return false;
    }
    build_entry_image(program);
    return true;
}
