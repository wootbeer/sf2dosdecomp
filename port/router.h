/* router.h - asks the router to let the other player's packets in (router.c). By UPnP, to the router in this network
 * and to nobody else. Many have it off: then the player has to set it himself */
#ifndef PORT_ROUTER_H
#define PORT_ROUTER_H
void router_open(int port, const char *own_address);    /* in the background */
void router_close(void);                /* take it back. It waits a few seconds at most */
/* 0: still asking, 1: it did, 2: it did, but there is another router behind it, -1: it did not. address: this network's
 * in the internet, or "" */
int router_state(char *address, int most);
#endif
