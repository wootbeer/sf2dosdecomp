/* sockets.h - what Windows and the others call differently, for net.c and router.c */
#ifndef PORT_SOCKETS_H
#define PORT_SOCKETS_H
#include <stdint.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
#define NO_SOCK INVALID_SOCKET
static inline void sock_start(void) { static int on; WSADATA d; if (!on) on = !WSAStartup(MAKEWORD(2, 2), &d); }
#define MSG_NOSIGNAL 0
static inline void sock_close(sock_t s) { closesocket(s); }
static inline void sock_no_wait(sock_t s) { u_long yes = 1; ioctlsocket(s, FIONBIO, &yes); }
static inline void sock_timeout(sock_t s, int ms) { DWORD t = (DWORD)ms; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&t, sizeof t); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&t, sizeof t); }
/* nobody was at the port of an earlier packet, or this one is too long: go on with the next */
static inline int sock_was_reset(void) { const int e = WSAGetLastError(); return e == WSAECONNRESET || e == WSAENETRESET || e == WSAEMSGSIZE; }
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
typedef int sock_t;
#define NO_SOCK (-1)
static inline void sock_start(void) {}
static inline void sock_close(sock_t s) { close(s); }
static inline void sock_no_wait(sock_t s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
static inline void sock_timeout(sock_t s, int ms) { struct timeval t = { ms / 1000, ms % 1000 * 1000 }; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &t, sizeof t); }
#ifndef MSG_NOSIGNAL                     /* a Mac has none */
#define MSG_NOSIGNAL 0
#endif
static inline int sock_was_reset(void) { return errno == ECONNREFUSED || errno == EINTR; }
#endif

static inline int same_address(const struct sockaddr_storage *a, const struct sockaddr_storage *b)
{
    if (a->ss_family != b->ss_family) return 0;
    if (a->ss_family == AF_INET6) {
        const struct sockaddr_in6 *x = (const struct sockaddr_in6 *)a, *y = (const struct sockaddr_in6 *)b;
        return x->sin6_port == y->sin6_port && !memcmp(&x->sin6_addr, &y->sin6_addr, sizeof x->sin6_addr);
    }
    const struct sockaddr_in *x = (const struct sockaddr_in *)a, *y = (const struct sockaddr_in *)b;
    return x->sin_port == y->sin_port && x->sin_addr.s_addr == y->sin_addr.s_addr;
}
#endif
