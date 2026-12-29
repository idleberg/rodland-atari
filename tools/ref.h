/* A packed reference stream, as `mise run capture` writes ram.bin (what a
   frame has is in tools/capture.c): every frame XORed with the one before it, frame 1 with
   zeros, deflated as one zlib stream. Never shipped. */
#ifndef REF_H
#define REF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Packs frames of size bytes from in into out until in ends. False on a read
   or write error, or when in ends inside a frame. */
bool ref_pack(FILE *in, FILE *out, size_t size);

typedef struct ref_reader ref_reader;

/* NULL if path can't be read. */
ref_reader *ref_open(const char *path, size_t size);
/* The next frame, valid until the next call; NULL once the stream ends or is
   damaged. */
const uint8_t *ref_next(ref_reader *r);
void ref_close(ref_reader *r);

#endif
