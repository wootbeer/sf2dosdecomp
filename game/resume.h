/* resume.h - an extra: going on with a saved fight (port/state.c), or going back in one (port/rewind.c). A state is
 * taken where the fight's loop begins a frame (round_play): there, all of the game is in the virtual PC and nothing in
 * the C functions around it. To go on with one, the PC is put back and game_run is called with resume.now set: each
 * function on the way then goes straight to the next, down to that loop. While resume.now is 0, as in the original,
 * the game is as it was */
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
