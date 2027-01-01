/* C's way to the original on Musashi, for the hybrid: to DiskIo, and to a FreeMem that's left out.
   Never shipped. */
#include "game.h"
#include "hybrid.h"
#include "m68k.h"
#include "machine.h"
#include "scheduler.h"
#include "traps.h"

static void set(int r, uint32_t v) { m68k_set_reg((m68k_register_t)(M68K_REG_D0 + r), v); }

void FreeMemOnNext(uint32_t addr, uint32_t size)
{
    uint32_t sp = cpu_sp();
    if (LeftOut != 0x5ACC) {
        coroutine *next = &Coroutines[Current];
        uint32_t before = next->c_stack;
        leave_garbage();
        if (!before) /* this runs in C on the original's stack, and an interrupt can come in it */
            next->c_stack = sp;
        FreeMem(addr, size);
        next->c_stack = before;
        return;
    }
    set(A0, addr);
    set(D0, size);
    jump_original(0x5ACC, sp + 4);
    cpu_set_sp(sp);
}

bool DiskIo(uint16_t sector, uint16_t count, uint16_t flags, uint32_t at)
{
    set(D1, sector), set(D2, count), set(D3, flags);
    set(A0, at);
    call_original(DISK_IO);
    return cpu_reg(D0) != 0;
}
