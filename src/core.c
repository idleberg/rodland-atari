/* The game's memory and its random numbers, from the Amiga port's src/core.c. The memory is a list
   of the free blocks, by address. */
#include "game.h"

#define MEM_NEXT 0x0
#define MEM_SIZE 0x4

#define HEAP 0x14426u /* the end of the program */

/* $5B70 */
void FreeListsInit(void)
{
    if (ORIGINAL(0x5B70))
        return;
    charge(0x5B70, 68);
    wr32(FreeList + MEM_NEXT, 0);
    wr32(FreeList + MEM_SIZE, 0);
}

/* $5B0C: takes the next block in, if it's right behind this one */
static void MemMerge(uint32_t block)
{
    charge(0x5B0C, 56);
    uint32_t next = block + rd32(block + MEM_SIZE);
    if (next != rd32(block + MEM_NEXT)) {
        charge(0x5B0A, 16);
        return;
    }
    charge(0x5B18, 76);
    wr32(block + MEM_NEXT, rd32(next + MEM_NEXT));
    wr32(block + MEM_SIZE, rd32(block + MEM_SIZE) + rd32(next + MEM_SIZE));
}

/* $5ACC */
void FreeMem(uint32_t block, uint32_t size)
{
    if (ORIGINAL(0x5ACC, A0, block, D0, size))
        return;
    charge(0x5ACC, 16);
    if (size) {
        charge(0x5AD0, -4 + 16);
        if (block) {
            uint32_t at = FreeList, next;
            charge(0x5AD4, -4 + 76);
            IntsOff();
            wr32(block + MEM_SIZE, (size + 7) & ~7u);
            for (;;) {
                charge(0x5AEC, 28);
                next = rd32(at + MEM_NEXT);
                if (!next)
                    break;
                charge(0x5AF2, -4 + 16);
                if (next >= block)
                    break;
                at = next;
            }
            charge(0x5AF6, 52);
            wr32(block + MEM_NEXT, next);
            wr32(at + MEM_NEXT, block);
            MemMerge(block);
            charge(0x5AFC, 24);
            MemMerge(at);
            IntsOn(0x5B00);
        }
    }
    charge(0x5B0A, 16);
}

/* $5B5A */
void MemAddRegion(uint32_t start, uint32_t size)
{
    if (ORIGINAL(0x5B5A, A0, start, D0, size))
        return;
    charge(0x5B5A, 60);
    uint32_t end = (start + size) & ~7u;
    start = (start + 7) & ~7u;
    FreeMem(start, end - start);
}

/* $5A88: from the first block that's large enough, or 0 */
static uint32_t AllocMem(uint32_t size)
{
    uint32_t at, block = FreeList, rest;
    charge(0x5A88, 56);
    IntsOff();
    size = (size + 7) & ~7u;
    do {
        charge(0x5A9A, 32);
        at = block;
        block = rd32(at + MEM_NEXT);
        if (!block)
            break;
        charge(0x5AA2, -4 + 28);
    } while (size > rd32(block + MEM_SIZE));
    if (block) {
        charge(0x5AA8, 56);
        wr32(at + MEM_NEXT, rd32(block + MEM_NEXT));
        rest = rd32(block + MEM_SIZE) - size;
        if (rest) {
            charge(0x5AB2, -4 + 44);
            FreeMem(block + size, rest);
            charge(0x5ABC, 12);
        }
    }
    IntsOn(0x5ABE);
    charge(0x5AC8, 20);
    return block;
}

/* $5A74: tries until there's enough, with a red border */
uint32_t AllocMemWait(uint32_t size)
{
    uint32_t block;
    if (ORIGINAL(0x5A74, D0, size))
        return cpu_reg(A0);
    charge(0x5A74, 12);
    for (;;) {
        charge(0x5A76, 20);
        block = AllocMem(size);
        charge(0x5A78, 12);
        if (block)
            break;
        charge(0x5A7A, -4 + 40);
        hw_wr16(IO_PALETTE, 0x0F00);
    }
    charge(0x5A84, 24);
    return block;
}

/* $5A56 */
uint32_t AllocMemClear(uint32_t size)
{
    if (ORIGINAL(0x5A56, D0, size))
        return cpu_reg(A0);
    charge(0x5A56, 32);
    uint32_t block = AllocMemWait(size), at = block;
    charge(0x5A5A, 32);
    charge(0x5A60, -4 + 36);
    for (uint16_t n = (uint16_t)((size + 7) >> 3);; n--, at += 8) {
        charge(0x5A6C, 12);
        if (!n)
            break;
        charge(0x5A68, 40);
        wr32(at, 0);
        wr32(at + 4, 0);
    }
    charge(0x5A70, 4 + 20);
    return block;
}

/* $5B24: the size of the largest free block. The original also adds up all of them and counts them,
   and nothing uses that. */
uint32_t MemLargest(void)
{
    if (ORIGINAL(0x5B24))
        return cpu_reg(D1);
    uint32_t largest = 0, block = FreeList;
    charge(0x5B24, 28);
    charge(0x5B2C, 44);
    IntsOff();
    do {
        charge(0x5B3A, 44);
        uint32_t size = rd32(block + MEM_SIZE);
        if (size > largest) {
            charge(0x5B46, 4);
            largest = size;
        }
        block = rd32(block + MEM_NEXT);
        charge(0x5B48, block ? 28 : 24);
    } while (block);
    IntsOn(0x5B4E);
    charge(0x5B58, 16);
    charge(0x5B2A, 16);
    return largest;
}

/* $59FA */
void MemInit(void)
{
    if (ORIGINAL(0x59FA))
        return;
    charge(0x59FA, 20);
    FreeListsInit();
    charge(0x59FE, 52);
    MemAddRegion(HEAP, RAM_SIZE - HEAP);
    charge(0x5A10, 16);
}

/* $5508: the next number. It's also the seed for the one after it. */
uint32_t RandomNext(void)
{
    if (ORIGINAL(0x5508))
        return cpu_reg(D0);
    charge(0x5508, 36);
    uint32_t seed = rd32(RandomSeed);
    bool out = seed >> 31;
    seed <<= 1;
    if (out || !seed) {
        charge(0x5510, -4 + 16);
        seed ^= 0x1D872B41;
    }
    charge(0x5516, 36);
    seed = seed << 16 | seed >> 16;
    wr32(RandomSeed, seed);
    return seed;
}
