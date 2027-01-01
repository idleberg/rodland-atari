#ifndef DISK_H
#define DISK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SECTOR_SIZE 512u

/* What's on the disk: 2 sides of 80 tracks of 10 sectors, all of side 0 first. */
#define DISK_SIZE (2 * 80 * 10 * SECTOR_SIZE)
extern uint8_t disk[DISK_SIZE];
#define HISCORE_SECTOR 0x31Fu /* the game's high scores, and all that it ever writes */

/* The packs are between these offsets, each from the start of a sector. The first is the main
   program. Before them there's only the disk's own loader. */
#define PACKS_START 0x1400u
#define PACKS_END 0x5AE2Fu

/* "RNC\1", unpacked size, packed size; all big-endian. Despite the magic this
   is not ProPack's Huffman method 1, and there are no CRCs. */
#define PACK_HEADER_SIZE 12
#define PACK_MAGIC 0x524E4301u

/* Reads a disk image, the bytes of a .stx file, into disk, and builds the entry image from it in
   ram. False if it isn't Rod-Land's or is damaged: the reason is in err, ram is as it was, and
   disk has what could be read. A sector that the port doesn't need may be missing or have an
   error, and is all zeros then. */
bool disk_load(const uint8_t *file, size_t size, char *err, size_t errlen);

enum {
    DISK_ERR_FORMAT = -1, /* no pack header, or sizes don't fit the buffers */
    DISK_ERR_DATA = -2    /* stream doesn't decode to exactly the stated size */
};

/* Unpacks the pack at `in`. Returns the unpacked size or a DISK_ERR_*. */
long disk_unpack(const uint8_t *in, size_t in_len, uint8_t *out, size_t out_cap);

#endif
