/* resume.h - an extra: going on with a saved fight (port/state.c), or back in one (port/rewind.c). States are taken where
 * the fight's loop begins a frame (round_play), as all of the game is in the virtual PC there. To go on, the PC is put
 * back and game_run is called with resume.now set: each function goes straight to the next, down to that loop */
#ifndef GAME_RESUME_H
#define GAME_RESUME_H
#include <stdint.h>

typedef struct {
    uint8_t now;                        /* the PC was put back: on to its fight */
    uint8_t same_song;                  /* its music goes on where it was, and does not begin again */
    void (*frame)(void);                /* told when a frame of a fight begins, or NULL. Not in demos and bonus stages */
} Resume;
extern Resume resume;
void game_run(void);
#endif
