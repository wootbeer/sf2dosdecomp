/* net.c - two PCs that play together (net.h).
 *
 * The one who joins says HELLO until the host answers: WELCOME, or NO and why. Then he times a few PINGs, and says READY
 * with how long they took. The host picks the delay from that and begins, and answers each READY with START. From then
 * on each sends PLAYED at each frame, with all the other has not said he has, so a lost packet does no harm.
 * What comes is from anywhere: its lengths are checked, and once two play only the other's address counts. */
#include "net.h"
#include "sockets.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>

enum { HELLO = 1, WELCOME, NO, PING, PONG, READY, START, PLAYED, SAY, SAID, BYE };
enum { NO_VERSION = 1, NO_ROOM };
#define MAGIC 0x32464E53u               /* SNF2 */
#define PROTOCOL 2
#define HEAD 14                         /* magic, protocol, type, session */
#define MOST 600
#define RING 256                        /* frames */
#define SEND_MOST 64
#define HELLO_SIZE 128                  /* no answer to one who is not known is longer than what he sent */
#define PINGS 8
#define DELAY_LEAST 2                   /* frames: 29 ms, and the game looks at the keys every 100 */
#define GIVE_UP 10000                   /* ms */

static struct {
    sock_t s;
    int state, is_host, met;            /* met: WELCOME came, so it is PING and READY now */
    struct sockaddr_storage to; socklen_t to_size;
    uint64_t version, session, nonce;
    NetRules rules;
    char name[NET_NAME], other[NET_NAME];
    int two;                            /* of the one who joins */
    uint32_t began, heard, sent;        /* ms */
    double ping; int pings;
    int delay;
    NetInput mine[RING], theirs[RING];
    uint32_t next, has, theirs_next;    /* of mine: the next frame, and up to which he has them. Up to which his are here */
    uint32_t their_frame, their_at;     /* which he was at, and when that came */
    uint64_t hash[8]; uint32_t hash_at[8], hashes;      /* the last ones of this PC */
    uint64_t their_hash; uint32_t their_hash_at; int differs;
    char say[8][NET_TEXT]; uint32_t say_first, say_next, say_sent, heard_next;
    char inbox[8][NET_TEXT]; int in_n;
} n = { .s = NO_SOCK };
static char text[80], own[64];

const char *net_text(void) { return text; }
int net_is_host(void) { return n.is_host; }
NetRules net_rules(void) { return n.rules; }
const char *net_other(void) { return n.other; }
int net_ping(void) { return (int)(n.ping + 0.5); }
int net_delay(void) { return n.delay; }
const char *net_own_address(void) { return own; }

/* ---- packets ---- */
typedef struct { uint8_t b[MOST]; int n, at, bad; } Packet;
static void put(Packet *p, uint64_t v, int bytes) { while (bytes--) { p->b[p->n++] = (uint8_t)v; v >>= 8; } }
static uint64_t get(Packet *p, int bytes)
{
    uint64_t v = 0;
    if (p->at + bytes > p->n) { p->bad = 1; return 0; }
    for (int i = 0; i < bytes; i++) v |= (uint64_t)p->b[p->at++] << i * 8;
    return v;
}
static void put_text(Packet *p, const char *s, int size) { for (int i = 0; i < size; i++) put(p, *s ? (uint8_t)*s++ : 0, 1); }
/* only what can be shown */
static void clean(char *s)
{
    char *to = s;
    for (; *s; s++) if (*s >= ' ' && *s < 127) *to++ = *s;
    *to = 0;
}
static void get_text(Packet *p, char *s, int size)
{
    for (int i = 0; i < size; i++) s[i] = (char)get(p, 1);
    s[size - 1] = 0;
    clean(s);
}

static Packet new_packet(int type, uint64_t session)
{
    Packet p = { .n = 0 };
    put(&p, MAGIC, 4); put(&p, PROTOCOL, 1); put(&p, type, 1); put(&p, session, 8);
    return p;
}
static void send_to(const Packet *p, const struct sockaddr_storage *to, socklen_t size)
{
    sendto(n.s, (const char *)p->b, p->n, 0, (const struct sockaddr *)to, size);
}
static void send_it(const Packet *p) { send_to(p, &n.to, n.to_size); }

/* ---- beginning ---- */
static uint64_t some_number(void)
{
    static uint64_t v;
    v = (v ^ SDL_GetPerformanceCounter() ^ (uint64_t)(uintptr_t)&v << 20) * 6364136223846793005ull + 1442695040888963407ull;
    v ^= v >> 29;
    return v ? v : 1;
}

static void find_own(void)
{
    /* where a packet to somewhere else would leave from. None is sent */
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(9) };
    socklen_t size = sizeof a;
    own[0] = 0;
    const sock_t s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s == NO_SOCK) return;
    inet_pton(AF_INET, "192.0.2.1", &a.sin_addr);
    if (!connect(s, (struct sockaddr *)&a, sizeof a) && !getsockname(s, (struct sockaddr *)&a, &size))
        inet_ntop(AF_INET, &a.sin_addr, own, sizeof own);
    sock_close(s);
}

/* IPv6 and IPv4 with one socket. Where there is no IPv6, IPv4 */
static int is_v4;
static int open_socket(int port)
{
    sock_start();
    for (is_v4 = 0; is_v4 < 2; is_v4++) {
        n.s = socket(is_v4 ? AF_INET : AF_INET6, SOCK_DGRAM, 0);
        if (n.s == NO_SOCK) continue;
        int no = 0;
        if (!is_v4) setsockopt(n.s, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&no, sizeof no);
        struct sockaddr_in6 six = { .sin6_family = AF_INET6, .sin6_port = htons((uint16_t)port) };
        struct sockaddr_in four = { .sin_family = AF_INET, .sin_port = htons((uint16_t)port) };
        if (!bind(n.s, is_v4 ? (struct sockaddr *)&four : (struct sockaddr *)&six, is_v4 ? sizeof four : sizeof six)) {
            sock_no_wait(n.s);
            return 1;
        }
        sock_close(n.s);
        n.s = NO_SOCK;
    }
    return 0;
}

static void begin(uint64_t version, const char *name)
{
    net_leave();
    memset(&n, 0, sizeof n);
    n.s = NO_SOCK;
    n.version = version;
    n.began = n.heard = SDL_GetTicks();
    snprintf(n.name, sizeof n.name, "%s", *name ? name : "PLAYER");
    text[0] = 0;
}

int net_host(uint64_t version, const char *name, NetRules rules)
{
    begin(version, name);
    n.is_host = 1;
    n.rules = rules;
    n.rules.seed = (uint32_t)some_number();
    if (!open_socket(NET_PORT)) { snprintf(text, sizeof text, "PORT %d IS IN USE", NET_PORT); return 0; }
    find_own();
    n.state = NET_HOSTS;
    snprintf(text, sizeof text, "WAITING FOR A PLAYER");
    return 1;
}

/* name, 1.2.3.4, 1.2.3.4:5, an IPv6 one, or [it]:5 */
static int look_up(const char *address)
{
    char name[NET_ADDRESS], port[8];
    snprintf(name, sizeof name, "%s", address);
    snprintf(port, sizeof port, "%d", NET_PORT);
    char *colon = strrchr(name, ':'), *from = name;
    if (name[0] == '[') {
        char *end = strchr(name, ']');
        if (!end) return 0;
        colon = end[1] == ':' ? end + 1 : NULL;
        *end = 0;
        from++;
    } else if (colon && strchr(name, ':') != colon) colon = NULL;
    if (colon) { snprintf(port, sizeof port, "%s", colon + 1); *colon = 0; }
    struct addrinfo want = { .ai_family = is_v4 ? AF_INET : AF_UNSPEC, .ai_socktype = SOCK_DGRAM }, *all;
    if (!*from || getaddrinfo(from, port, &want, &all)) return 0;
    const struct addrinfo *use = all;
    for (const struct addrinfo *a = all; a; a = a->ai_next) if (a->ai_family == AF_INET) { use = a; break; }
    if (use->ai_family == AF_INET && !is_v4) {          /* as IPv6 writes it: ::ffff:1.2.3.4 */
        const struct sockaddr_in *four = (const struct sockaddr_in *)use->ai_addr;
        struct sockaddr_in6 six = { .sin6_family = AF_INET6, .sin6_port = four->sin_port };
        six.sin6_addr.s6_addr[10] = six.sin6_addr.s6_addr[11] = 0xFF;
        memcpy(&six.sin6_addr.s6_addr[12], &four->sin_addr, 4);
        memcpy(&n.to, &six, n.to_size = sizeof six);
    } else memcpy(&n.to, use->ai_addr, n.to_size = (socklen_t)use->ai_addrlen);
    freeaddrinfo(all);
    return 1;
}

int net_join(uint64_t version, const char *name, const char *address, int two)
{
    begin(version, name);
    n.two = two;
    if (!open_socket(0)) { snprintf(text, sizeof text, "NO NETWORK"); return 0; }
    if (!look_up(address)) {
        snprintf(text, sizeof text, "NO SUCH ADDRESS");
        sock_close(n.s);
        n.s = NO_SOCK;
        return 0;
    }
    n.nonce = some_number();
    n.state = NET_JOINS;
    snprintf(text, sizeof text, "CONNECTING");
    return 1;
}

static void end(const char *why)
{
    if (n.s != NO_SOCK) sock_close(n.s);
    n.s = NO_SOCK;
    n.state = NET_OFF;
    snprintf(text, sizeof text, "%s", why);
}

void net_leave(void)
{
    if (n.s == NO_SOCK) return;
    if (n.state == NET_PLAYS) { Packet p = new_packet(BYE, n.session); put(&p, n.differs, 1); for (int i = 0; i < 4; i++) send_it(&p); }
    end("");
}

/* ---- playing ---- */
static void play(void)
{
    n.state = NET_PLAYS;
    n.next = n.theirs_next = (uint32_t)n.delay; /* nothing is pressed in the first frames */
    n.has = n.next;
    n.heard = n.their_at = SDL_GetTicks();
    snprintf(text, sizeof text, "PLAYING WITH %s", n.other);
}

static void send_input(void)
{
    Packet p = new_packet(PLAYED, n.session);
    const uint32_t count = n.next - n.has < SEND_MOST ? n.next - n.has : SEND_MOST;
    const uint32_t h = (n.hashes - 1) % 8;
    put(&p, n.next - (uint32_t)n.delay, 4);     /* the frame it is at */
    put(&p, n.theirs_next, 4);
    put(&p, n.hash_at[h], 4); put(&p, n.hash[h], 8);
    put(&p, n.has, 4); put(&p, count, 1);
    for (uint32_t i = 0; i < count; i++) {
        const NetInput *in = &n.mine[(n.has + i) % RING];
        put(&p, in->what, 1); put(&p, in->six, 1); put(&p, in->more, 1); put(&p, in->raw[0], 1); put(&p, in->raw[1], 1);
    }
    send_it(&p);
    n.sent = SDL_GetTicks();
}

void net_put(uint32_t frame, NetInput in)
{
    if (frame != n.next || n.next - n.has >= RING - 1) return;
    n.mine[n.next++ % RING] = in;
    send_input();
}

int net_get(uint32_t frame, NetInput *in)
{
    if (frame < (uint32_t)n.delay) { memset(in, 0, sizeof *in); return 1; }
    if ((int32_t)(n.theirs_next - frame) <= 0) return 0;
    *in = n.theirs[frame % RING];
    return 1;
}

uint32_t net_has(void) { return n.theirs_next; }

int net_silent(void) { return (int)(SDL_GetTicks() - n.heard); }

double net_ahead(uint32_t frame)
{
    return (double)(int32_t)(frame - n.their_frame) - ((SDL_GetTicks() - n.their_at) + n.ping / 2) * 70.09 / 1000;
}

static void compare(void)
{
    for (int i = 0; i < 8; i++) if (n.their_hash_at && n.hash_at[i] == n.their_hash_at && n.hash[i] != n.their_hash) n.differs = 1;
}
int net_same(uint32_t frame, uint64_t hash)
{
    n.hash_at[n.hashes % 8] = frame;
    n.hash[n.hashes++ % 8] = hash;
    compare();
    return !n.differs;
}

static void take_input(Packet *p)
{
    const uint32_t frame = (uint32_t)get(p, 4), has = (uint32_t)get(p, 4), hash_at = (uint32_t)get(p, 4);
    const uint64_t hash = get(p, 8);
    const uint32_t first = (uint32_t)get(p, 4), count = (uint32_t)get(p, 1);
    if (p->bad || p->at + (int)count * 5 > p->n) return;
    if ((int32_t)(frame - n.their_frame) > 0) { n.their_frame = frame; n.their_at = SDL_GetTicks(); }
    if ((int32_t)(has - n.has) > 0 && (int32_t)(n.next - has) >= 0) n.has = has;
    if (hash_at) { n.their_hash_at = hash_at; n.their_hash = hash; compare(); }
    for (uint32_t i = 0; i < count; i++) {
        NetInput in;
        in.what = (uint8_t)get(p, 1); in.six = (uint8_t)get(p, 1); in.more = (uint8_t)get(p, 1);
        in.raw[0] = (uint8_t)get(p, 1); in.raw[1] = (uint8_t)get(p, 1);
        /* the next one only, and no more than there is room for */
        if (first + i == n.theirs_next && (int32_t)(n.theirs_next - n.next) < RING / 2) n.theirs[n.theirs_next++ % RING] = in;
    }
}

/* ---- chat: each line is sent until he says he has it, one after the other ---- */
void net_say(const char *s)
{
    if (n.state != NET_PLAYS || n.say_next - n.say_first >= 8) return;
    snprintf(n.say[n.say_next++ % 8], NET_TEXT, "%s", s);
    n.say_sent = 0;
}
static void send_say(void)
{
    if (n.say_first == n.say_next || (n.say_sent && SDL_GetTicks() - n.say_sent < 200)) return;
    Packet p = new_packet(SAY, n.session);
    put(&p, n.say_first, 4);
    put_text(&p, n.say[n.say_first % 8], NET_TEXT);
    send_it(&p);
    n.say_sent = SDL_GetTicks();
}
static void take_say(Packet *p)
{
    char s[NET_TEXT];
    const uint32_t which = (uint32_t)get(p, 4);
    get_text(p, s, sizeof s);
    if (p->bad || (int32_t)(which - n.heard_next) > 0) return;
    if (which == n.heard_next) {
        if (n.in_n == 8) return;        /* he will send it again */
        n.heard_next++;
        snprintf(n.inbox[n.in_n++], NET_TEXT, "%s", s);
    }
    Packet said = new_packet(SAID, n.session);
    put(&said, which, 4);
    send_it(&said);
}
int net_heard(char *s, int most)
{
    if (!n.in_n) return 0;
    snprintf(s, most, "%s", n.inbox[0]);
    memmove(n.inbox, n.inbox + 1, --n.in_n * sizeof *n.inbox);
    return 1;
}

/* ---- what comes ---- */
static void put_rules(Packet *p, NetRules r)
{
    put(p, r.card, 1); put(p, r.six, 1); put(p, r.bosses, 1); put(p, r.stop, 1); put(p, r.same, 1);
    put(p, r.limit, 1); put(p, r.two[0], 1); put(p, r.two[1], 1); put(p, r.seed, 4);
}
static NetRules get_rules(Packet *p)
{
    NetRules r;
    r.card = (uint8_t)get(p, 1); r.six = get(p, 1) != 0; r.bosses = get(p, 1) != 0; r.stop = get(p, 1) != 0; r.same = get(p, 1) != 0;
    r.limit = get(p, 1) ? 0xFF : 0; r.two[0] = get(p, 1) != 0; r.two[1] = get(p, 1) != 0; r.seed = (uint32_t)get(p, 4);
    return r;
}

static void say_no(int why, uint64_t nonce, const struct sockaddr_storage *to, socklen_t size)
{
    Packet p = new_packet(NO, 0);
    put(&p, nonce, 8); put(&p, why, 1);
    send_to(&p, to, size);
}

static void timed(double ms) { n.ping = n.pings++ ? n.ping + (ms - n.ping) / (n.pings < 8 ? n.pings : 8) : ms; }

static void take_hello(Packet *p, const struct sockaddr_storage *from, socklen_t size)
{
    char name[NET_NAME];
    const uint64_t nonce = get(p, 8), version = get(p, 8);
    get_text(p, name, sizeof name);
    const int two = get(p, 1) != 0;
    if (p->bad || p->n < HELLO_SIZE) return;
    if (version != n.version) { say_no(NO_VERSION, nonce, from, size); snprintf(text, sizeof text, "ONE WITH ANOTHER VERSION TRIED"); return; }
    if (n.state == NET_PLAYS) { if (nonce != n.nonce) say_no(NO_ROOM, nonce, from, size); return; }
    if (nonce != n.nonce) { n.nonce = nonce; n.session = some_number(); }
    n.to = *from; n.to_size = size;
    n.rules.two[1] = (uint8_t)two;
    snprintf(n.other, sizeof n.other, "%s", *name ? name : "PLAYER");
    Packet w = new_packet(WELCOME, n.session);
    put(&w, nonce, 8); put_text(&w, n.name, NET_NAME);
    send_it(&w);
}

static void take(Packet *p, const struct sockaddr_storage *from, socklen_t size)
{
    if (get(p, 4) != MAGIC) return;
    const int protocol = (int)get(p, 1), type = (int)get(p, 1);
    const uint64_t session = get(p, 8);
    if (p->bad) return;
    if (n.is_host && type == HELLO) {
        if (protocol != PROTOCOL) { say_no(NO_VERSION, get(p, 8), from, size); return; }
        take_hello(p, from, size);
        return;
    }
    if (size != n.to_size || !same_address(from, &n.to)) return;
    if (!n.is_host && n.state == NET_JOINS && !n.met && (type == WELCOME || type == NO)) {
        if (get(p, 8) != n.nonce) return;
        if (type == NO) { end(get(p, 1) == NO_ROOM ? "THEY ARE PLAYING ALREADY" : "THEIR VERSION IS ANOTHER ONE"); return; }
        get_text(p, n.other, sizeof n.other);
        if (p->bad) return;
        n.session = session;
        n.met = 1;
        n.sent = 0;
        n.heard = SDL_GetTicks();
        return;
    }
    if (!n.session || session != n.session || protocol != PROTOCOL) return;
    n.heard = SDL_GetTicks();
    switch (type) {
    case PING: { Packet a = new_packet(PONG, n.session); put(&a, get(p, 4), 4); send_it(&a); break; }
    case PONG: { const uint32_t ms = SDL_GetTicks() - (uint32_t)get(p, 4); if (!p->bad && ms < GIVE_UP) timed(ms); break; }
    case READY: {
        const uint32_t ms = (uint32_t)get(p, 2);
        if (!n.is_host || p->bad) return;
        if (n.state == NET_HOSTS) {
            n.ping = ms;
            /* the way there and some for the times it takes longer, in frames, without what can be guessed */
            n.delay = (int)((ms / 2.0 + ms / 8.0 + 8) * 70.09 / 1000) + 2 - (NET_GUESS - 2);
            if (n.delay < DELAY_LEAST) n.delay = DELAY_LEAST;
            if (n.delay > 24) n.delay = 24;
            play();
        }
        Packet s = new_packet(START, n.session);
        put(&s, n.delay, 1); put_rules(&s, n.rules);
        send_it(&s);
        break; }
    case START: {
        const int delay = (int)get(p, 1);
        const NetRules r = get_rules(p);
        if (n.is_host || n.state != NET_JOINS || p->bad || delay < 1 || delay > 24) return;
        n.delay = delay;
        n.rules = r;
        play();
        break; }
    case PLAYED: if (n.state == NET_PLAYS) take_input(p); break;
    case SAY: if (n.state == NET_PLAYS) take_say(p); break;
    case SAID: if (get(p, 4) == n.say_first && n.say_first != n.say_next && !p->bad) { n.say_first++; n.say_sent = 0; } break;
    case BYE: if (n.state == NET_PLAYS) { char s[40]; snprintf(s, sizeof s, "%s LEFT", n.other); end(get(p, 1) ? NET_DIFFERS : s); } break;
    }
}

int net_poll(void)
{
    if (n.s == NO_SOCK) return NET_OFF;
    for (int i = 0; i < 200 && n.s != NO_SOCK; i++) {
        Packet p = { .n = 0 };
        struct sockaddr_storage from;
        memset(&from, 0, sizeof from);
        socklen_t size = sizeof from;
        p.n = (int)recvfrom(n.s, (char *)p.b, sizeof p.b, 0, (struct sockaddr *)&from, &size);
        if (p.n < 0 && !sock_was_reset()) break;
        if (p.n >= HEAD) take(&p, &from, size);
    }
    if (n.s == NO_SOCK) return NET_OFF;
    const uint32_t now = SDL_GetTicks();
    static uint32_t pinged;
    if (n.state == NET_JOINS) {
        if (now - n.heard > GIVE_UP) { end(n.met ? "THE OTHER DOES NOT ANSWER" : "NOBODY ANSWERS THERE"); return NET_OFF; }
        if (!n.met && (!n.sent || now - n.sent >= 250)) {
            Packet p = new_packet(HELLO, 0);
            put(&p, n.nonce, 8); put(&p, n.version, 8); put_text(&p, n.name, NET_NAME); put(&p, n.two, 1);
            while (p.n < HELLO_SIZE) put(&p, 0, 1);
            send_it(&p);
            n.sent = now;
        } else if (n.met && (!n.sent || now - n.sent >= 60)) {
            Packet p = new_packet(n.pings < PINGS ? PING : READY, n.session);
            if (n.pings < PINGS) put(&p, now, 4); else put(&p, (uint32_t)(n.ping + 0.5), 2);
            send_it(&p);
            n.sent = now;
        }
    } else if (n.state == NET_PLAYS) {
        if (now - n.heard > GIVE_UP) { end("THE CONNECTION WAS LOST"); return NET_OFF; }
        if (now - n.sent >= 30) send_input();   /* it waits: what he lacks may be lost */
        if (now - pinged >= 1000) { Packet p = new_packet(PING, n.session); put(&p, now, 4); send_it(&p); pinged = now; }
        send_say();
    }
    return n.state;
}
