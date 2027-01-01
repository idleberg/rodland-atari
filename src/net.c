/* Netplay over UDP. Each message is one packet, with its numbers big-endian:

     HELLO   1, u32 magic, u8 version, u8 packs[32]        the joiner, every 100 ms until it's READY
     READY   2, u32 magic, u8 version, u8 delay,           the netplay host, to each HELLO, and once
             u8 hiscores[512]                              it has measured
     INPUTS  3, u32 next, u32 first, u32 hash_frame,       both, whenever there's a new input, or
             u32 hash, u8 n, n times u8 joystick, u8 key   after 20 ms
     REJECT  4, u32 magic, char why[]                      the netplay host, to a HELLO from
                                                           somebody who can't play with it
     BYE     5, char why[]                                 a few at once, when one of them ends it
     PING    6, u32 ms                                     the netplay host, every 20 ms for
                                                           2 seconds from the first HELLO on
     PONG    7, u32 ms                                     the joiner, at once, with the PING's ms

   Every version has to keep REJECT as it is, so that the others can read it.

   In INPUTS, next is the frame whose input the sender needs next: it has all before that. Its own
   are for the frames from first on, which are all that the other one may not have. So a packet that
   was lost is made good by the next one. Only the input for the next frame is taken, and the
   others are dropped, so next goes up one by one. The hash is of the sender's memory at the start
   of hash_frame, the last one that it took, or 0 before the first.

   ponytail: nothing keeps the two clocks in step. The machine with the faster one waits a moment
   now and then. The faster one could slow down a bit if that's ever felt.
   ponytail: nothing gets through a NAT by itself. Over IPv4, the port has to be forwarded, or a VPN
   helps.
   ponytail: the delay stays as it is for the whole game. If a connection gets worse during it, the
   netplay host could send a new one that's for a frame to come. */
#include "net.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Sock;
#define close_socket closesocket
#define last_error() WSAGetLastError()
#define IN_USE WSAEADDRINUSE
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int Sock;
#define INVALID_SOCKET (-1)
#define close_socket close
#define last_error() errno
#define IN_USE EADDRINUSE
#endif

#define MAGIC 0x524F4453u /* "RODS" */
/* "RODL", the Amiga port's. Its HELLO and REJECT are like these. */
#define AMIGA_MAGIC 0x524F444Cu
/* Goes up with any change to the messages, or to what the game does with the same inputs */
#define VERSION 1

enum { HELLO = 1, READY, INPUTS, REJECT, BYE, PING, PONG };
#define HELLO_SIZE 38
#define READY_SIZE (7 + SECTOR_SIZE)
#define PING_SIZE 5
#define INPUTS_HEAD 18
#define MAX_INPUTS 64 /* in a packet. More than there ever are, with NET_MAX_DELAY */

#define HELLO_MS 100
#define RESEND_MS NET_FRAME_MS
#define MEASURE_MS 2000
#define MAX_PINGS 128 /* more than go out in that time */
#define BYES 3        /* one of them gets through */
#define RING 128      /* frames: more than are ever on their way */
#define WHY_SIZE 160

typedef struct {
    uint32_t frame, hash; /* 0: none yet */
} frame_hash;

struct Net {
    Sock s;
    bool netplay_host; /* or the joiner */
    uint8_t packs[32], hiscores[SECTOR_SIZE];
    int drop; /* the percentage that gets lost on purpose */

    struct sockaddr_storage peer, source; /* where its packets go to, and come from */
    socklen_t peer_size;
    bool has_peer;     /* the joiner always does */
    uint64_t heard_at; /* when something last came from it. The joiner's starts with its HELLO */
    bool said_hello;
    uint64_t hello_at;
    uint64_t measure_from, ping_at;
    uint32_t round_trips[MAX_PINGS];
    int pings, pongs;
    bool measured;
    uint32_t median, p95;

    bool connected;
    int delay;
    NetInput mine[RING], theirs[RING]; /* by frame */
    uint32_t mine_next, theirs_next;   /* the first frames without one */
    uint32_t peer_next;                /* the first of mine that the peer may not have */
    bool unsent;                       /* there's one that hasn't been sent at all */
    uint64_t sent_at;
    /* The last two of each, because a peer can be ahead */
    frame_hash my_hashes[2], their_hashes[2];

    char why[WHY_SIZE]; /* it's over, or empty */
};

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* --- Sockets --- */

/* Winsock has to be started, and ends with the program. */
static void start_sockets(void)
{
#ifdef _WIN32
    static WSADATA data;
    if (!data.wVersion)
        WSAStartup(MAKEWORD(2, 2), &data);
#endif
}

/* Calls don't wait, and one over IPv6 takes IPv4 too. Windows and some Linux systems don't do that
   by themselves. */
static bool set_up(Sock s, int family)
{
    int off = 0;
#ifdef _WIN32
    u_long on = 1;
    bool ok = ioctlsocket(s, FIONBIO, &on) == 0;
#else
    bool ok = fcntl(s, F_SETFL, fcntl(s, F_GETFL) | O_NONBLOCK) == 0;
#endif
    return ok && (family != AF_INET6 ||
                  setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&off, sizeof off) == 0);
}

/* Asks Wi-Fi to send it before everything else, as it does with calls. If that fails, it's sent
   like the rest. Windows takes no notice of it without an interface of its own for that. */
static void hurry(Sock s, int family)
{
#if defined(__APPLE__)
    int voice = NET_SERVICE_TYPE_VO;
    setsockopt(s, SOL_SOCKET, SO_NET_SERVICE_TYPE, &voice, sizeof voice);
    (void)family;
#elif !defined(_WIN32)
    int voice = 46 << 2; /* DSCP EF */
    setsockopt(s, IPPROTO_IP, IP_TOS, &voice, sizeof voice);
#ifdef IPV6_TCLASS
    if (family == AF_INET6)
        setsockopt(s, IPPROTO_IPV6, IPV6_TCLASS, &voice, sizeof voice);
#endif
#else
    (void)s, (void)family;
#endif
}

/* A socket for UDP on port, or on any if that's 0. INVALID_SOCKET, with the reason in last_error,
   if there can't be one. */
static Sock open_socket(int family, uint16_t port)
{
    struct sockaddr_storage any = {0};
    socklen_t size = family == AF_INET6 ? sizeof(struct sockaddr_in6) : sizeof(struct sockaddr_in);
    any.ss_family = (uint8_t)family;
    if (family == AF_INET6)
        ((struct sockaddr_in6 *)&any)->sin6_port = htons(port);
    else
        ((struct sockaddr_in *)&any)->sin_port = htons(port);
    Sock s = socket(family, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET)
        return s;
    if (!set_up(s, family) || bind(s, (struct sockaddr *)&any, size) != 0) {
        int error = last_error();
        close_socket(s);
#ifdef _WIN32
        WSASetLastError(error);
#else
        errno = error;
#endif
        return INVALID_SOCKET;
    }
    hurry(s, family);
    return s;
}

/* Takes s over. NULL, with the reason in err, if that's INVALID_SOCKET. */
static Net *new_net(Sock s, uint16_t port, const uint8_t packs[32], char *err, size_t errlen)
{
    Net *n = s == INVALID_SOCKET ? NULL : calloc(1, sizeof *n);
    if (!n) {
        if (s != INVALID_SOCKET)
            close_socket(s);
        else if (last_error() == IN_USE)
            snprintf(err, errlen, "UDP port %u is taken by another program", port);
        else
#ifdef _WIN32
            snprintf(err, errlen, "can't use UDP port %u: Winsock error %d", port, last_error());
#else
            snprintf(err, errlen, "can't use UDP port %u: %s", port, strerror(errno));
#endif
        return NULL;
    }
    const char *drop = getenv("RODLAND_NET_DROP");
    n->s = s;
    memcpy(n->packs, packs, sizeof n->packs);
    n->drop = drop ? atoi(drop) : 0;
    if (n->drop > 0) /* others for each peer */
        srand((unsigned)time(NULL) ^ (unsigned)(uintptr_t)n);
    return n;
}

Net *net_host(uint16_t port, int delay, const uint8_t packs[32],
              const uint8_t hiscores[SECTOR_SIZE], char *err, size_t errlen)
{
    start_sockets();
    /* IPv4 alone first, just to see. macOS has a port for IPv6 and IPv4 though another program has
       it for IPv4, and then nobody gets through with that. */
    Sock s = open_socket(AF_INET, port);
    if (s != INVALID_SOCKET) {
        close_socket(s);
        s = open_socket(AF_INET6, port);
        if (s == INVALID_SOCKET && last_error() != IN_USE) /* there's no IPv6 here */
            s = open_socket(AF_INET, port);
    }
    Net *n = new_net(s, port, packs, err, errlen);
    if (n) {
        n->netplay_host = true;
        n->delay = delay;
        memcpy(n->hiscores, hiscores, sizeof n->hiscores);
    }
    return n;
}

/* The first address that the system has for a name, or the one that it stands for. */
static bool look_up(const char *name, const char *port, struct sockaddr_storage *to,
                    socklen_t *size)
{
    struct addrinfo hint = {0}, *found;
    hint.ai_family = AF_UNSPEC;
    hint.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(name, port, &hint, &found) != 0)
        return false;
    memcpy(to, found->ai_addr, found->ai_addrlen);
    *size = (socklen_t)found->ai_addrlen;
    freeaddrinfo(found);
    return true;
}

/* Cuts address, in place, where its name ends, and gives both, or NULL for the port if it has none.
   False if there's no sense in it. */
static bool split(char *address, char **name, char **port)
{
    char *colon = strchr(address, ':'), *end;
    *name = address, *port = NULL;
    if (*address == '[') {
        if (!(end = strchr(address, ']')) || (end[1] && end[1] != ':'))
            return false;
        *name = address + 1;
        if (end[1])
            *port = end + 2;
        *end = 0;
    } else if (colon && !strchr(colon + 1, ':')) { /* with more of them, it's all one for IPv6 */
        *port = colon + 1;
        *colon = 0;
    }
    return **name;
}

static bool is_port(const char *s)
{
    size_t digits = strspn(s, "0123456789");
    return digits >= 1 && digits <= 5 && !s[digits] && atol(s) >= 1 && atol(s) <= 65535;
}

/* ponytail: only the first address of a name is tried. If it has an IPv4 and an IPv6 address and
   the one that the system prefers doesn't get there, it ends with "no answer from the host". The
   player can give the other one instead. */
Net *net_join(const char *address, const uint8_t packs[32], char *err, size_t errlen)
{
    char copy[256], usual[8], *name, *port;
    struct sockaddr_storage peer = {0};
    socklen_t size = 0;
    snprintf(copy, sizeof copy, "%s", address);
    snprintf(usual, sizeof usual, "%d", NET_PORT);
    start_sockets();
    if (!split(copy, &name, &port)) {
        snprintf(err, errlen, "%s isn't an address", address);
        return NULL;
    }
    if (port && !is_port(port)) {
        snprintf(err, errlen, "the port has to be from 1 to 65535");
        return NULL;
    }
    if (!look_up(name, port ? port : usual, &peer, &size)) {
        snprintf(err, errlen, "can't find %s", name);
        return NULL;
    }
    Net *n = new_net(open_socket(peer.ss_family, 0), 0, packs, err, errlen);
    if (n)
        n->peer = peer, n->peer_size = size, n->has_peer = true;
    return n;
}

/* If it fails, it's as if it were lost on its way. */
static void send_to(Net *n, const struct sockaddr_storage *to, socklen_t size, const uint8_t *p,
                    size_t len)
{
    if (n->drop > 0 && rand() % 100 < n->drop)
        return;
#ifdef _WIN32
    sendto(n->s, (const char *)p, (int)len, 0, (const struct sockaddr *)to, size);
#else
    sendto(n->s, p, len, 0, (const struct sockaddr *)to, size);
#endif
}

static void send_to_peer(Net *n, const uint8_t *p, size_t len)
{
    send_to(n, &n->peer, n->peer_size, p, len);
}

/* Not the IPv6 flow label: that can be another one in each packet. */
static bool same_address(const struct sockaddr_storage *a, const struct sockaddr_storage *b)
{
    if (a->ss_family != b->ss_family)
        return false;
    if (a->ss_family == AF_INET6) {
        const struct sockaddr_in6 *x = (const struct sockaddr_in6 *)a,
                                  *y = (const struct sockaddr_in6 *)b;
        return !memcmp(&x->sin6_addr, &y->sin6_addr, sizeof x->sin6_addr) &&
               x->sin6_port == y->sin6_port && x->sin6_scope_id == y->sin6_scope_id;
    }
    const struct sockaddr_in *x = (const struct sockaddr_in *)a, *y = (const struct sockaddr_in *)b;
    return x->sin_addr.s_addr == y->sin_addr.s_addr && x->sin_port == y->sin_port;
}

/* A netplay host with more than one address may answer from another one than the player gave. So
   the joiner takes an answer from anywhere, and then just what comes from there.

   ponytail: a firewall or NAT in front of the joiner may not let such an answer in. For that, the
   netplay host would have to answer from the address that the HELLO came to (IPV6_PKTINFO). */
static bool from_peer(const Net *n, const struct sockaddr_storage *from)
{
    return n->has_peer && ((!n->netplay_host && !n->connected) || same_address(from, &n->source));
}

/* --- How it ends --- */

static void send_bye(Net *n, const char *why)
{
    uint8_t p[1 + WHY_SIZE] = {BYE};
    size_t len = strlen(why);
    if (len > WHY_SIZE - 1)
        len = WHY_SIZE - 1;
    memcpy(p + 1, why, len);
    for (int i = 0; i < BYES; i++)
        send_to_peer(n, p, 1 + len);
}

void net_close(Net *n, const char *why)
{
    if (n->has_peer && !n->why[0])
        send_bye(n, why ? why : "");
    close_socket(n->s);
    free(n);
}

/* The peer is gone. Before the game, somebody else may still join the netplay host. */
static void lose_peer(Net *n, const char *why)
{
    if (!n->netplay_host || n->connected)
        snprintf(n->why, sizeof n->why, "%s", why);
    else
        n->has_peer = false, n->pings = n->pongs = 0;
}

/* The text that a message ends with. It gets shown, so only ASCII is taken from it. */
static void read_text(char text[WHY_SIZE], const uint8_t *p, int len, const char *if_empty)
{
    int i = 0;
    for (; i < len && i < WHY_SIZE - 1; i++)
        text[i] = p[i] >= ' ' && p[i] <= '~' ? (char)p[i] : '?';
    text[i] = 0;
    if (!i)
        snprintf(text, WHY_SIZE, "%s", if_empty);
}

static uint32_t fnv1a(const uint8_t *p, size_t size)
{
    uint32_t h = 0x811C9DC5u;
    for (size_t i = 0; i < size; i++)
        h = (h ^ p[i]) * 0x01000193u;
    return h;
}

void net_hash(Net *n, uint32_t frame, const uint8_t *memory, size_t size)
{
    n->my_hashes[frame / NET_HASH_EVERY % 2] = (frame_hash){frame, fnv1a(memory, size)};
}

/* If the two have hashed the same frame differently, it's over for both. */
static void compare_hashes(Net *n)
{
    uint32_t parted = 0;
    for (int i = 0; i < 2; i++) {
        const frame_hash *a = &n->my_hashes[i], *b = &n->their_hashes[i];
        if (a->frame == b->frame && a->hash != b->hash && (!parted || a->frame < parted))
            parted = a->frame;
    }
    if (parted) {
        snprintf(n->why, sizeof n->why, "the two games have parted, by frame %u", (unsigned)parted);
        send_bye(n, n->why);
    }
}

/* --- Before the game --- */

/* The frames within the delay have no inputs, and both know that. */
static void connect_peers(Net *n)
{
    n->mine_next = n->theirs_next = n->peer_next = 1 + (uint32_t)n->delay;
    n->connected = true;
}

static void send_hello(Net *n, uint64_t ms)
{
    uint8_t p[HELLO_SIZE] = {HELLO};
    put32(p + 1, MAGIC);
    p[5] = VERSION;
    memcpy(p + 6, n->packs, sizeof n->packs);
    send_to_peer(n, p, sizeof p);
    n->hello_at = ms, n->said_hello = true;
}

static void send_ready(Net *n)
{
    uint8_t p[READY_SIZE] = {READY};
    put32(p + 1, MAGIC);
    p[5] = VERSION, p[6] = (uint8_t)n->delay;
    memcpy(p + 7, n->hiscores, sizeof n->hiscores);
    send_to_peer(n, p, sizeof p);
}

/* With the magic that came, so that the Amiga port's joiner takes it as its netplay host's. */
static void reject(Net *n, const struct sockaddr_storage *to, socklen_t size, uint32_t magic,
                   const char *why)
{
    uint8_t p[5 + WHY_SIZE] = {REJECT};
    put32(p + 1, magic);
    memcpy(p + 5, why, strlen(why));
    send_to(n, to, size, p, 5 + strlen(why));
}

/* One that got lost, or whose answer did, comes again. */
static void on_hello(Net *n, const uint8_t *p, int len, const struct sockaddr_storage *from,
                     socklen_t size, uint64_t ms)
{
    char why[WHY_SIZE] = "";
    if (!n->netplay_host || len < 6)
        return;
    uint32_t magic = get32(p + 1);
    if (magic == AMIGA_MAGIC)
        snprintf(why, sizeof why, "the host has the Atari ST port, and not the Amiga port");
    else if (magic != MAGIC)
        return;
    else if (p[5] != VERSION)
        snprintf(why, sizeof why, "the host has version %d of netplay, and you have version %d",
                 VERSION, p[5]);
    else if (len != HELLO_SIZE)
        return;
    else if (memcmp(p + 6, n->packs, sizeof n->packs) != 0)
        snprintf(why, sizeof why, "the host has another disk image");
    if (why[0]) {
        reject(n, from, size, magic, why);
        return;
    }
    if (!n->has_peer) {
        n->peer = n->source = *from, n->peer_size = size, n->has_peer = true;
        n->measure_from = ms;
        if (n->delay != NET_AUTO_DELAY)
            connect_peers(n);
    } else if (!from_peer(n, from)) /* there are two already */
        return;
    if (n->connected)
        send_ready(n);
}

static void on_ready(Net *n, const uint8_t *p, int len, const struct sockaddr_storage *from)
{
    if (n->netplay_host || n->connected || len != READY_SIZE || get32(p + 1) != MAGIC ||
        p[5] != VERSION || p[6] > NET_MAX_DELAY)
        return;
    n->delay = p[6];
    memcpy(n->hiscores, p + 7, sizeof n->hiscores);
    n->source = *from;
    connect_peers(n);
}

static void on_reject(Net *n, const uint8_t *p, int len)
{
    if (n->netplay_host || n->connected || len < 5)
        return;
    if (get32(p + 1) == AMIGA_MAGIC)
        snprintf(n->why, sizeof n->why, "the host has the Amiga port");
    else if (get32(p + 1) == MAGIC)
        read_text(n->why, p + 5, len - 5, "the host has turned this one away");
}

static void send_ping(Net *n, uint8_t what, uint32_t ms)
{
    uint8_t p[PING_SIZE] = {what};
    put32(p + 1, ms);
    send_to_peer(n, p, sizeof p);
}

static void on_ping(Net *n, const uint8_t *p, int len)
{
    if (!n->netplay_host && len == PING_SIZE)
        send_ping(n, PONG, get32(p + 1));
}

static void on_pong(Net *n, const uint8_t *p, int len, uint64_t ms)
{
    if (!n->netplay_host || n->connected || len != PING_SIZE || n->pongs == MAX_PINGS)
        return;
    uint32_t took = (uint32_t)ms - get32(p + 1);
    if (took <= MEASURE_MS) /* else it's not for one of these pings */
        n->round_trips[n->pongs++] = took;
}

static int by_value(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}

int net_pick_delay(uint32_t *ms, int n, uint32_t *median, uint32_t *p95)
{
    *median = *p95 = 0;
    if (!n)
        return 3;
    qsort(ms, (size_t)n, sizeof *ms, by_value);
    *median = ms[n / 2];
    *p95 = ms[(n * 95 + 99) / 100 - 1];
    uint32_t delay = (*p95 + 2 * NET_FRAME_MS - 1) / (2 * NET_FRAME_MS) + 1;
    return delay < 2 ? 2 : delay > NET_MAX_DELAY ? NET_MAX_DELAY : (int)delay;
}

/* The netplay host, from the first HELLO until it's READY */
static void measure(Net *n, uint64_t ms)
{
    if (ms - n->measure_from >= MEASURE_MS) {
        n->delay = net_pick_delay(n->round_trips, n->pongs, &n->median, &n->p95);
        n->measured = n->pongs > 0;
        connect_peers(n);
        send_ready(n);
    } else if (!n->pings || ms - n->ping_at >= RESEND_MS) {
        send_ping(n, PING, (uint32_t)ms);
        n->ping_at = ms, n->pings++;
    }
}

/* --- In the game --- */

static void on_inputs(Net *n, const uint8_t *p, int len)
{
    if (!n->connected || len < INPUTS_HEAD || len != INPUTS_HEAD + 2 * p[17])
        return;
    uint32_t next = get32(p + 1), first = get32(p + 5), hashed = get32(p + 9);
    if (next > n->peer_next && next <= n->mine_next) /* else it has come late */
        n->peer_next = next;
    frame_hash *hash = &n->their_hashes[hashed / NET_HASH_EVERY % 2];
    if (hashed > hash->frame)
        *hash = (frame_hash){hashed, get32(p + 13)};
    p += INPUTS_HEAD;
    for (uint32_t i = 0; i < (uint32_t)(len - INPUTS_HEAD) / 2; i++)
        if (first + i == n->theirs_next)
            n->theirs[n->theirs_next++ % RING] = (NetInput){p[2 * i], p[2 * i + 1]};
}

static void send_inputs(Net *n, uint64_t ms)
{
    uint8_t p[INPUTS_HEAD + 2 * MAX_INPUTS] = {INPUTS};
    uint32_t count = n->mine_next - n->peer_next;
    if (count > MAX_INPUTS)
        count = MAX_INPUTS;
    const frame_hash *last = &n->my_hashes[n->my_hashes[1].frame > n->my_hashes[0].frame];
    put32(p + 1, n->theirs_next);
    put32(p + 5, n->peer_next);
    put32(p + 9, last->frame);
    put32(p + 13, last->hash);
    p[17] = (uint8_t)count;
    for (uint32_t i = 0; i < count; i++) {
        NetInput in = n->mine[(n->peer_next + i) % RING];
        p[INPUTS_HEAD + 2 * i] = in.joystick, p[INPUTS_HEAD + 2 * i + 1] = in.key;
    }
    send_to_peer(n, p, INPUTS_HEAD + 2 * count);
    n->sent_at = ms, n->unsent = false;
}

void net_send(Net *n, uint32_t frame, NetInput in)
{
    if (!n->connected || frame + (uint32_t)n->delay != n->mine_next)
        return;
    n->mine[n->mine_next++ % RING] = in;
    n->unsent = true;
}

bool net_inputs(const Net *n, uint32_t frame, NetInput out[2])
{
    if (!n->connected || frame >= n->mine_next || frame >= n->theirs_next)
        return false;
    bool empty = frame <= (uint32_t)n->delay;
    out[!n->netplay_host] = empty ? (NetInput){0, 0} : n->mine[frame % RING];
    out[n->netplay_host] = empty ? (NetInput){0, 0} : n->theirs[frame % RING];
    return true;
}

/* --- Both --- */

static void receive(Net *n, uint64_t ms)
{
    uint8_t p[2048];
    struct sockaddr_storage from;
    socklen_t size = sizeof from;
    char text[WHY_SIZE];
    int len;
    /* An error means that there's nothing, or on Windows, that a packet has found no one. */
    for (; (len = (int)recvfrom(n->s, (char *)p, sizeof p, 0, (struct sockaddr *)&from, &size)) >=
               0 &&
           !n->why[0];
         size = sizeof from) {
        if (len && p[0] == HELLO)
            on_hello(n, p, len, &from, size, ms);
        if (!len || !from_peer(n, &from))
            continue;
        n->heard_at = ms;
        switch (p[0]) {
        case READY:
            on_ready(n, p, len, &from);
            break;
        case INPUTS:
            on_inputs(n, p, len);
            break;
        case REJECT:
            on_reject(n, p, len);
            break;
        case BYE:
            read_text(text, p + 1, len - 1, "the other player has left");
            lose_peer(n, text);
            break;
        case PING:
            on_ping(n, p, len);
            break;
        case PONG:
            on_pong(n, p, len, ms);
        }
    }
}

void net_pump(Net *n, uint64_t ms)
{
    if (n->why[0])
        return;
    if (!n->netplay_host && !n->said_hello)
        n->heard_at = ms;
    receive(n, ms);
    if (!n->why[0])
        compare_hashes(n);
    if (!n->why[0] && n->has_peer && ms - n->heard_at >= NET_LEFT_MS)
        lose_peer(n, n->connected ? "nothing came from the other player for 5 seconds"
                                  : "no answer from the host");
    if (n->why[0] || !n->has_peer)
        return;
    if (n->connected) {
        if (n->unsent || ms - n->sent_at >= RESEND_MS)
            send_inputs(n, ms);
    } else if (n->netplay_host)
        measure(n, ms);
    else if (!n->said_hello || ms - n->hello_at >= HELLO_MS)
        send_hello(n, ms);
}

bool net_connected(const Net *n) { return n->connected; }
const char *net_over(const Net *n) { return n->why[0] ? n->why : NULL; }
bool net_is_host(const Net *n) { return n->netplay_host; }
int net_delay(const Net *n) { return n->delay; }
const uint8_t *net_hiscores(const Net *n) { return n->hiscores; }

bool net_ping(const Net *n, uint32_t *median, uint32_t *p95)
{
    *median = n->median, *p95 = n->p95;
    return n->measured;
}

bool net_interface_up(const char *name)
{
    bool up = false;
#ifdef _WIN32
    (void)name;
#else
    struct ifaddrs *all;
    if (getifaddrs(&all) != 0)
        return false;
    for (const struct ifaddrs *a = all; a && !up; a = a->ifa_next)
        up = !strcmp(a->ifa_name, name) && a->ifa_flags & IFF_UP;
    freeifaddrs(all);
#endif
    return up;
}
