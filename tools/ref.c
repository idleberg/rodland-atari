#include "ref.h"

#include <stdlib.h>
#include <string.h>

#include "miniz.h"

/* Deflates z's input into out; with MZ_FINISH, ends the stream too. */
static bool deflate_to(mz_stream *z, int flush, FILE *out)
{
    unsigned char buf[1 << 16];
    int st;
    do {
        z->next_out = buf, z->avail_out = sizeof buf;
        st = mz_deflate(z, flush);
        size_t n = sizeof buf - z->avail_out;
        if ((st != MZ_OK && st != MZ_STREAM_END && st != MZ_BUF_ERROR) ||
            fwrite(buf, 1, n, out) != n)
            return false;
    } while (z->avail_out == 0 || (flush == MZ_FINISH && st != MZ_STREAM_END));
    return true;
}

bool ref_pack(FILE *in, FILE *out, size_t size)
{
    mz_stream z;
    memset(&z, 0, sizeof z);
    uint8_t *prev = calloc(2, size), *cur = prev ? prev + size : NULL;
    bool ok = prev && mz_deflateInit(&z, MZ_DEFAULT_COMPRESSION) == MZ_OK;
    size_t n = 0;
    while (ok && (n = fread(cur, 1, size, in)) == size) {
        for (size_t i = 0; i < size; i++) {
            uint8_t c = cur[i];
            cur[i] ^= prev[i];
            prev[i] = c;
        }
        z.next_in = cur, z.avail_in = (unsigned)size;
        ok = deflate_to(&z, MZ_NO_FLUSH, out);
    }
    ok = ok && !n && !ferror(in) && deflate_to(&z, MZ_FINISH, out) && fflush(out) == 0;
    mz_deflateEnd(&z);
    free(prev);
    return ok;
}

struct ref_reader {
    FILE *f;
    mz_stream z;
    size_t size;
    uint8_t *frame, *delta;
    unsigned char in[1 << 16];
};

ref_reader *ref_open(const char *path, size_t size)
{
    ref_reader *r = calloc(1, sizeof *r);
    if (!r || !(r->f = fopen(path, "rb")) || !(r->frame = calloc(2, size)) ||
        mz_inflateInit(&r->z) != MZ_OK) {
        ref_close(r);
        return NULL;
    }
    r->size = size, r->delta = r->frame + size;
    return r;
}

const uint8_t *ref_next(ref_reader *r)
{
    r->z.next_out = r->delta, r->z.avail_out = (unsigned)r->size;
    while (r->z.avail_out) {
        if (!r->z.avail_in) {
            r->z.next_in = r->in;
            r->z.avail_in = (unsigned)fread(r->in, 1, sizeof r->in, r->f);
        }
        /* at the file's end, still drains what miniz holds; MZ_BUF_ERROR once
           it holds nothing */
        int st = mz_inflate(&r->z, MZ_NO_FLUSH);
        if (st != MZ_OK && (st != MZ_STREAM_END || r->z.avail_out))
            return NULL;
    }
    uint8_t *frame = r->frame;
    const uint8_t *delta = r->delta;
    for (size_t i = 0, size = r->size; i < size; i++) /* off r, or it isn't vectorised */
        frame[i] ^= delta[i];
    return frame;
}

void ref_close(ref_reader *r)
{
    if (!r)
        return;
    if (r->f)
        fclose(r->f);
    mz_inflateEnd(&r->z);
    free(r->frame);
    free(r);
}
