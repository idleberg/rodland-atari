#ifndef NET_H
#define NET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "disk.h"

/* Netplay (ADR 0011): two peers play one game in delay-based lockstep over UDP. The netplay host is
   player 1, and the joiner is player 2. Each of them sends its inputs for a frame a few frames
   ahead, which is the input delay, and plays the frame once it has both players'. Frames count from
   1, as the game's do. There's no SDL here: the caller has the clock. From the Amiga port.

   With RODLAND_NET_DROP=<percent> in the environment, that many of the packets that are sent get
   lost on purpose. */

#define NET_PORT 7777
#define NET_AUTO_DELAY (-1) /* for net_host: measure the connection, and pick it */
#define NET_MAX_DELAY 30    /* frames */
#define NET_FRAME_MS 20
#define NET_LEFT_MS 5000  /* a peer that has been silent for so long is gone */
#define NET_HASH_EVERY 50 /* frames. More than the peers can be apart, which is NET_MAX_DELAY */

/* What a player does in a frame: the byte for the joystick, and a key's code, or 0 */
typedef struct {
    uint8_t joystick, key;
} NetInput;

typedef struct Net Net;

/* Opens one end of a connection. NULL, with the reason in err, if that can't be done.

   The netplay host takes a joiner on that UDP port, over IPv4 and IPv6, and delay is in frames or
   NET_AUTO_DELAY. The joiner's address is a name, an IPv4 address or [an IPv6 address], each with
   :port after it or without, or an IPv6 address alone.

   Both have a hash of the packs on their disk image, and only play if it's the same. The joiner
   gets the netplay host's high scores, because both games have to start with the same memory. */
Net *net_host(uint16_t port, int delay, const uint8_t packs[32],
              const uint8_t hiscores[SECTOR_SIZE], char *err, size_t errlen);
Net *net_join(const char *address, const uint8_t packs[32], char *err, size_t errlen);

/* Cuts an address like that, in place, where its name ends, and gives both, or NULL for the port if
   it has none. False if there's no sense in it. */
#define NET_ADDRESS_SIZE 256 /* with its 0. net_join cuts a longer one */
bool net_split(char *address, char **name, char **port);

/* Whether that's a port, and what to say if it isn't */
#define NET_BAD_PORT "the port has to be from 1 to 65535"
bool net_is_port(const char *s);

/* Ends the game for the other peer too, at once. It's told why, or that this player has left if
   that's NULL. Frees n. */
void net_close(Net *n, const char *why);

/* Takes what has come, and sends what's due. To be called all the time, with a clock in
   milliseconds that never goes back. */
void net_pump(Net *n, uint64_t ms);

/* Whether the two have found each other, and can play. The netplay host waits as long as it takes,
   and turns away whoever can't play with it. */
bool net_connected(const Net *n);

/* Why it's over, or NULL while it isn't: the other one can't be reached, has turned this one away
   or has left, or the two games have parted. */
const char *net_over(const Net *n);

bool net_is_host(const Net *n);

/* Once they're connected: the input delay in frames, and the high scores to play with */
int net_delay(const Net *n);
const uint8_t *net_hiscores(const Net *n);
/* The median and the 95th percentile of the round trips, in milliseconds. False if they weren't
   measured, which the joiner never does. */
bool net_ping(const Net *n, uint32_t *median, uint32_t *p95);

/* In a frame, this player's input, which is played after the input delay. Once for each frame. */
void net_send(Net *n, uint32_t frame, NetInput in);
/* What both play in a frame, player 1's first. False as long as the other one's isn't there. */
bool net_inputs(const Net *n, uint32_t frame, NetInput out[2]);
/* The game's memory at the start of a frame, every NET_HASH_EVERY frames. If the other peer's is
   another one then, it's over for both. */
void net_hash(Net *n, uint32_t frame, const uint8_t *memory, size_t size);

/* The input delay for n round trips, which get sorted: half the 95th percentile, and a frame more,
   but at least 2. */
int net_pick_delay(uint32_t *ms, int n, uint32_t *median, uint32_t *p95);

/* Whether this machine has a network interface with that name, and it's on. Never on Windows. */
bool net_interface_up(const char *name);

#endif
