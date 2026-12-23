/* router.c - opens a UDP port in the router by UPnP (router.h): find it with a search in the local network (SSDP), read
 * what it says about itself (XML), and ask its WANIPConnection service (SOAP) */
#include "router.h"
#include "sockets.h"
#include <SDL.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEXT_MOST 65536
typedef struct { char host[16], port[6], path[256]; } Url;

static struct {
    SDL_Thread *thread;
    SDL_atomic_t state, stop;
    int port;
    char own[64], outside[16];
    Url control;                        /* where its service takes orders */
    char service[128];
} r;

static uint32_t number(const char *ip) { struct in_addr a; return inet_pton(AF_INET, ip, &a) == 1 ? ntohl(a.s_addr) : 0; }
/* one that the internet does not know */
static int is_private(uint32_t a) { return a >> 24 == 10 || a >> 20 == 0xAC1 || a >> 16 == 0xC0A8 || a >> 22 == 0x191 || a >> 16 == 0xA9FE; }

/* http://1.2.3.4:5/path, with nothing in it that could end a line of a request */
static int read_url(const char *s, Url *u)
{
    int n = 0;
    memset(u, 0, sizeof *u);
    snprintf(u->port, sizeof u->port, "80");
    if (sscanf(s, "http://%15[0-9.]%n", u->host, &n) != 1) return 0;
    s += n;
    if (*s == ':') { if (sscanf(s, ":%5[0-9]%n", u->port, &n) != 1) return 0; s += n; }
    size_t i = 0;
    for (; *s > ' ' && *s < 127 && i + 1 < sizeof u->path; s++) u->path[i++] = *s;
    if (!i) u->path[0] = '/';
    return u->path[0] == '/' && !*s;
}

/* the answer's text, to be freed, or NULL */
static char *ask(const Url *u, const char *action, const char *body)
{
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons((uint16_t)atoi(u->port)) };
    char head[1024];
    if (inet_pton(AF_INET, u->host, &a.sin_addr) != 1) return NULL;
    const sock_t s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == NO_SOCK) return NULL;
    sock_timeout(s, 2000);
    int n = snprintf(head, sizeof head, "%s %s HTTP/1.0\r\nHost: %s:%s\r\nConnection: close\r\n", action ? "POST" : "GET", u->path, u->host, u->port);
    if (action) n += snprintf(head + n, sizeof head - n, "Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"%s#%s\"\r\nContent-Length: %d\r\n",
        r.service, action, (int)strlen(body));
    n += snprintf(head + n, sizeof head - n, "\r\n");
    char *text = malloc(TEXT_MOST);
    int got = 0;
    if (text && n < (int)sizeof head && !connect(s, (struct sockaddr *)&a, sizeof a) && send(s, head, n, MSG_NOSIGNAL) == n &&
        (!action || send(s, body, (int)strlen(body), MSG_NOSIGNAL) == (int)strlen(body))) {
        const uint32_t from = SDL_GetTicks();
        int k;
        while (got < TEXT_MOST - 1 && SDL_GetTicks() - from < 5000 && (k = (int)recv(s, text + got, TEXT_MOST - 1 - got, 0)) > 0) got += k;
    }
    sock_close(s);
    if (text) text[got] = 0;
    int status = 0;
    if (!text || sscanf(text, "HTTP/%*s %d", &status) != 1 || status != 200) { free(text); return NULL; }
    return text;
}

/* what is in <tag> after `from`, without the spaces around it. It gives where that ends */
static const char *inside(const char *from, const char *tag, char *to, size_t most)
{
    char open[40], close[40];
    snprintf(open, sizeof open, "<%s>", tag);
    snprintf(close, sizeof close, "</%s>", tag);
    const char *a = from ? strstr(from, open) : NULL, *b = a ? strstr(a, close) : NULL;
    if (!b) return NULL;
    const char *const end = b;
    for (a += strlen(open); a < b && isspace((unsigned char)*a); a++) {}
    while (b > a && isspace((unsigned char)b[-1])) b--;
    if ((size_t)(b - a) >= most) return NULL;
    memcpy(to, a, b - a);
    to[b - a] = 0;
    return end;
}

/* its service, from what it says about itself */
static int find_service(const Url *about)
{
    char *text = ask(about, NULL, NULL);
    static char service[4096];
    int found = 0;
    for (const char *p = text; !found && (p = inside(p, "service", service, sizeof service));) {
        char path[256], whole[300];
        if (!inside(service, "serviceType", r.service, sizeof r.service) || !inside(service, "controlURL", path, sizeof path)) continue;
        if (!strstr(r.service, ":WANIPConnection:") && !strstr(r.service, ":WANPPPConnection:")) continue;
        if (strpbrk(r.service, "\"<>&\r\n")) continue;
        if (!strncmp(path, "http://", 7)) snprintf(whole, sizeof whole, "%s", path);
        else snprintf(whole, sizeof whole, "http://%s:%s%s%s", about->host, about->port, *path == '/' ? "" : "/", path);
        found = read_url(whole, &r.control) && !strcmp(r.control.host, about->host);
    }
    free(text);
    return found;
}

static char *order(const char *action, const char *with)
{
    char body[1200];
    snprintf(body, sizeof body, "<?xml version=\"1.0\"?><s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
        "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body></s:Envelope>",
        action, r.service, with, action);
    return ask(&r.control, action, body);
}

static int map_port(const char *seconds)
{
    char with[512];
    snprintf(with, sizeof with, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>UDP</NewProtocol>"
        "<NewInternalPort>%d</NewInternalPort><NewInternalClient>%s</NewInternalClient><NewEnabled>1</NewEnabled>"
        "<NewPortMappingDescription>sf2dosdecomp</NewPortMappingDescription><NewLeaseDuration>%s</NewLeaseDuration>", r.port, r.port, r.own, seconds);
    char *answer = order("AddPortMapping", with);
    free(answer);
    return answer != NULL;
}

static int unmap_port(void)
{
    char with[200];
    snprintf(with, sizeof with, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>UDP</NewProtocol>", r.port);
    char *answer = order("DeletePortMapping", with);
    free(answer);
    return answer != NULL;
}

static int with_router(const Url *about)
{
    if (!find_service(about) || (!map_port("14400") && !map_port("0"))) return 0;       /* some know only 0: for ever */
    char *answer = order("GetExternalIPAddress", "");
    char ip[16];
    if (answer && inside(answer, "NewExternalIPAddress", ip, sizeof ip) && number(ip)) memcpy(r.outside, ip, sizeof ip);
    free(answer);
    return 1;
}

static int work(void *unused)
{
    static const char *const kinds[] = { "urn:schemas-upnp-org:device:InternetGatewayDevice:1", "urn:schemas-upnp-org:device:InternetGatewayDevice:2",
        "urn:schemas-upnp-org:service:WANIPConnection:1" };
    (void)unused;
    const sock_t s = socket(AF_INET, SOCK_DGRAM, 0);
    int found = 0;
    if (s != NO_SOCK) {
        struct sockaddr_in all = { .sin_family = AF_INET, .sin_port = htons(1900) };
        struct in_addr own;
        if (inet_pton(AF_INET, r.own, &own) == 1) setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, (const char *)&own, sizeof own);
        inet_pton(AF_INET, "239.255.255.250", &all.sin_addr);
        sock_timeout(s, 200);
        for (int i = 0; i < 3; i++) {
            char t[256];
            const int n = snprintf(t, sizeof t, "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: %s\r\n\r\n", kinds[i]);
            sendto(s, t, n, 0, (struct sockaddr *)&all, sizeof all);
        }
        char tried[4][16] = { "" };
        int tries = 0;
        for (const uint32_t from = SDL_GetTicks(); !found && tries < 4 && SDL_GetTicks() - from < 4000 && !SDL_AtomicGet(&r.stop);) {
            char t[2048], ip[16], where[300] = "";
            struct sockaddr_in a;
            socklen_t size = sizeof a;
            const int n = (int)recvfrom(s, t, sizeof t - 1, 0, (struct sockaddr *)&a, &size);
            if (n <= 0 || !inet_ntop(AF_INET, &a.sin_addr, ip, sizeof ip)) continue;
            t[n] = 0;
            for (char *line = strtok(t, "\r\n"); line; line = strtok(NULL, "\r\n"))
                if (!SDL_strncasecmp(line, "location:", 9)) sscanf(line + 9, " %299s", where);
            /* only one in this network, that tells about itself */
            Url about;
            if (!is_private(number(ip)) || !read_url(where, &about) || strcmp(about.host, ip)) continue;
            int again = 0;
            for (int i = 0; i < tries; i++) again |= !strcmp(tried[i], ip);
            if (again) continue;
            snprintf(tried[tries++], 16, "%s", ip);
            found = with_router(&about);
        }
        sock_close(s);
    }
    SDL_AtomicSet(&r.state, !found ? -1 : r.outside[0] && is_private(number(r.outside)) ? 2 : 1);
    return 0;
}

void router_open(int port, const char *own)
{
    router_close();
    sock_start();
    r.port = port;
    r.outside[0] = 0;
    snprintf(r.own, sizeof r.own, "%s", own);
    SDL_AtomicSet(&r.stop, 0);
    SDL_AtomicSet(&r.state, 0);
    r.thread = is_private(number(own)) ? SDL_CreateThread(work, "router", NULL) : NULL;
    if (!r.thread) SDL_AtomicSet(&r.state, -1);
}

void router_close(void)
{
    if (!r.thread) return;
    SDL_AtomicSet(&r.stop, 1);
    SDL_WaitThread(r.thread, NULL);
    r.thread = NULL;
    if (SDL_AtomicGet(&r.state) > 0) unmap_port();
    SDL_AtomicSet(&r.state, -1);
}

int router_state(char *address, int most)
{
    const int state = SDL_AtomicGet(&r.state);
    snprintf(address, most, "%s", state > 0 ? r.outside : "");
    return state;
}
