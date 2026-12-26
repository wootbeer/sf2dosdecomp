/* port.h - what the parts of the port share: main.c, show.c, input.c and online.c */
#ifndef PORT_PORT_H
#define PORT_PORT_H
#include <SDL.h>

#define TITLE "Street Fighter II"
#define VERSION "0.1.0"                 /* the Android app takes it from here */

extern SDL_Window *window;
extern SDL_Renderer *renderer;
extern int online;                      /* this is a game that two PCs play */
extern int set_up;                      /* the game has read its options */
#define CONFIG_SIZE 0x2F                /* of CONFIG.SF2 */

/* leave whatever the game is doing, for run() in main.c */
enum { RUN, QUIT, EXITED, GO_ON, SESSION, ALONE };
_Noreturn void leave(int why);
_Noreturn void stop(const char *text);  /* show an error and end */

void take_events(void);
void rules(void);                       /* tell the game which extras are on */
void fights(void);                      /* save or load a fight, if the menu asked for it */
void on_frame(void);
#endif
