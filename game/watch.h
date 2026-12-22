/* watch.h - tells the port what the game draws, for its extras. NULL in the rig: the game never waits
 * for it or is changed by it */
#ifndef GAME_WATCH_H
#define GAME_WATCH_H
#include <stdint.h>

enum {
    WATCH_STAGE,                        /* a frame of a stage begins: a, b: how far it is scrolled */
    WATCH_OBJECTS,                      /* the objects are next. What is in the picture is behind them */
    WATCH_OBJECT,                       /* the object a is next */
    WATCH_SPRITE,                       /* a sprite, a wide, b high, a byte a pixel from es:0, goes to cx, dx */
    WATCH_OBJECTS_END,
    WATCH_PIXELS,                       /* pixels from es:si, a wide, b high, c left out after each row, go to offset ax. d: 0 is clear */
    WATCH_BOX,                          /* a box at offset a, b wide, c high, in the two colours d */
    WATCH_HIT,                          /* player a (0 or 1) lost b health, and has c left */
    WATCH_TYPING,                       /* a: 1 a name or an answer is typed, 0 it is done */
    WATCH_SHOW                          /* the picture is shown */
};
extern void (*game_watch)(int what, uint16_t a, uint16_t b, uint16_t c, uint16_t d);
#define WATCH(...) do { if (game_watch) game_watch(__VA_ARGS__); } while (0)
#endif
