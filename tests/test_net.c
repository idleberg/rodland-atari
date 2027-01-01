/* Netplay over the loopback interface, on a clock of its own. From the Amiga port. Some tests have
   a bare socket for the joiner, to see the messages as they are (src/net.c has their layout). */
#undef NDEBUG /* the checks must run in every build type */
#include "net.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Sock;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int Sock;
#define INVALID_SOCKET (-1)
#define closesocket close
#endif

#define PORT 47777 /* and not the port's own, which a game may have now */
#define V "\1"     /* the version of netplay */

static const uint8_t Packs[32] = {1, 2, 3};
static const uint8_t Table[SECTOR_SIZE] = {0x0F, 0x42, 0x40, [511] = 0xA5}; /* high scores */
static uint64_t Ms = 1000000;
static char Err[200];

static void set_drop(const char *percent)
{
#ifdef _WIN32
    _putenv_s("RODLAND_NET_DROP", percent);
#else
    setenv("RODLAND_NET_DROP", percent, 1);
#endif
}

/* A millisecond. The loopback interface takes its time too, so the tests' clock can't be faster. */
static void nap(void)
{
#ifdef _WIN32
    Sleep(1);
#else
    usleep(1000);
#endif
}

/* Before a socket opens: what the last test has sent is there by now, and has found nobody. */
static void settle(void)
{
    for (int i = 0; i < 5; i++)
        nap();
}

static Net *netplay_host(int delay)
{
    settle();
    Net *h = net_host(PORT, delay, Packs, Table, Err, sizeof Err);
    if (!h)
        fprintf(stderr, "%s\n", Err);
    assert(h);
    return h;
}

static Net *join_with(const char *address, const uint8_t packs[32])
{
    Net *j = net_join(address, packs, Err, sizeof Err);
    if (!j)
        fprintf(stderr, "%s\n", Err);
    assert(j);
    return j;
}

#define QUOTED(number) QUOTED_AS_IT_IS(number)
#define QUOTED_AS_IT_IS(number) #number
#define HERE "127.0.0.1:" QUOTED(PORT)
static Net *join(void) { return join_with(HERE, Packs); }

/* --- A bare socket as the joiner --- */

typedef struct {
    Sock s;
    struct sockaddr_in peer;
} Raw;

/* Comes after the netplay host, which starts Winsock on Windows. */
static Raw raw_open(void)
{
    Raw r = {0};
    struct sockaddr_in any = {0};
    any.sin_family = AF_INET;
    r.s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    assert(bind(r.s, (struct sockaddr *)&any, sizeof any) == 0);
#ifdef _WIN32
    u_long on = 1;
    assert(ioctlsocket(r.s, FIONBIO, &on) == 0);
#else
    assert(fcntl(r.s, F_SETFL, fcntl(r.s, F_GETFL) | O_NONBLOCK) == 0);
#endif
    r.peer.sin_family = AF_INET;
    r.peer.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    r.peer.sin_port = htons(PORT);
    return r;
}

static void raw_send(Raw *r, const void *p, int len)
{
    assert(sendto(r->s, p, len, 0, (struct sockaddr *)&r->peer, sizeof r->peer) == len);
}

static void raw_close(Raw *r, Net *h)
{
    closesocket(r->s);
    net_close(h, NULL);
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* The next message from the netplay host that starts with these bytes, and its length, or NULL if
   none has come after half a second. */
static const uint8_t *from_netplay_host(Net *h, Raw *r, const void *start, size_t size, int *len)
{
    static uint8_t p[2048];
    for (int i = 0; i < 500; i++, Ms++) {
        net_pump(h, Ms);
        while ((*len = (int)recv(r->s, (char *)p, sizeof p - 1, 0)) >= 0)
            if (*len >= (int)size && !memcmp(p, start, size)) {
                p[*len] = 0;
                return p;
            }
        nap();
    }
    return NULL;
}

static void raw_hello(Raw *r)
{
    uint8_t hello[38] = "\1RODS" V;
    memcpy(hello + 6, Packs, sizeof Packs);
    raw_send(r, hello, sizeof hello);
}

/* Whether the netplay host says that it's ready, with this delay and its high scores. */
static bool ready(Net *h, Raw *r, int delay)
{
    int len;
    const uint8_t *p = from_netplay_host(h, r, "\2RODS" V, 6, &len);
    return p && len == 7 + SECTOR_SIZE && p[6] == delay && !memcmp(p + 7, Table, sizeof Table);
}

static Net *raw_pair(Raw *r, int delay)
{
    Net *h = netplay_host(delay);
    *r = raw_open();
    raw_hello(r);
    assert(ready(h, r, delay));
    return h;
}

/* The inputs in the netplay host's next message with this header, or NULL if there's none: the
   frame that it needs next, the first one that it sends, its last hash, and how many there are */
static const uint8_t *inputs_hashed(Net *h, Raw *r, uint32_t next, uint32_t first, uint32_t at,
                                    uint32_t hash, int n)
{
    uint8_t head[18] = {3};
    int len;
    put32(head + 1, next), put32(head + 5, first), put32(head + 9, at), put32(head + 13, hash);
    head[17] = (uint8_t)n;
    const uint8_t *p = from_netplay_host(h, r, head, sizeof head, &len);
    return p && len == 18 + 2 * n ? p + 18 : NULL;
}

static const uint8_t *inputs(Net *h, Raw *r, uint32_t next, uint32_t first, int n)
{
    return inputs_hashed(h, r, next, first, 0, 0, n);
}

/* The bare joiner's input for a frame. With another salt, it's told from the first try's. */
static uint8_t raw_joystick(uint32_t frame, uint8_t salt) { return (uint8_t)(frame ^ salt); }

static void raw_inputs(Raw *r, uint32_t next, uint32_t first, int n, uint8_t salt)
{
    uint8_t p[18 + 64 * 2] = {3};
    put32(p + 1, next), put32(p + 5, first), p[17] = (uint8_t)n;
    for (uint32_t i = 0; i < (uint32_t)n; i++)
        p[18 + 2 * i] = raw_joystick(first + i, salt), p[19 + 2 * i] = (uint8_t)(first + i);
    raw_send(r, p, 18 + 2 * n);
}

/* Has the netplay host send inputs in these frames: each is the number of the frame it's for. */
static void netplay_host_plays(Net *h, uint32_t from, uint32_t to)
{
    for (uint32_t f = from; f <= to; f++)
        net_send(h, f, (NetInput){(uint8_t)(f + (uint32_t)net_delay(h)), 0});
}

/* The joiner's joystick in a frame, as the netplay host has it, or -1 */
static int netplay_host_has(Net *h, uint32_t frame)
{
    NetInput out[2];
    return net_inputs(h, frame, out) ? out[1].joystick : -1;
}

/* --- What the messages look like --- */

static void test_inputs_go_out_until_they_have_arrived(void)
{
    Raw r;
    NetInput out[2];
    Net *h = raw_pair(&r, 2);
    assert(inputs(h, &r, 3, 3, 0)); /* frames 1 and 2 are empty, and both know that */
    net_send(h, 1, (NetInput){0x81, 0x19});
    net_send(h, 2, (NetInput){0x02, 0});
    const uint8_t *p = inputs(h, &r, 3, 3, 2);
    assert(p && !memcmp(p, "\x81\x19\x02\x00", 4));

    raw_inputs(&r, 3, 3, 3, 0x55); /* the joiner's for 3 to 5 */
    assert(inputs(h, &r, 6, 3, 2));
    assert(net_inputs(h, 3, out) && out[0].joystick == 0x81 && out[0].key == 0x19);
    assert(out[1].joystick == raw_joystick(3, 0x55) && out[1].key == 3);
    assert(netplay_host_has(h, 4) == raw_joystick(4, 0x55));
    assert(netplay_host_has(h, 5) == -1); /* the netplay host's own isn't there */
    assert(net_inputs(h, 2, out) && !out[0].joystick && !out[1].joystick);

    raw_inputs(&r, 5, 6, 0, 0); /* it has the netplay host's 3 and 4 */
    assert(inputs(h, &r, 6, 5, 0));
    raw_inputs(&r, 4, 6, 0, 0); /* and this one was sent before, but has come later */
    raw_inputs(&r, 5, 6, 1, 0x55);
    assert(inputs(h, &r, 7, 5, 0));
    raw_close(&r, h);
}

static void test_only_the_next_input_in_order_counts(void)
{
    Raw r;
    Net *h = raw_pair(&r, 0);
    netplay_host_plays(h, 1, 10);
    raw_inputs(&r, 11, 1, 3, 0xA0);
    assert(inputs(h, &r, 4, 11, 0));
    raw_inputs(&r, 11, 1, 3, 0xB0); /* again */
    raw_inputs(&r, 11, 3, 3, 0xB0); /* 3 again, and two new ones */
    assert(inputs(h, &r, 6, 11, 0));
    for (uint32_t f = 1; f <= 5; f++)
        assert(netplay_host_has(h, f) == raw_joystick(f, f <= 3 ? 0xA0 : 0xB0));

    raw_inputs(&r, 11, 7, 2, 0xC0); /* without 6, they don't help */
    raw_inputs(&r, 11, 6, 1, 0xC0);
    assert(inputs(h, &r, 7, 11, 0) && netplay_host_has(h, 7) == -1);
    raw_inputs(&r, 11, 6, 3, 0xD0);
    assert(inputs(h, &r, 9, 11, 0));
    assert(netplay_host_has(h, 6) == raw_joystick(6, 0xC0) &&
           netplay_host_has(h, 8) == raw_joystick(8, 0xD0));
    raw_close(&r, h);
}

/* A message has 64 inputs at most, the oldest first. A peer keeps the last 128. */
static void test_many_inputs_at_once(void)
{
    Raw r;
    const uint8_t *p;
    NetInput out[2];
    Net *h = raw_pair(&r, 2);
    netplay_host_plays(h, 1, 100); /* for 3 to 102 */
    assert((p = inputs(h, &r, 3, 3, 64)));
    for (int i = 0; i < 64; i++)
        assert(p[2 * i] == 3 + i);
    raw_inputs(&r, 67, 3, 64, 0x55);
    assert((p = inputs(h, &r, 67, 67, 36)) && p[2 * 35] == 102);

    netplay_host_plays(h, 101, 150); /* for 103 to 152 */
    assert((p = inputs(h, &r, 67, 67, 64)));
    for (int i = 0; i < 64; i++)
        assert(p[2 * i] == 67 + i);
    raw_inputs(&r, 131, 67, 64, 0x55);
    raw_inputs(&r, 131, 131, 22, 0x55);
    assert((p = inputs(h, &r, 153, 131, 22)));
    for (int i = 0; i < 22; i++)
        assert(p[2 * i] == 131 + i);
    for (uint32_t f = 25; f <= 152; f++)
        assert(net_inputs(h, f, out) && out[0].joystick == f &&
               out[1].joystick == raw_joystick(f, 0x55));
    raw_close(&r, h);
}

/* By the published values of FNV-1a */
static void test_the_last_hash_goes_with_the_inputs(void)
{
    Raw r;
    Net *h = raw_pair(&r, 2);
    net_hash(h, 50, (const uint8_t *)"a", 1);
    assert(inputs_hashed(h, &r, 3, 3, 50, 0xE40C292Cu, 0));
    net_hash(h, 100, (const uint8_t *)"foobar", 6);
    assert(inputs_hashed(h, &r, 3, 3, 100, 0xBF9CF968u, 0));
    raw_close(&r, h);
}

/* This joiner answers each ping 260 ms early, so that the connection is a slow one. */
static void test_the_netplay_host_measures_for_2_seconds(void)
{
    Net *h = netplay_host(NET_AUTO_DELAY);
    Raw r = raw_open();
    uint64_t from = Ms;
    uint32_t median, p95;
    int pings = 0, len;
    uint8_t p[1000];
    raw_hello(&r);
    for (bool is_ready = false; !is_ready; Ms += 5) {
        assert(Ms - from < 3000);
        net_pump(h, Ms);
        while ((len = (int)recv(r.s, (char *)p, sizeof p, 0)) >= 0)
            if (len == 5 && p[0] == 6) {
                uint32_t sent = (uint32_t)p[1] << 24 | (uint32_t)p[2] << 16 | p[3] << 8 | p[4];
                assert(sent >= from && sent <= Ms);
                p[0] = 7;
                put32(p + 1, sent - 260);
                raw_send(&r, p, 5);
                pings++;
            } else if (len == 7 + SECTOR_SIZE && p[0] == 2) {
                assert(p[6] == 8 && Ms - from >= 2000);
                is_ready = true;
            }
        if (Ms - from == 500)
            raw_hello(&r); /* which doesn't make it start any sooner */
        nap();
    }
    assert(pings >= 90 && pings <= 110 && net_connected(h) && net_delay(h) == 8);
    assert(net_ping(h, &median, &p95) && median >= 260 && median < 280 && p95 >= 260 && p95 < 280);
    raw_close(&r, h);
}

static void test_packets_can_be_lost_on_purpose(void)
{
    set_drop("100");
    Net *h = netplay_host(2);
    set_drop("0");
    Raw r = raw_open();
    raw_hello(&r);
    assert(!ready(h, &r, 2));
    raw_close(&r, h);
}

/* --- Two peers --- */

/* Pumps both, a millisecond at a time, until this is true. False if it isn't after 2 seconds. */
static bool pump_until(Net *h, Net *j, bool (*done)(Net *, Net *))
{
    for (int i = 0; i < 2000; i++, Ms++) {
        net_pump(h, Ms);
        net_pump(j, Ms);
        if (done(h, j))
            return true;
        nap();
    }
    return false;
}

static void pump_a_while(Net *h, Net *j)
{
    for (int i = 0; i < 30; i++, Ms += 5, nap())
        net_pump(h, Ms), net_pump(j, Ms);
}

static bool both_connected(Net *h, Net *j) { return net_connected(h) && net_connected(j); }
static bool both_over(Net *h, Net *j) { return net_over(h) && net_over(j); }
static bool joiner_over(Net *h, Net *j) { return (void)h, net_over(j); }

static void pair(Net **h, Net **j, int delay)
{
    *h = netplay_host(delay);
    *j = join();
    assert(pump_until(*h, *j, both_connected));
}

static void close_both(Net *h, Net *j)
{
    net_close(h, NULL);
    net_close(j, NULL);
}

static void test_the_joiner_gets_the_delay_and_the_high_scores(void)
{
    Net *h, *j;
    uint32_t median, p95;
    pair(&h, &j, 5);
    assert(net_is_host(h) && !net_is_host(j));
    assert(net_delay(h) == 5 && net_delay(j) == 5);
    assert(!memcmp(net_hiscores(j), Table, sizeof Table));
    assert(!net_ping(h, &median, &p95) && !net_ping(j, &median, &p95)); /* it was given */
    close_both(h, j);
}

static void test_the_measured_delay_is_the_same_for_both(void)
{
    Net *h = netplay_host(NET_AUTO_DELAY), *j = join();
    uint64_t from = Ms;
    uint32_t median, p95;
    for (; !both_connected(h, j) && Ms - from < 3000; Ms += 5, nap())
        net_pump(h, Ms), net_pump(j, Ms);
    assert(both_connected(h, j) && Ms - from >= 2000);
    assert(net_ping(h, &median, &p95) && p95 < 20);
    assert(net_delay(h) == 2 && net_delay(j) == 2);
    close_both(h, j);
}

/* Whether this machine has IPv6 at all. Some of those that CI has don't. */
static bool has_ipv6(void)
{
    struct sockaddr_in6 here = {0};
    here.sin6_family = AF_INET6, here.sin6_addr = in6addr_loopback;
    Sock s = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    bool has = s != INVALID_SOCKET && bind(s, (struct sockaddr *)&here, sizeof here) == 0;
    if (s != INVALID_SOCKET)
        closesocket(s);
    return has;
}

/* One netplay host takes all of them. */
static void test_names_ipv4_and_ipv6_addresses_work(void)
{
    static const struct {
        const char *found, *also_right; /* which is on the usual port, where nobody is */
    } Right[] = {{HERE, "127.0.0.1"},
                 {"localhost:" QUOTED(PORT), "localhost"},
                 {"[::1]:" QUOTED(PORT), "::1"},
                 {"[::1]:" QUOTED(PORT), "[::1]"}};
    static const struct {
        const char *address, *why;
    } Wrong[] = {
        {"[::1", "[::1 isn't an address"},
        {"[::1]7800", "[::1]7800 isn't an address"},
        {"127.0.0.1:0", "the port has to be from 1 to 65535"},
        {"127.0.0.1:65536", "the port has to be from 1 to 65535"},
        {"127.0.0.1:12a", "the port has to be from 1 to 65535"},
        {"127.0.0.1:", "the port has to be from 1 to 65535"},
        {"nobody.invalid", "can't find nobody.invalid"},
        {"", " isn't an address"},
    };
    for (int i = 0; i < (int)(sizeof Wrong / sizeof *Wrong); i++) {
        assert(!net_join(Wrong[i].address, Packs, Err, sizeof Err));
        printf("net: %s\n", Err);
        assert(!strcmp(Err, Wrong[i].why));
    }
    for (int i = 0; i < (int)(sizeof Right / sizeof *Right); i++) {
        Net *h = netplay_host(2);
        if (*Right[i].found == '[' && !has_ipv6()) {
            puts("net: no IPv6 here, so that isn't tested");
            net_close(h, NULL);
            return;
        }
        Net *j = join_with(Right[i].found, Packs);
        assert(pump_until(h, j, both_connected));
        close_both(h, j);
        net_close(join_with(Right[i].also_right, Packs), NULL);
    }
}

static Net *Waits;
static uint32_t WaitsFor;
static bool is_there(Net *h, Net *j)
{
    NetInput out[2];
    return (void)h, (void)j, net_inputs(Waits, WaitsFor, out);
}

/* Each player's input comes after the delay, and the netplay host's is the first. */
static void test_both_play_the_same_inputs(const char *drop)
{
    Net *h, *j;
    set_drop(drop);
    pair(&h, &j, 2);
    set_drop("0");
    for (uint32_t f = 1; f <= 200; f++) {
        NetInput at_netplay_host[2], at_joiner[2];
        net_send(h, f, (NetInput){(uint8_t)(f & 0x8F), f % 7 ? 0 : 0x19});
        net_send(j, f, (NetInput){(uint8_t)(~f & 0x8F), f % 5 ? 0 : 0x45});
        Waits = h, WaitsFor = f;
        assert(pump_until(h, j, is_there));
        Waits = j;
        assert(pump_until(h, j, is_there));
        assert(net_inputs(h, f, at_netplay_host) && net_inputs(j, f, at_joiner));
        assert(!memcmp(at_netplay_host, at_joiner, sizeof at_netplay_host));
        uint32_t sent = f - 2;
        NetInput want[2] = {{(uint8_t)(sent & 0x8F), sent % 7 ? 0 : 0x19},
                            {(uint8_t)(~sent & 0x8F), sent % 5 ? 0 : 0x45}};
        if (f <= 2)
            memset(want, 0, sizeof want);
        assert(!memcmp(at_netplay_host, want, sizeof want));
    }
    close_both(h, j);
}

static void test_a_frame_waits_for_the_other_ones_input(void)
{
    Net *h, *j;
    NetInput out[2];
    pair(&h, &j, 1);
    pump_a_while(h, j);
    assert(net_inputs(h, 1, out)); /* nobody has to send that */
    net_send(h, 1, (NetInput){0, 0});
    pump_a_while(h, j);
    assert(!net_inputs(h, 2, out)); /* without the joiner's, neither has both */
    assert(!net_inputs(j, 2, out));
    close_both(h, j);
}

/* --- How it ends --- */

static void test_games_that_have_parted_stop_both(void)
{
    static uint8_t memory[4096], other[4096];
    static const char Why[] = "the two games have parted, by frame 100";
    Net *h, *j;
    other[1234] = 1;
    for (int joiner_first = 0; joiner_first < 2; joiner_first++) {
        pair(&h, &j, 2);
        net_hash(h, 50, memory, sizeof memory);
        net_hash(j, 50, memory, sizeof memory);
        pump_a_while(h, j);
        net_hash(joiner_first ? j : h, 100, memory, sizeof memory); /* the other one's isn't in */
        pump_a_while(h, j);
        assert(!net_over(h) && !net_over(j));
        net_hash(joiner_first ? h : j, 100, other, sizeof other);
        assert(pump_until(h, j, both_over));
        assert(!strcmp(net_over(h), Why) && !strcmp(net_over(j), Why));
        close_both(h, j);
    }
}

/* Though the joiner never gets to see the netplay host's hash, because that was lost */
static void test_the_first_to_notice_tells_the_other_one(void)
{
    static const uint8_t memory[4] = {0};
    Raw r;
    int len;
    uint8_t p[18] = {3};
    Net *h = raw_pair(&r, 2);
    net_hash(h, 50, memory, sizeof memory);
    put32(p + 1, 3), put32(p + 5, 3), put32(p + 9, 50), put32(p + 13, 0xBAD);
    raw_send(&r, p, sizeof p);
    const char *text = (const char *)from_netplay_host(h, &r, "\5", 1, &len);
    assert(text && !strcmp(text + 1, "the two games have parted, by frame 50"));
    raw_close(&r, h);
}

/* The reason, if the netplay host turns away a joiner that starts like that, or NULL */
static const char *turned_away(Net *h, Raw *r, const char *start, size_t size)
{
    uint8_t hello[38] = "\1RODS" V;
    int len;
    memcpy(hello + 6, Packs, sizeof Packs);
    memcpy(hello, start, size);
    raw_send(r, hello, sizeof hello);
    hello[0] = 4; /* with its own number in the answer, so that it can read that */
    const uint8_t *p = from_netplay_host(h, r, hello, 5, &len);
    return p ? (const char *)p + 5 : NULL;
}

static void test_who_cant_play_is_turned_away_with_the_reason(void)
{
    Net *h = netplay_host(2);
    Raw r = raw_open();
    const char *why = turned_away(h, &r, "\1RODS\7", 6);
    assert(why && !strcmp(why, "the host has version 1 of netplay, and you have version 7"));
    why = turned_away(h, &r, "\1RODL\4", 6); /* as the Amiga port says hello */
    assert(why && !strcmp(why, "the host has the Atari ST port, and not the Amiga port"));
    why = turned_away(h, &r, "\1RODS" V "\7", 7);
    assert(why && !strcmp(why, "the host has another disk image"));
    assert(!turned_away(h, &r, "\1HTTP", 5)); /* that's nobody's */
    assert(!net_connected(h) && !net_over(h));
    raw_hello(&r);
    assert(ready(h, &r, 2)); /* and it still waits for somebody else */

    Raw late = raw_open(); /* during the game */
    why = turned_away(h, &late, "\1RODS\7", 6);
    assert(why && !strcmp(why, "the host has version 1 of netplay, and you have version 7"));
    raw_hello(&late);
    assert(!ready(h, &late, 2) && !net_over(h)); /* the game has its two players */
    closesocket(late.s);
    raw_close(&r, h);
}

static void test_a_joiner_that_was_turned_away_says_why(void)
{
    static const uint8_t other[32] = {9};
    Net *h = netplay_host(2), *j = join_with(HERE, other);
    assert(pump_until(h, j, joiner_over));
    assert(!strcmp(net_over(j), "the host has another disk image"));
    assert(!net_connected(j) && !net_connected(h) && !net_over(h));
    net_close(j, NULL);
    j = join();
    assert(pump_until(h, j, both_connected));
    close_both(h, j);
}

/* A bare socket as the netplay host, which has had the joiner's HELLO */
static Raw raw_netplay_host(Net *j)
{
    struct sockaddr_in here = {0}, from;
    socklen_t size = sizeof from;
    uint8_t p[100];
    Raw r = raw_open();
    closesocket(r.s);
    r.s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    here.sin_family = AF_INET;
    here.sin_port = htons(PORT);
    settle();
    assert(bind(r.s, (struct sockaddr *)&here, sizeof here) == 0);
    net_pump(j, Ms);
    assert(recvfrom(r.s, (char *)p, sizeof p, 0, (struct sockaddr *)&from, &size) == 38);
    r.peer = from;
    return r;
}

/* One with Wi-Fi and a cable, for example. The system picks the address that an answer is from.
   Here it's another port, because not every system has a second address for loopback. */
static void test_the_answer_may_come_from_another_address(void)
{
    uint8_t answer[7 + SECTOR_SIZE] = "\2RODS" V "\2", p[100];
    NetInput out[2];
    int len = -1;
    Net *j = join();
    Raw asked = raw_netplay_host(j), answers = raw_open();
    answers.peer = asked.peer;
    raw_send(&answers, answer, sizeof answer);
    for (int i = 0; i < 500 && !net_connected(j); i++, Ms++, nap())
        net_pump(j, Ms);
    assert(net_connected(j) && net_delay(j) == 2);

    net_send(j, 1, (NetInput){0x81, 0}); /* still goes to the address that the player gave */
    net_pump(j, Ms);
    for (int i = 0; i < 500 && (len < 20 || p[0] != 3); i++, nap())
        len = (int)recv(asked.s, (char *)p, sizeof p, 0);
    assert(len == 20 && p[0] == 3 && p[18] == 0x81);

    raw_inputs(&asked, 3, 3, 1, 0xA0); /* from now on, only the one that has answered counts */
    for (int i = 0; i < 5; i++, nap())
        net_pump(j, Ms);
    raw_inputs(&answers, 3, 3, 1, 0xB0);
    for (int i = 0; i < 500 && !net_inputs(j, 3, out); i++, nap())
        net_pump(j, Ms);
    assert(net_inputs(j, 3, out) && out[0].joystick == raw_joystick(3, 0xB0));
    closesocket(answers.s);
    raw_close(&asked, j);
}

/* What the Amiga port's netplay host answers to somebody it doesn't know, and one from hell */
static void test_a_joiner_reads_every_netplay_hosts_reason(void)
{
    static const struct {
        const char *answer;
        int len;
        const char *why;
    } Answers[] = {
        {"\4RODLnot Rodland netplay", 24, "the host has the Amiga port"},
        {"\4RODSfrom\nthe\x9B future", 21, "from?the? future"},
        {"\4RODS", 5, "the host has turned this one away"},
    };
    for (int i = 0; i < 3; i++) {
        Net *j = join();
        Raw r = raw_netplay_host(j);
        raw_send(&r, Answers[i].answer, Answers[i].len);
        for (int k = 0; k < 500 && !net_over(j); k++, Ms++, nap())
            net_pump(j, Ms);
        assert(net_over(j) && !strcmp(net_over(j), Answers[i].why));
        raw_close(&r, j);
    }
}

/* As one that was killed */
static void test_a_silent_peer_has_left_after_5_seconds(void)
{
    Net *h, *j;
    pair(&h, &j, 2);
    pump_a_while(h, j);
    for (int i = 0; i < 5; i++, nap()) /* what the joiner has sent is in */
        net_pump(h, Ms);
    net_pump(h, Ms + 4990);
    assert(!net_over(h));
    net_pump(h, Ms + 5000);
    assert(net_over(h) && !strcmp(net_over(h), "nothing came from the other player for 5 seconds"));
    close_both(h, j);
}

static void test_a_joiner_gives_up_after_5_seconds(void)
{
    Net *j = join();
    net_pump(j, Ms);
    net_pump(j, Ms + 4999);
    assert(!net_over(j));
    net_pump(j, Ms + 5000);
    assert(net_over(j) && !strcmp(net_over(j), "no answer from the host"));
    net_close(j, NULL);
}

static void test_the_other_one_is_told_when_a_player_leaves(void)
{
    Net *h, *j;
    pair(&h, &j, 2);
    net_close(j, NULL);
    for (int i = 0; i < 100 && !net_over(h); i++, Ms++, nap())
        net_pump(h, Ms);
    assert(net_over(h) && !strcmp(net_over(h), "the other player has left"));
    net_close(h, NULL);

    pair(&h, &j, 2);
    net_close(h, "it has run out of rods");
    for (int i = 0; i < 100 && !net_over(j); i++, Ms++, nap())
        net_pump(j, Ms);
    assert(net_over(j) && !strcmp(net_over(j), "it has run out of rods"));
    net_close(j, NULL);
}

/* While the netplay host is still measuring */
static void test_a_joiner_that_leaves_before_the_game_makes_room_for_another(void)
{
    Net *h = netplay_host(NET_AUTO_DELAY), *j = join();
    pump_a_while(h, j);
    net_close(j, NULL);
    j = join();
    assert(!net_over(h) && !net_connected(h));
    for (int i = 0; i < 600 && !both_connected(h, j); i++, Ms += 5, nap())
        net_pump(h, Ms), net_pump(j, Ms);
    assert(both_connected(h, j));
    close_both(h, j);
}

/* By another game, or by something that only has IPv4. Once it's free, it can be had again. */
static void test_a_port_that_is_taken_is_an_error(void)
{
    static const char Why[] = "UDP port " QUOTED(PORT) " is taken by another program";
    struct sockaddr_in any = {0};
    Net *h = netplay_host(2);
    assert(!net_host(PORT, 2, Packs, Table, Err, sizeof Err) && !strcmp(Err, Why));
    net_close(h, NULL);
    Sock s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    any.sin_family = AF_INET, any.sin_port = htons(PORT);
    assert(bind(s, (struct sockaddr *)&any, sizeof any) == 0);
    assert(!net_host(PORT, 2, Packs, Table, Err, sizeof Err) && !strcmp(Err, Why));
    closesocket(s);
    net_close(netplay_host(2), NULL);
}

/* --- The rest --- */

static void test_the_delay_is_for_the_slowest_pings_but_a_few(void)
{
    uint32_t ms[100], median, p95;
    for (int i = 0; i < 100; i++)
        ms[i] = 8;
    assert(net_pick_delay(ms, 100, &median, &p95) == 2 && median == 8 && p95 == 8);
    for (int i = 0; i < 100; i++)
        ms[i] = i < 95 ? 281 : 900;
    assert(net_pick_delay(ms, 100, &median, &p95) == 9); /* 140.5 ms are 8 frames, rounded up */
    for (int i = 0; i < 100; i++)                        /* as between two Macs on Wi-Fi */
        ms[i] = 80 + (uint32_t)(i * 37 % 100) * 2;
    assert(net_pick_delay(ms, 100, &median, &p95) == 8 && median == 180 && p95 == 268);
    for (int i = 0; i < 100; i++)
        ms[i] = 5000;
    assert(net_pick_delay(ms, 100, &median, &p95) == NET_MAX_DELAY);
    assert(net_pick_delay(ms, 0, &median, &p95) == 3); /* no ping has come back */
}

static void test_an_interface_is_up_or_not(void)
{
#ifdef _WIN32
    assert(!net_interface_up("lo"));
#else
    assert(net_interface_up("lo") || net_interface_up("lo0"));
#endif
    assert(!net_interface_up("rodland0"));
}

int main(void)
{
    test_the_delay_is_for_the_slowest_pings_but_a_few();
    test_the_joiner_gets_the_delay_and_the_high_scores();
    test_the_measured_delay_is_the_same_for_both();
    test_names_ipv4_and_ipv6_addresses_work();
    test_both_play_the_same_inputs("0");
    test_both_play_the_same_inputs("20"); /* a fifth of what each one sends is lost */
    test_a_frame_waits_for_the_other_ones_input();
    test_inputs_go_out_until_they_have_arrived();
    test_only_the_next_input_in_order_counts();
    test_many_inputs_at_once();
    test_the_last_hash_goes_with_the_inputs();
    test_the_netplay_host_measures_for_2_seconds();
    test_packets_can_be_lost_on_purpose();
    test_games_that_have_parted_stop_both();
    test_the_first_to_notice_tells_the_other_one();
    test_who_cant_play_is_turned_away_with_the_reason();
    test_a_joiner_that_was_turned_away_says_why();
    test_a_joiner_reads_every_netplay_hosts_reason();
    test_the_answer_may_come_from_another_address();
    test_a_silent_peer_has_left_after_5_seconds();
    test_a_joiner_gives_up_after_5_seconds();
    test_the_other_one_is_told_when_a_player_leaves();
    test_a_joiner_that_leaves_before_the_game_makes_room_for_another();
    test_a_port_that_is_taken_is_an_error();
    test_an_interface_is_up_or_not();
    puts("net: ok");
    return 0;
}
