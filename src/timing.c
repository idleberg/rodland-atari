/* From the arcade port's src/timing.c, where the corrections were measured. Never shipped. */
#include "timing.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "m68k.h"

bool TimingLeftOver;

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
        for (unsigned n = 0; n < 8; n++)              /* addq.w, subq.w #n,An: Musashi 4 */
            c[0x5048 | n << 9 | r] = c[0x5148 | n << 9 | r] = 8;
        /* lea (d8,An,Xn),An and lea (d8,PC,Xn),An: 2 more for a second gap. Musashi 12 */
        for (unsigned n = 0; n < 8; n++)
            c[0x41F0 | n << 9 | r] = 14;
        c[0x41FB | r << 9] = 14;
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

/* Whether an instruction that took this many cycles starts with 2 in which it needs no memory. */
static bool idles_first(unsigned op, int cycles)
{
    unsigned mode = op >> 3 & 7, reg = op & 7;
    if ((op & 0xF000) == 0x6000) /* bcc and bsr: only if it's taken */
        return cycles == 10 || cycles == 18;
    if ((op & 0xF0F8) == 0x50C8) /* dbcc: only if the condition is false */
        return cycles != 12;
    if ((op & 0xFF80) == 0x4E80) /* jsr, jmp: only if there's something to add up */
        return (cycles & 3) == 2;
    if ((op & 0xF100) == 0 || (op & 0xFB80) == 0x4880 ||
        (op >> 12 == 0xE && (op & 0xC0) != 0xC0)) /* an immediate, movem, a shift of a register */
        return false;
    if (op >> 12 < 4 && mode < 2 && (op >> 6 & 7) == 6) /* move from a register to (d8,An,Xn) */
        return true;
    /* from -(An), (d8,An,Xn) or (d8,PC,Xn) */
    return mode == 4 || mode == 6 || (mode == 7 && reg == 3);
}

/* The Atari gives the CPU the memory every 4 cycles. So an instruction whose cycles aren't a
   multiple of 4 leaves 2 over, and the next one waits for them, unless it starts with 2 idle ones:
   then the two of them fit together. */
static int round_up(unsigned op, int cycles, bool *left_over)
{
    bool first = idles_first(op, cycles);
    int rounded = (cycles - (*left_over && first ? 2 : 0) + 3) & ~3;
    *left_over = !first && (cycles & 3) == 2;
    return rounded;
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
    return round_up(op, m68k_execute(1) + fix,
                    &TimingLeftOver); /* below an instruction's cycles runs exactly one */
}

timing_insn timing_count(uint32_t pc, bool *left_over)
{
    char text[100];
    unsigned op = m68k_read_memory_16(pc);
    int cycles = m68ki_cycles[0][op], not_taken = 0;
    timing_insn in = {.len = m68k_disassemble(text, pc, M68K_CPU_TYPE_68000)};
    if ((op & 0xF000) == 0x6000) { /* bra, bsr, bcc */
        int disp = (int8_t)op;
        in.target = pc + 2 + (uint32_t)(disp ? disp : (int16_t)m68k_read_memory_16(pc + 2));
        in.ends = true;
        if ((op & 0x0F00) >= 0x0200)
            in.cond = true, not_taken = disp ? 8 : 12;
    } else if ((op & 0xF0F8) == 0x50C8) { /* dbcc: 10 looping, 14 run out, 12 cc true */
        in.target = pc + 2 + (uint32_t)(int16_t)m68k_read_memory_16(pc + 2);
        in.ends = in.cond = true;
        cycles -= 2, not_taken = 14;
        in.dynamic = (op & 0x0F00) != 0x0100; /* only dbf can't fall through on cc */
    } else if ((op & 0xFF80) == 0x4E80 || op == 0x4E75 || op == 0x4E73 || op == 0x4E77) {
        in.ends = true;                                          /* jsr, jmp, rts, rte, rtr */
    } else if ((op & 0xF000) == 0xE000 && (op & 0xC0) != 0xC0) { /* register shifts */
        if (op & 0x20)
            in.dynamic = true; /* count in a register */
        else
            cycles += 2 * (int)((op >> 9 & 7) ? (op >> 9 & 7) : 8);
    } else if ((op & 0xFB80) == 0x4880 && (op & 0x38)) { /* movem, not ext: per register */
        unsigned mask = m68k_read_memory_16(pc + 2), n = 0;
        for (; mask; mask &= mask - 1)
            n++;
        cycles += (int)n * (op & 0x40 ? 8 : 4);
    } else if ((op & 0xF0C0) == 0xC0C0 || (op & 0xF0F8) == 0x50C0) { /* mulu, muls, scc Dn */
        in.dynamic = true;
    } else if (reg_bitop(op)) {
        if (op & 0x0100)
            in.dynamic = true; /* bit number in a register */
        else if ((m68k_read_memory_16(pc + 2) & 31) < 16)
            cycles -= 2;
    }
    bool before = *left_over;
    in.cycles = round_up(op, cycles, left_over);
    if (in.cond)
        in.not_taken = round_up(op, not_taken, &before) - in.cycles;
    return in;
}

void timing_leaders(uint32_t start, uint32_t end, bool *leader)
{
    bool left_over = false;
    for (uint32_t a = start; a < end; a += 2)
        leader[(a - start) / 2] = a == start;
    for (uint32_t a = start; a < end;) {
        timing_insn in = timing_count(a, &left_over);
        a += in.len;
        if (in.ends && a < end)
            leader[(a - start) / 2] = true;
        if (in.target >= start && in.target < end)
            leader[(in.target - start) / 2] = true;
    }
}
