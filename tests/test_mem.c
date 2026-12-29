#undef NDEBUG /* the checks must run in every build type */
#include <assert.h>
#include <string.h>

#include "mem.h"

static void test_numbers_are_big_endian(void)
{
    wr32(0x1000, 0x12345678);
    assert(memcmp(&ram[0x1000], "\x12\x34\x56\x78", 4) == 0);
    assert(rd32(0x1000) == 0x12345678 && rd16(0x1002) == 0x5678 && rd8(0x1001) == 0x34);
    wr16(0x1001, 0xABCD);
    wr8(0x1003, 0xEF);
    assert(rd32(0x1000) == 0x12ABCDEF);
}

/* The CPU has 24 address lines, so an address's highest byte does nothing. */
static void test_the_highest_byte_of_an_address_is_ignored(void)
{
    wr8(0xFF001000, 0x5A);
    assert(ram[0x1000] == 0x5A && rd8(0x80001000) == 0x5A);
}

/* The game draws through a null pointer, which has to do nothing (bootstrap ticket 02). */
static void test_writes_past_the_end_are_dropped(void)
{
    static const uint32_t past[] = {RAM_SIZE, 0xFFFFF, 0x100000, 0x200000, 0xFF8240, 0xFFFFFC};
    static uint8_t before[RAM_SIZE];
    memset(ram, 0x11, sizeof ram);
    memcpy(before, ram, sizeof ram);
    for (size_t i = 0; i < sizeof past / sizeof past[0]; i++) {
        wr8(past[i], 0xFF);
        wr16(past[i], 0xFFFF);
        wr32(past[i], 0xFFFFFFFF);
        assert(rd32(past[i]) == 0);
    }
    assert(memcmp(ram, before, sizeof ram) == 0);
    wr32(RAM_SIZE - 2, 0x22334455); /* half of it is past the end */
    assert(ram[RAM_SIZE - 2] == 0x22 && ram[RAM_SIZE - 1] == 0x33 && ram[0] == 0x11);
}

int main(void)
{
    test_numbers_are_big_endian();
    test_the_highest_byte_of_an_address_is_ignored();
    test_writes_past_the_end_are_dropped();
    return 0;
}
