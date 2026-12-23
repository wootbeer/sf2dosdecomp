/* net.h - two PCs that play together, straight to each other by UDP (net.c). Both run the whole game, from the same
 * start and with the same input at the same frame, so only what the players press is sent. What the other pressed comes
 * late: until then main.c guesses it */
#ifndef PORT_NET_H
#define PORT_NET_H
#include <stdint.h>

#define NET_PORT 47200
#define NET_NAME 11                     /* with its 0 */
#define NET_TEXT 39
#define NET_ADDRESS 64
#define NET_DIFFERS "THE GAMES ARE NOT THE SAME ANY MORE"

typedef struct { uint8_t what, six, more, raw[2]; } NetInput;   /* what a player does in a display frame: see main.c */
/* how the game is set for both. two: a player has a button for punch and one for kick. seed: for its random numbers */
typedef struct { uint8_t card, six, bosses, stop, same, limit, two[2]; uint32_t seed; } NetRules;

enum { NET_OFF, NET_HOSTS, NET_JOINS, NET_PLAYS };
/* version: a hash of the game's files and code, which must be the same for both. name: of this player. The rules are the
 * host's, but for two[1], which is the other's. 0: it could not begin, see net_text */
int net_host(uint64_t version, const char *name, NetRules rules);
int net_join(uint64_t version, const char *name, const char *address, int two);
void net_leave(void);                   /* and tell the other */
/* call it at each display frame, and while waiting. It gives the state. From NET_PLAYS on, both begin the game */
int net_poll(void);
const char *net_text(void);             /* how it goes, or why it ended */
int net_is_host(void);
NetRules net_rules(void);
const char *net_other(void);            /* the other player's name */
int net_ping(void);                     /* ms, there and back */

#define NET_GUESS 16                    /* frames: no more than this are played on a guess */
/* frames count from 0. What this player does counts net_delay() frames later. That is little, and more only if NET_GUESS is
 * not enough */
int net_delay(void);
void net_put(uint32_t frame, NetInput in);
int net_get(uint32_t frame, NetInput *in);      /* the other's. 0: not here yet */
uint32_t net_has(void);                 /* the first frame whose input of the other is not here yet */
int net_silent(void);                   /* ms since anything came */
double net_ahead(uint32_t frame);       /* how many frames the other is behind this one */
/* a hash of the PC at a frame that is no guess. 0: the other had a different one, so the games are not the same any more */
int net_same(uint32_t frame, uint64_t hash);

void net_say(const char *text);
int net_heard(char *text, int most);    /* something the other said: 1, and it is taken */
const char *net_own_address(void);      /* in the local network */
#endif
