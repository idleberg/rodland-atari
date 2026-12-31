#ifndef HW_H
#define HW_H

/* The Atari's hardware as far as the game uses it: its registers, counted from $FF8000, and the
   addresses in memory where it finds its interrupts' handlers. */

#define IO_SCREEN_HIGH 0x201u
#define IO_SCREEN_MID 0x203u
#define IO_PALETTE 0x240u /* 16 words */
#define PSG_SELECT 0x800u
#define PSG_WRITE 0x802u
/* The interrupt controller. Each of the pairs has 16 interrupts, a bit for each. */
#define MFP_START 0x7A00u
#define MFP_IERA 0x7A07u /* on */
#define MFP_IERB 0x7A09u
#define MFP_IPRB 0x7A0Du /* waiting */
#define MFP_ISRA 0x7A0Fu /* being handled */
#define MFP_ISRB 0x7A11u
#define MFP_IMRA 0x7A13u /* let through */
#define MFP_IMRB 0x7A15u
#define MFP_TBCR 0x7A1Bu /* Timer B: 8 counts lines, and 0 stops it */
#define MFP_TBDR 0x7A21u
#define MFP_END 0x7A40u
#define ACIA_CTRL 0x7C00u /* the keyboard controller's */
#define ACIA_DATA 0x7C02u
#define ACIA_MIDI_CTRL 0x7C04u /* KeyboardInt reads these too */
#define ACIA_MIDI_DATA 0x7C06u
#define ACIA_END 0x7C08u

/* The bits of the two interrupts, in the A and the B registers above. */
#define TIMER_B 0x01u
#define KEYBOARD 0x40u

#define VEC_VBL 0x070u
#define VEC_KEYBOARD 0x118u
#define VEC_TIMER_B 0x120u

#endif
