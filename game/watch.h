/* watch.h - tells the port what the game draws, for its extras. NULL in the rig: the game never waits
 * for it or is changed by it */
#ifndef GAME_WATCH_H
#define GAME_WATCH_H
#include <stdint.h>

enum {
    WATCH_STAGE,                        /* a frame of a stage begins: a, b: how far it is scrolled */
    WATCH_TEXTS,                        /* the stage is drawn. The texts and the health bars are next */
    WATCH_OBJECTS,                      /* the objects are next. What is in the picture is behind them */
    WATCH_OBJECT,                       /* the object a is next */
    WATCH_SPRITE,                       /* a sprite, a wide, b high, goes to c, d. Its pixels are at segment e: sprite f, with g added to its colours, turned as h says */
    WATCH_OBJECTS_END,
    WATCH_PIXELS,                       /* pixels go to offset a, from segment b, offset c: d wide, e high, f left out after each row. g: 0 is clear */
    WATCH_BOX,                          /* a box at offset a, b wide, c high, in the two colours d */
    WATCH_HIT,                          /* player a (0 or 1) lost b health, and has c left */
    WATCH_TYPING,                       /* a: 1 a name or an answer is typed, 0 it is done */
    WATCH_SONG,                         /* the song a plays, FFFFh: none. b: a round begins at this stage, or FFFFh */
    WATCH_SHOW                          /* the picture is shown */
};
extern void (*game_watch)(int what, const uint16_t *v);         /* v: a, b, c and so on */
/* an extra: the player's own pictures (port/pictures.c). NULL in the rig. Each gives what to use in place of a resource, or NULL.
 * game_own: `size` bytes, as many as it has. game_own_sprite: a byte for each pixel, 0 to 15 */
extern const uint8_t *(*game_own)(uint16_t res, uint32_t *size), *(*game_own_sprite)(uint16_t res);
#define WATCH(what, ...) do { if (game_watch) game_watch(what, (const uint16_t[8]){ __VA_ARGS__ }); } while (0)
#endif
