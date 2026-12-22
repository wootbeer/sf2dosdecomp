/* sel.h - only for sel.c and the checks of it */
#ifndef GAME_SEL_H
#define GAME_SEL_H
#include "gme.h"

/* a player's cursor on the small faces */
typedef struct __attribute__((packed, may_alias)) {
    uint8_t fighter;
    uint8_t at;                         /* the place, or NOWHERE */
    uint8_t drawn;                      /* the place whose large face is there now */
    uint8_t picks;                      /* FFh, then 0: chosen */
} Cursor;
#define cursor_1 ((Cursor *)&V8(0x4523))
#define cursor_2 ((Cursor *)&V8(0x4527))
#define cursor_of(player) ((player) ? cursor_2 : cursor_1)
enum { NOWHERE = 0xFF };

/* a player's large face, on the left or the right */
void large_face(int player), large_face_label(int player);
void large_faces(void), faces_colours(void), faces_free(void), faces_grab(void);
void face_grab(uint16_t x, uint16_t *block);
uint16_t small_faces_x(void), small_faces_y(void);
void small_faces_draw(void), small_face_draw(uint8_t place, int coloured);
uint8_t cursor_moved(uint8_t place, uint8_t directions);
void cursor_run(Object *o), cursor_add(int player, uint8_t place, uint16_t sprite);
void cursors_begin(const Match *m);
int cursor_choice(int player, uint8_t pressed, uint8_t *fighter);
int select_choices(uint8_t pressed, Match *m);
void select_opponent(Match *m);
int select_stage(Match *m);
uint8_t pick_level(int player);
void pick_stage(uint8_t directions);
void level_bar(uint8_t level, uint16_t x), level_bars(void);
void map_draw(void), flags_draw(void);
void flag_middle(uint8_t fighter, uint16_t *x, uint16_t *y);
void mark_add(uint8_t fighter, uint16_t sprite);
void plane_run(Object *o), plane_fly(uint8_t from, uint8_t to);
#endif
