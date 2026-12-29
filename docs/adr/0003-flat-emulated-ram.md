# Game state lives in a flat emulated RAM array

Translated C reads and writes game state in one 512 KB byte array at the original addresses, through big-endian accessors and named addresses. It doesn't use hand-designed C structs: a struct that "mirrors" RAM drifts quietly, a flat array can't. A parity check becomes a `memcmp` over address ranges, and data tables are used in place in the main program. It's also what lets C from the Amiga port be copied over, since that port does the same.

512 KB is all the game uses. The end of its heap, `$80000`, is a number in its code, and it never looks at how much memory the machine has.

The hardware's registers aren't in the array. C reaches them through the hardware model (ADR 0004).

Real structs can come later, as a refactor, once parity holds (ADR 0001).
