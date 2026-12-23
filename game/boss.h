/* boss.h - an extra: Balrog, Vega, Sagat and M. Bison can be chosen. The game has them only for the computer:
 * no moves for the buttons, no special moves for the controls, no small faces and no endings. Those are
 * here. While boss.wanted is 0, as in the rig, the game is as it was */
#ifndef GAME_BOSS_H
#define GAME_BOSS_H
#include <stdint.h>
#include "names.h"

typedef struct {
    uint8_t wanted;                     /* input: for the next choice of fighters */
    uint8_t on;                         /* the game's: they can be chosen now */
} Boss;
extern Boss boss;

#define IS_BOSS(f) ((f) >= BALROG && (f) <= M_BISON)
enum { BOSS_LIGHT, BOSS_MEDIUM, BOSS_HEAVY };

/* fighter f's move for a button. state: P_STATE. near: a direction is held and the other can be thrown */
uint8_t boss_move(uint8_t f, int state, int kick, int strength, int near);
/* the special move just done on player n's controls, or 0 */
uint8_t boss_special(uint8_t f, int n);
/* how much a move counts, as entry 0Ah of the others' tables has it. In that table all of theirs are 0Ah */
uint8_t boss_damage(uint8_t f, uint8_t move);

extern uint16_t boss_results[2][4 * 4]; /* bou.c: their rows of the table of results */

void boss_faces_make(void);             /* the small faces, from the large ones */
extern int boss_faces_made;
void boss_again(void);                  /* the PC was turned off */
void boss_face_draw(uint8_t f, int grey, int x, int y);
void boss_ending(uint8_t f);
#endif
