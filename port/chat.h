/* chat.h - what two players online say to each other (chat.c) */
#ifndef PORT_CHAT_H
#define PORT_CHAT_H
#include <SDL.h>

/* typing a line, for the chat and the menu. 1: the event was for it. ends: 1 with Enter, -1 with Esc */
int type_event(const SDL_Event *e, char *text, int size, int *ends);

extern int chat_open;                   /* a line is typed */
void chat_begin(void);
void chat_event(const SDL_Event *e);
void chat_line(const char *who, const char *text);
int chat_changed(void);                 /* at each frame: 1 if it looks different now */
void chat_clear(void);
void chat_draw(SDL_Renderer *r, SDL_Rect picture);
#endif
