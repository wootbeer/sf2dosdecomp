/* stack.h - the game on a stack of its own (stack.c), so that it can rest in the middle of its C functions, and all it
 * has there can be kept and put back */
#ifndef PORT_STACK_H
#define PORT_STACK_H
#include <stddef.h>

extern const int stack_there;           /* 0: not on this kind of processor */
void stack_begin(void (*fn)(void));     /* fn runs there from the first stack_go. It must never return */
void stack_go(void);                    /* run it until it rests */
void stack_rest(void);                  /* from there: back to who said go, until the next */
/* while it rests: what of it is in use. It can only be put back where it was, so what points into it stays right */
size_t stack_used(void);
void stack_keep(void *to);
void stack_put(const void *from, size_t used);
#endif
