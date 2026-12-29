#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "disk.h"
#include "mem.h"
#include "sha256.h"

/* --- Made-up packs --- */

/* A pack's data in the order it's read, which is from its end to its start. */
static uint8_t Stream[0x20000];
static size_t stream_len, bits_at;
static int bits_free;

static void stream_start(void)
{
    Stream[0] = 0x80; /* no bits yet */
    stream_len = 1;
    bits_free = 0;
}

static void put_bits(unsigned v, int n)
{
    while (n--) {
        if (!bits_free) {
            bits_at = stream_len++;
            Stream[bits_at] = 0;
            bits_free = 8;
        }
        Stream[bits_at] |= (uint8_t)((v >> n & 1) << --bits_free);
    }
}

/* n literal bytes: none, 2 to 4, or 15 to 1037. A stream has these and copies in turn, and it
   starts and ends with literals. */
static void put_literals(const void *data, unsigned n)
{
    if (n == 0)
        put_bits(0, 1);
    else if (n < 5)
        put_bits(0xC | (n - 2), 4);
    else
        put_bits(0x1FF << 10 | (n - 15), 19);
    while (n--)
        Stream[stream_len++] = ((const uint8_t *)data)[n];
}

/* 10 to 1033 times the byte that was last written. */
static void put_run(unsigned n)
{
    put_bits(0xF << 10 | (n - 10), 14);
    put_bits(0x40, 7);
}

/* The pack that the stream makes. Returns its size. */
static size_t make_pack(uint8_t *out, uint32_t unpacked)
{
    uint8_t header[12] = {'R', 'N', 'C', 1};
    for (int i = 0; i < 4; i++) {
        header[4 + i] = (uint8_t)(unpacked >> (24 - 8 * i));
        header[8 + i] = (uint8_t)((uint32_t)stream_len >> (24 - 8 * i));
    }
    memcpy(out, header, 12);
    for (size_t i = 0; i < stream_len; i++)
        out[12 + i] = Stream[stream_len - 1 - i];
    return 12 + stream_len;
}

/* Unpacks from and to memory that ends right where it should, so that a step past it is caught. */
static long unpack(const uint8_t *pack, size_t size, char *out, size_t out_cap)
{
    uint8_t *in = malloc(size ? size : 1), *to = malloc(out_cap ? out_cap : 1);
    assert(in && to);
    memcpy(in, pack, size);
    long n = disk_unpack(in, size, to, out_cap);
    assert(n <= (long)out_cap);
    if (n > 0)
        memcpy(out, to, (size_t)n);
    free(in);
    free(to);
    return n;
}

/* "abc" copied to right before itself, and then both of them. */
static size_t make_abc(uint8_t *pack, uint32_t unpacked)
{
    stream_start();
    put_literals("abc!", 4);
    put_bits(0x2, 2);  /* 3 bytes, */
    put_bits(0x41, 7); /* from 1 past the end of the copy */
    put_literals("", 0);
    put_bits(0xE << 2, 6); /* 6 bytes, the same way */
    put_bits(0x41, 7);
    put_literals("", 0);
    return make_pack(pack, unpacked);
}

static void test_unpacks(void)
{
    uint8_t pack[256];
    char out[256];
    size_t n = make_abc(pack, 13);
    assert(unpack(pack, n, out, 13) == 13 && memcmp(out, "abcabcabcabc!", 13) == 0);
    assert(unpack(pack, n, out, sizeof out) == 13);

    stream_start();
    put_literals("-- a longer one", 15);
    put_run(20);
    put_literals("no", 2);
    n = make_pack(pack, 37);
    assert(unpack(pack, n, out, 37) == 37);
    assert(memcmp(out,
                  "no"
                  "--------------------"
                  "-- a longer one",
                  37) == 0);
}

static void test_refuses_packs_that_lie(void)
{
    uint8_t pack[256];
    char out[256];
    size_t n = make_abc(pack, 13);
    assert(unpack(pack, n, out, 12) == DISK_ERR_FORMAT);     /* more than there's room for */
    assert(unpack(pack, n - 1, out, 13) == DISK_ERR_FORMAT); /* longer than the file */
    assert(unpack(pack, 11, out, 13) == DISK_ERR_FORMAT);
    for (uint32_t size = 0; size < 64; size++) /* another size than its data has */
        if (size != 13) {
            make_abc(pack, size);
            assert(unpack(pack, n, out, sizeof out) == DISK_ERR_DATA);
        }
    make_abc(pack, 0xFFFFFFFF);
    assert(unpack(pack, n, out, sizeof out) == DISK_ERR_FORMAT);

    stream_start(); /* a copy from past the end */
    put_literals("abc!", 4);
    put_bits(0x2, 2);
    put_bits(0x5F, 7);
    put_literals("", 0);
    n = make_pack(pack, 7);
    assert(unpack(pack, n, out, sizeof out) == DISK_ERR_DATA);

    /* Any one byte changed, with the data cut short or not. What it unpacks to may be right by
       chance, but it has to stay in its memory. */
    n = make_abc(pack, 13);
    for (size_t i = 0; i < n; i++)
        for (int v = 0; v < 256; v++) {
            uint8_t was = pack[i];
            pack[i] = (uint8_t)v;
            for (size_t cut = 0; cut <= n; cut++)
                unpack(pack, cut, out, sizeof out);
            pack[i] = was;
        }
}

/* --- Made-up disk images: well-formed, but with none of the game's data --- */

#define RECORDS 164
#define MAIN_PACK 0x1400 /* the main program's, on the disk */
#define MAIN_SIZE 78888

static char Err[256];
static uint8_t made_disk[DISK_SIZE];        /* what's on a made-up one */
static uint8_t Stx[0x200000];               /* the file */
static size_t stx_size, record_at[RECORDS]; /* two for each track, side 0 first */

static uint32_t random_next(void)
{
    static uint32_t x = 1;
    x ^= x << 13;
    x ^= x >> 17;
    return x ^= x << 5;
}

/* Little-endian, as all numbers in a .stx are. */
static uint8_t *put_le(uint8_t *p, size_t v, int n)
{
    for (; n--; v >>= 8)
        *p++ = (uint8_t)v;
    return p;
}

/* Noise, with one pack: the main program's, of the right size. Most of it is literals, so that
   it's on many sectors. */
static void make_disk(void)
{
    static uint8_t noise[1037];
    for (size_t i = 0; i < sizeof made_disk; i++)
        made_disk[i] = (uint8_t)random_next();
    stream_start();
    for (unsigned left = MAIN_SIZE, n; left; left -= n + 10) {
        n = left > sizeof noise + 10 ? sizeof noise : left - 10;
        for (size_t i = 0; i < n; i++)
            noise[i] = (uint8_t)random_next();
        put_literals(noise, n);
        put_run(10);
    }
    put_literals("", 0);
    assert(make_pack(made_disk + MAIN_PACK, MAIN_SIZE) > 70000);
}

static void find_records(void)
{
    size_t at = 16;
    for (unsigned t = 0; t < RECORDS; t++) {
        record_at[t] = at;
        assert(at + 16 <= stx_size && Stx[at + 14] == (t / 2 | t % 2 << 7));
        at += Stx[at] | Stx[at + 1] << 8 | Stx[at + 2] << 16;
    }
    assert(at == stx_size);
}

/* The .stx of it. A track's sectors are in any order, some tracks have a fuzzy mask, some have
   something else before the sectors' data, and the last 4 have no sectors. Sector 6 of the first
   track has an error, and the port doesn't need it. */
static void make_file(void)
{
    memset(Stx, 0, sizeof Stx);
    memcpy(Stx, "RSY\0\3\0\1\0\0\0\xA4\2", 12);
    uint8_t *p = Stx + 16;
    for (unsigned t = 0; t < RECORDS; t++) {
        unsigned track = t / 2, side = t % 2, sectors = track < 80 ? 10 : 0;
        unsigned fuzzy = sectors ? t % 3 * 100 : 0, gap = sectors ? t % 4 * 1000 : 0;
        p = put_le(p, 16 + 16 * sectors + fuzzy + gap + 512 * sectors, 4);
        p = put_le(p, fuzzy, 4);
        p = put_le(p, sectors, 2);
        p = put_le(p, 0x61, 2);
        p = put_le(p, 6250, 2);
        p = put_le(p, track | side << 7, 2);
        uint8_t *data = p + 16 * sectors + fuzzy + gap;
        memset(p + 16 * sectors, 0xF5, fuzzy + gap);
        for (unsigned i = 0; i < sectors; i++) {
            unsigned sector = (7 * i + t) % 10; /* from 0 here */
            p = put_le(p, gap + 512 * i, 4);
            p = put_le(p, 0, 4);
            p = put_le(p, track | side << 8 | (sector + 1) << 16 | 2 << 24, 4);
            p = put_le(p, 0, 2);
            p = put_le(p, t == 0 && sector == 5 ? 0x08 : 0, 2);
            memcpy(data + 512 * i, made_disk + ((track + 80 * side) * 10 + sector) * 512, 512);
        }
        p = data + 512 * sectors;
    }
    stx_size = (size_t)(p - Stx);
    find_records();
}

/* The descriptor of a sector in Stx, and its data. */
static uint8_t *descriptor(unsigned track, unsigned side, unsigned sector)
{
    uint8_t *d = Stx + record_at[2 * track + side] + 16;
    while (d[10] != sector)
        d += 16;
    return d;
}

static uint8_t *data_of(uint32_t offset)
{
    unsigned n = offset / 512, track = n / 10 % 80, side = n / 800;
    uint8_t *r = Stx + record_at[2 * track + side], *d = descriptor(track, side, n % 10 + 1);
    return r + 16 + 160 + (r[4] | r[5] << 8) + (d[0] | d[1] << 8) + offset % 512;
}

/* Loads the first `size` bytes, from memory that ends right there, so that a read past them is
   caught. */
static bool load(const uint8_t *file, size_t size)
{
    uint8_t *copy = malloc(size ? size : 1);
    assert(copy);
    memcpy(copy, file, size);
    Err[0] = 0;
    bool ok = disk_load(copy, size, Err, sizeof Err);
    free(copy);
    return ok;
}

static bool refused(const char *why) { return !load(Stx, stx_size) && strstr(Err, why); }

/* What it says of a disk image that's well-formed and has another main program. It has read all
   of it by then. */
#define OTHER_PROGRAM "the main program isn't the one the port is made for"

static void test_refuses_what_is_not_a_disk_image(void)
{
    static const char text[] = "Dear diary, this isn't a disk image at all.";
    assert(!load((const uint8_t *)"", 0) && strstr(Err, "not a .stx disk image"));
    assert(!load((const uint8_t *)text, sizeof text) && strstr(Err, "not a .stx disk image"));
    make_file();
    Stx[4] = 4; /* another version of the format */
    assert(refused("not a .stx disk image"));
    make_file();
    Stx[10] = 0; /* no track records */
    assert(refused("track 1, side 0, sector 1 is missing"));
}

static void test_refuses_another_disk_and_leaves_ram_alone(void)
{
    static uint8_t want[DISK_SIZE];
    memset(ram, 0xEE, sizeof ram);
    make_file();
    assert(refused(OTHER_PROGRAM));
    for (size_t i = 0; i < sizeof ram; i++)
        assert(ram[i] == 0xEE);
    memcpy(want, made_disk, sizeof want);
    memset(want + 5 * 512, 0, 512); /* the sector with the error */
    assert(memcmp(disk, want, sizeof want) == 0);
}

static void test_refuses_a_disk_image_cut_off_anywhere(void)
{
    make_file();
    for (size_t size = 0; size < stx_size; size += size < 1000 ? 1 : 997)
        assert(!load(Stx, size) && strstr(Err, size < 16 ? "not a .stx" : "is cut short"));
    assert(!load(Stx, stx_size - 1) && strstr(Err, "track record 164 is cut short"));
}

static void test_refuses_an_error_only_in_a_sector_the_port_needs(void)
{
    static const struct {
        int at, value; /* a byte of the descriptor */
    } errors[] = {
        {14, 0x08},             /* a checksum error */
        {14, 0x10},             /* not found */
        {8, 9},     {10, 0},    /* another track's, and no sector of a track */
        {10, 11},   {10, 0xFF}, /* the same */
        {11, 1},    {11, 0xFF}, /* another size */
        {3, 0x7F},  {3, 0xFF},  /* its data is after the end of the file, */
        {2, 1},                 /* and after the end of the record */
    };
    for (size_t i = 0; i < sizeof errors / sizeof errors[0]; i++) {
        make_file();
        descriptor(3, 0, 4)[errors[i].at] = (uint8_t)errors[i].value;
        assert(refused("track 3, side 0, sector 4 is missing"));
        make_file();
        descriptor(3, 1, 4)[errors[i].at] = (uint8_t)errors[i].value;
        assert(refused(OTHER_PROGRAM));
    }
    make_file(); /* the last byte of a sector's data has to be in the record too */
    uint8_t *d = descriptor(3, 0, 4);
    put_le(d, 5120 + 6 % 4 * 1000 - 512, 4);
    assert(refused("the main program"));
    put_le(d, 5120 + 6 % 4 * 1000 - 511, 4);
    assert(refused("track 3, side 0, sector 4 is missing"));
}

static void test_refuses_track_records_that_lie(void)
{
    static const struct {
        int at, n; /* a number of the record */
        uint32_t value;
    } lies[] = {
        /* its size */
        {0, 4, 0},
        {0, 4, 15},
        {0, 4, 16},
        {0, 4, 0x7FFFFFFF},
        {0, 4, 0xFFFFFFFF},
        /* its fuzzy mask's */
        {4, 4, 0x10000},
        {4, 4, 0xFFFFFFFF},
        /* the number of sectors */
        {8, 2, 0xFFFF},
    };
    for (size_t i = 0; i < sizeof lies / sizeof lies[0]; i++) {
        make_file();
        put_le(Stx + record_at[6] + lies[i].at, lies[i].value, lies[i].n);
        assert(refused("track record 7 is cut short"));
    }
    make_file();
    Stx[record_at[6] + 10] = 0; /* no descriptors */
    assert(refused("track 3, side 0, sector 1 is missing"));
    make_file();
    Stx[record_at[6] + 14] = 0x7F; /* no such track */
    assert(refused("track 3, side 0, sector 1 is missing"));
    make_file();
    Stx[10] = 0xFF; /* more records than there are */
    assert(refused("track record 165 is cut short"));
}

/* Any byte that isn't a sector's data, in a few records. */
static void test_survives_any_byte_changed(void)
{
    static const uint8_t flips[] = {0x01, 0x80, 0xFF};
    static const unsigned records[] = {0, 2, 3, RECORDS - 1};
    make_file();
    for (size_t i = 0; i < sizeof records / sizeof records[0]; i++)
        for (size_t at = 0; at < 16 + 160 && record_at[records[i]] + at < stx_size; at++)
            for (size_t j = 0; j < sizeof flips; j++) {
                Stx[record_at[records[i]] + at] ^= flips[j];
                assert(!load(Stx, stx_size) && Err[0]);
                Stx[record_at[records[i]] + at] ^= flips[j];
            }
}

static void test_refuses_a_main_program_whose_sizes_lie(void)
{
    static const struct {
        uint32_t at; /* in the pack */
        uint8_t value;
    } lies[] = {
        {0, 'X'},             /* no pack */
        {4, 0x7F}, {4, 0xFF}, /* a much longer program */
        {7, 0x29}, {7, 0x27}, /* a byte more, and a byte less */
        {8, 0x7F}, {8, 0xFF}, /* a much longer pack */
        {9, 0},               /* a shorter one */
    };
    for (size_t i = 0; i < sizeof lies / sizeof lies[0]; i++) {
        make_file();
        *data_of(MAIN_PACK + lies[i].at) = lies[i].value;
        assert(refused("the main program is damaged"));
    }
}

/* --- With the player's disk image, in Stx. The numbers are bootstrap ticket 02's. --- */

static void read_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    assert(f);
    stx_size = fread(Stx, 1, sizeof Stx, f);
    assert(stx_size < sizeof Stx);
    fclose(f);
    find_records();
}

static bool has_sha256(const uint8_t *data, size_t size, const char *want)
{
    uint8_t sum[32];
    char hex[65];
    sha256(data, size, sum);
    for (int i = 0; i < 32; i++)
        snprintf(hex + 2 * i, 3, "%02x", sum[i]);
    return strcmp(hex, want) == 0;
}

static void test_reads_every_pack(void)
{
    static uint8_t out[RAM_SIZE];
    int packs = 0;
    uint32_t end = 0;
    assert(load(Stx, stx_size));
    for (uint32_t at = 0; at < DISK_SIZE; at += 512) {
        long n = disk_unpack(disk + at, DISK_SIZE - at, out, sizeof out);
        if (n == DISK_ERR_FORMAT)
            continue;
        assert(n > 0 && at >= end);
        if (packs++ == 0)
            assert(at == MAIN_PACK && n == MAIN_SIZE);
        if (at == 0x45C00)
            assert(n == 40992);
        const uint8_t *packed = disk + at + 8;
        end = at + 12 +
              ((uint32_t)packed[0] << 24 | (uint32_t)packed[1] << 16 | (uint32_t)packed[2] << 8 |
               packed[3]);
    }
    assert(packs == 46 && end == 0x5AE2F);
}

static void test_builds_the_entry_image(void)
{
    static uint8_t program[MAIN_SIZE], before[RAM_SIZE];
    size_t left = 0;
    memset(ram, 0xEE, sizeof ram); /* what an earlier load may have left */
    assert(load(Stx, stx_size));

    /* a write through a null pointer goes nowhere: a second screen and more */
    memcpy(before, ram, sizeof ram);
    for (uint32_t i = 0; i < 0x20000; i++)
        wr8(rd32(0) + i, 0xFF);
    assert(memcmp(ram, before, sizeof ram) == 0);

    assert(ram[0x136E4] == 0xFF);
    assert(disk_unpack(disk + MAIN_PACK, DISK_SIZE - MAIN_PACK, program, MAIN_SIZE) == MAIN_SIZE);
    assert(has_sha256(program, MAIN_SIZE,
                      "82635b389fe0ac7a26cd58ef53b3bfe63298b20b0eb4b4c07cffd6ec60665c88"));
    program[0x136E4 - 0x1000] = 0xFF;
    assert(memcmp(&ram[0x1000], program, MAIN_SIZE) == 0);

    for (uint32_t a = 0; a < 0x400; a += 4)
        if ((a >= 0x28 && a < 0x80) || (a >= 0x100 && a < 0x200))
            assert(rd32(a) == (a == 0x118 ? 0xC45A : 0xC898));
        else if (a >= 8)
            assert(rd32(a) == 0);
    for (size_t i = 0x400; i < sizeof ram; i++)
        left += ram[i] != 0 && (i < 0x1000 || i > 0x14427);
    assert(left == 0);
}

static void test_refuses_it_cut_off(void)
{
    for (size_t cut = 16; cut < stx_size; cut += 1999)
        assert(!load(Stx, cut) && strstr(Err, "is cut short"));
}

static void test_says_what_a_changed_byte_damaged(void)
{
    static uint8_t entry[RAM_SIZE];
    int unnoticed = 0;
    assert(load(Stx, stx_size));
    memcpy(entry, ram, sizeof entry);
    for (uint32_t i = 0; i < 512; i++) {
        uint8_t *p = data_of(MAIN_PACK + i);
        *p ^= 0x01;
        if (!load(Stx, stx_size)) {
            assert(strstr(Err, "the main program is"));
        } else { /* it copies the same bytes from somewhere else, so the program is whole */
            assert(memcmp(ram, entry, sizeof entry) == 0);
            unnoticed++;
        }
        *p ^= 0x01;
    }
    assert(unnoticed < 10);

    uint8_t *picture = data_of(0x45C00);
    picture[0] ^= 0x01; /* it isn't a pack now */
    assert(refused("45 packs and not 46"));
    picture[0] ^= 0x01;
    picture[7] ^= 0x01; /* and now it has another size than its data */
    assert(refused("the pack at $45C00 is damaged"));
    picture[7] ^= 0x01;
    assert(load(Stx, stx_size)); /* it's whole again */
}

int main(int argc, char **argv)
{
    (void)argv;
    if (argc < 2) {
        test_unpacks();
        test_refuses_packs_that_lie();
        make_disk();
        test_refuses_what_is_not_a_disk_image();
        test_refuses_another_disk_and_leaves_ram_alone();
        test_refuses_a_disk_image_cut_off_anywhere();
        test_refuses_an_error_only_in_a_sector_the_port_needs();
        test_refuses_track_records_that_lie();
        test_survives_any_byte_changed();
        test_refuses_a_main_program_whose_sizes_lie();
        return 0;
    }
    /* "data": the tests that need the player's disk image */
    const char *path = getenv("RODLAND_DISK");
    if (!path || !*path)
        return 77;
    read_file(path);
    test_reads_every_pack();
    test_builds_the_entry_image();
    test_refuses_it_cut_off();
    test_says_what_a_changed_byte_damaged();
    return 0;
}
