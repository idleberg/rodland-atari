/* From the arcade port's src/timing.c, where the corrections were measured. Never shipped. */
#include "timing.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "m68k.h"

/* Musashi's per-opcode table, built by m68k_init; [0] is the 68000's. Its
   instruction handlers add the data-dependent cycles on top. */
extern unsigned char m68ki_cycles[][0x10000];

void timing_init(void)
{
    m68k_init(); /* builds the table once, so the corrections stay */
    m68k_set_cpu_type(M68K_CPU_TYPE_68000);
    unsigned char *c = m68ki_cycles[0];
    for (unsigned r = 0; r < 8; r++) {
        c[0xD0FC | r << 9] = c[0x90FC | r << 9] = 12; /* adda.w, suba.w #imm,An: Musashi 14 */
        c[0x0280 | r] = 16;                           /* andi.l #imm,Dn: Musashi 14 */
        /* a long from a register, to a register: Musashi 6, for want of the 2 more that
           a register source takes. cmp.l and cmpa.l are 6. */
        for (unsigned s = 0; s < 8; s++) {
            c[0xD080 | r << 9 | s] = c[0xD088 | r << 9 | s] = 8; /* add.l Dn or An,Dn */
            c[0x9080 | r << 9 | s] = c[0x9088 | r << 9 | s] = 8; /* sub.l */
            c[0xD1C0 | r << 9 | s] = c[0xD1C8 | r << 9 | s] = 8; /* adda.l Dn or An,An */
            c[0x91C0 | r << 9 | s] = c[0x91C8 | r << 9 | s] = 8; /* suba.l */
            c[0xC080 | r << 9 | s] = c[0x8080 | r << 9 | s] = 8; /* and.l, or.l Dn,Dn */
        }
    }
}

/* bchg, bclr or bset on a data register: Musashi always takes the maximum, a 68000 2 fewer for a
   bit number below 16. Not btst. */
static bool reg_bitop(unsigned op)
{
    return (op & 0xF038) == 0 && (op & 0xC0) && ((op & 0x0100) || (op & 0x0F00) == 0x0800);
}

int timing_step(void)
{
    unsigned pc = m68k_get_reg(NULL, M68K_REG_PC), op = m68k_read_memory_16(pc);
    int fix = 0;
    if (reg_bitop(op)) {
        unsigned bit = op & 0x0100
                           ? m68k_get_reg(NULL, (m68k_register_t)(M68K_REG_D0 + (op >> 9 & 7)))
                           : m68k_read_memory_16(pc + 2);
        fix = (bit & 31) < 16 ? -2 : 0;
    } else if ((op & 0xF1F8) == 0xC1C0) {
        /* muls Dn,Dn: 2 for each change of bit in the source, where Musashi leaves out
           the last one of a positive number */
        if ((int16_t)m68k_get_reg(NULL, (m68k_register_t)(M68K_REG_D0 + (op & 7))) > 0)
            fix = 2;
    }
    return (m68k_execute(1) + fix + 3) & ~3; /* below an instruction's cycles runs exactly one */
}
