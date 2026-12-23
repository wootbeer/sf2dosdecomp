/* sel.c - choosing the fighters: the map, the faces and the plane, and the picture before a bout.
 *
 * One player chooses on a map, and the opponent is found. Two choose on a list, and then the stage and how good
 * each is. A place is one of the small faces: 0 to 7 the fighters, 8 to 11 the bosses */
#include "memory.h"
#include "sel.h"
#include "boss.h"
#include "cheat.h"

#define picks_stage V8(0x4516)          /* FFh: now the stage is chosen */
#define face_colours V8(0x4517)         /* FFh: the colours of the large faces have changed */
#define before_1 V8(0x4519)             /* the fighters of the last bout */
#define before_2 V8(0x4518)
#define choosers V8(0x451B)             /* who may choose: 1, 2 or both */
#define marked V8(0x451C)
#define opponent V8(0x451F)             /* the computer's place */
#define stage_picked V8(0x4520)         /* times 2 */
#define fighter_at(place) V8(0x44B4 + (place))
#define is_beaten(place) (V8(OPPONENTS_BEATEN + (place)) == 0xFF)
#define on_list (for_two == 0xFF)       /* two choose */
#define flag_sprite(f) V16(0x4448 + (f))
#define FLAG_FILES 0x4448
#define small_face(f) V16(0x4464 + (f)) /* resources */
#define small_face_grey(f) V16(0x447C + (f))
#define large_face_sprite(f) V16(LARGE_FACES + (f))
#define face_palette(f) V16(FACE_PALETTES + (f))
/* texts */
#define TEXT_1UP 0x4537
#define TEXT_2UP 0x453A
#define TEXT_SELECT 0x453D              /* PLAYER SELECT */
#define TEXT_STAGE 0x459A
/* routines of objects */
#define CURSOR_RUN 0x9185
#define MARK_RUN 0x8D9C                 /* it does nothing */
#define PLANE_RUN 0x8D20

enum { FACE = 32, LARGE_WIDE = 88, LARGE_HIGH = 112 };
enum { COLOURS_1 = 0x30, COLOURS_2 = 0x40, COLOURS_PLANE = 0x50, COLOURS_FLAG = 0x60, COLOURS_FLAG_GREY = 0x70 };

// @lift 893F near junk ax cx di es flags
void select_reset(void)
{
    for (int i = 0; i < 12; i++) V8(OPPONENTS_BEATEN + i) = 0;
    faces_open = 8;
}

/* ---- where the small faces are ---- */

/* with the bosses (boss.h) there are 12: in a third row, or, where the map leaves no room below, in two more
 * columns on the side of the other player's large face. The column and row of a place, and back */
static int bosses_beside(void) { return !on_list; }
static int left_of_faces(void) { return bosses_beside() && cursor_1->at == NOWHERE ? 2 : 0; }
static void place_to_grid(int place, int *column, int *row)
{
    *column = place % 4 + left_of_faces();
    *row = place / 4;
    if (place < 8 || !bosses_beside()) return;
    *column = place % 2 + (left_of_faces() ? 0 : 4);
    *row = (place - 8) / 2;
}
static int grid_to_place(int column, int row)
{
    for (int i = 0; i < 12; i++) {
        int c, r;
        place_to_grid(i, &c, &r);
        if (c == column && r == row) return i;
    }
    return -1;
}

uint16_t small_faces_x(void) { return 96; }
uint16_t small_faces_y(void) { return on_list ? 32 : 132; }

static uint16_t face_x(int place)
{
    int c, r;
    if (!boss.on) return small_faces_x() + V8(0x44CC + place * 2);
    place_to_grid(place, &c, &r);
    return small_faces_x() + (c - left_of_faces()) * FACE;
}

static uint16_t face_y(int place)
{
    int c, r;
    if (!boss.on) return small_faces_y() + V8(0x44CD + place * 2);
    place_to_grid(place, &c, &r);
    return small_faces_y() + r * FACE - (bosses_beside() ? 0 : 8);
}

/* ---- the small faces ---- */

static void draw_face(int place, int grey)
{
    const uint8_t f = fighter_at(place);
    if (boss.on && IS_BOSS(f)) boss_face_draw(f, grey, face_x(place), face_y(place));
    else gfx_draw_res(grey ? small_face_grey(f) : small_face(f), face_x(place), face_y(place), FACE, FACE);
}

void small_faces_draw(void)
{
    for (int i = 0; i < (boss.on ? 12 : 8); i++)
        draw_face(i, goes_on == 0xFF && i == marked ? i != cursor_1->at && i != cursor_2->at : is_beaten(i));
}

/* one of them again. It is grey if he is beaten, but not where a cursor is */
void small_face_draw(uint8_t place, int coloured)
{
    if (place != NOWHERE) draw_face(place, !coloured && is_beaten(place));
}

/* ---- the cursors ---- */

/* the place next to one, in two rows of four */
uint8_t cursor_moved(uint8_t place, uint8_t directions)
{
    switch (directions) {
    case CTL_UP: return place >= 4 ? place - 4 : place;
    case CTL_DOWN: return place < 4 ? place + 4 : place;
    case CTL_LEFT: return place & 3 ? place - 1 : place;
    case CTL_RIGHT: return (place & 3) != 3 ? place + 1 : place;
    default: return place;
    }
}

/* the same with the bosses. It steps over the other player's cursor, if they may not have the same fighter */
static uint8_t cursor_moved_12(uint8_t place, uint8_t way, uint8_t others)
{
    int c, r;
    place_to_grid(place, &c, &r);
    const int dc = way == CTL_LEFT ? -1 : way == CTL_RIGHT, dr = way == CTL_UP ? -1 : way == CTL_DOWN;
    int to = grid_to_place(c + dc, r + dr);
    if (to == others && !SAME_FIGHTERS) to = grid_to_place(c + dc * 2, r + dr * 2);
    return to >= 0 ? to : place;
}

/* what the object of a cursor keeps */
#define its_cursor(o) (*(uint16_t *)(o)->own)

void cursor_run(Object *o)
{
    const int player = its_cursor(o) != address_of(cursor_1);
    Cursor *c = cursor_of(player), *other = cursor_of(!player);
    Controls *controls = controls_of(player);
    if (c->at == NOWHERE) { o->x = -320; o->y = -200; return; }
    if (opponent_chosen == 0xFF && c->picks == 0xFF) {
        const uint8_t now = controls->now;
        controls->state &= ~CTL_IS_NEW;
        if (now != controls->seen) {
            controls->seen = now;
            if (now & CTL_DIRECTIONS && !(now & CTL_BUTTON)) {
                const uint8_t way = now & CTL_DIRECTIONS;
                const uint8_t to = boss.on ? cursor_moved_12(c->at, way, other->at) : cursor_moved(c->at, way);
                if (SAME_FIGHTERS || to != other->at) c->at = to;
            }
        }
    }
    c->fighter = fighter_at(c->at);
    o->x = face_x(c->at);
    o->y = face_y(c->at) - 8;
}

void cursor_add(int player, uint8_t place, uint16_t sprite)
{
    Object *o = obj_add(CURSOR_RUN);
    Cursor *c = cursor_of(player);
    o->sprite = sprite;
    o->colours = 0x1010;
    its_cursor(o) = address_of(c);
    c->at = place;
    c->drawn = NOWHERE;
    c->picks = 0xFF;
    o->flags |= OBJ_SHOWN | OBJ_SMALL;
}

/* both, on the fighters of the last bout, or at the ends for those who play */
void cursors_begin(const Match *m)
{
    const int as_before = any_face == 0xFF || opponent_chosen != 0xFF;
    const uint8_t first_1 = m->players & PLAYER_ONE ? 0 : NOWHERE, first_2 = m->players & PLAYER_TWO ? 4 : NOWHERE;
    cursor_add(0, as_before && m->fighter_1 != NOBODY ? face_of(m->fighter_1) : first_1, SPR_PLAY1SEL);
    cursor_add(1, as_before && m->fighter_2 != NOBODY ? face_of(m->fighter_2) : first_2, SPR_PLAY2SEL);
}

/* ---- the large faces ---- */
#define behind_1 V16(0x43C2)            /* blocks: what is behind them */
#define behind_2 V16(0x43C4)
#define behind_of(player) (*((player) ? &behind_2 : &behind_1))
static uint16_t large_x(int player) { return player ? 232 : 0; }
static uint16_t large_y(void) { return on_list ? 0 : 88; }

/* keep what is behind the one at x (_selGrabBack) */
void face_grab(uint16_t x, uint16_t *block)
{
    Part part;
    *block = mem_alloc_evict(LARGE_WIDE * LARGE_HIGH);
    if (!*block) fatal(0x9098);         /* Out of memory */
    gfx_grab(mem_lock(*block), 0, x, large_y(), LARGE_WIDE, LARGE_HIGH, &part);
    mem_unlock(*block, CHANGED);
}

void faces_grab(void)
{
    uint16_t block;
    face_grab(large_x(0), &block); behind_1 = block;
    face_grab(large_x(1), &block); behind_2 = block;
}

void faces_free(void)
{
    mem_free(behind_1);
    mem_free(behind_2);
}

/* the face of a player's cursor and its name, if it has moved. The first looks the other way */
void large_face(int player)
{
    Cursor *c = cursor_of(player);
    if (c->at == NOWHERE || c->at == c->drawn) return;
    small_face_draw(c->drawn, 0);
    small_face_draw(c->at, 1);
    c->drawn = c->at;
    const uint8_t f = c->fighter = fighter_at(c->at), colours = player ? COLOURS_2 : COLOURS_1;
    gfx_draw_solid(mem_lock(behind_of(player)), 0, large_x(player), large_y(), LARGE_WIDE, LARGE_HIGH);
    mem_unlock(behind_of(player), CHANGED);
    pal_load(face_palette(f), colours, 16);
    face_colours = 0xFF;
    const int16_t y = on_list ? -24 : 88;
    sprite_draw(large_face_sprite(f), player ? 232 : -40, y, colours * 0x101, player ? 0 : OBJ_FLIP_X);
    font_text(fighter_name(f), (player ? 248 : 16) + name_x(f), y + (on_list ? 116 : 100), CLEAR | FONT_SMALL);
}

/* 1P or 2P, if he is there */
void large_face_label(int player)
{
    if (cursor_of(player)->at == NOWHERE) return;
    font_text(player ? TEXT_2UP : TEXT_1UP, player ? 280 : 24, 88, CLEAR | FONT_LARGE);
}

// @lift 8F68 near junk ax bx cx dx si di bp es flags
void large_faces(void)
{
    large_face(0);
    large_face(1);
    flags_draw();
    if (on_list) return;
    large_face_label(0);
    large_face_label(1);
}

void faces_colours(void)
{
    if (face_colours != 0xFF) return;
    pal_show(COLOURS_1, 0x20);
    face_colours = 0;
}

/* ---- the flags on the map, or the stages ---- */

/* where a fighter's flag is */
typedef struct __attribute__((packed, may_alias)) { uint8_t x, y; int8_t add_x, add_y; } Flag;
#define flag_of(f) ((Flag *)&V8(0x44E4 + (f) * 2))
static uint16_t flag_x(uint8_t f) { return flag_of(f)->x + flag_of(f)->add_x + 32; }
static uint16_t flag_y(uint8_t f) { return flag_of(f)->y + flag_of(f)->add_y; }

static void stages_draw(void)
{
    for (int i = 0; i < 12; i++) {
        const uint16_t colours = i * 2 == stage_picked ? COLOURS_FLAG : COLOURS_FLAG_GREY;
        sprite_draw(flag_sprite(i * 2), 54 + i % 6 * 36, 136 + i / 6 * 32, colours, 0);
    }
    gfx_box(64, 120, 192, 12, 0);
    const uint16_t f = stage_picked, x = font_text(fighter_name(f), 160 - (name_length(f) + 7) * 6, 120, SOLID | FONT_TEXT);
    font_text(TEXT_STAGE, x, 120, SOLID | FONT_TEXT);
}

void flags_draw(void)
{
    if (on_list) {
        if (picks_stage == 0xFF) stages_draw();
        return;
    }
    for (int i = 0; i < 12; i++) {
        const uint8_t f = fighter_at(i);
        const int here = (cursor_1->at != NOWHERE && f == cursor_1->fighter)
            || (cursor_2->at != NOWHERE && f == cursor_2->fighter);
        if (i >= faces_open && !(boss.on && here) && i != cheats.next_one - 1) continue;
        sprite_draw(flag_sprite(f), flag_x(f), flag_y(f), here ? COLOURS_FLAG : COLOURS_FLAG_GREY, 0);
        if (is_beaten(i)) sprite_draw(SPR_FLAG_CRO, flag_x(f), flag_y(f), COLOURS_FLAG, 0);
    }
}

// @lift 8D34 near junk ax bx cx dx si bp es flags
void map_draw(void)
{
    screen_clear();
    if (!on_list) {
        gfx_draw_res(LIN_SELECMAP, 32, 0, 256, 128);
        res_remove(LIN_SELECMAP);
    }
    font_text(TEXT_SELECT, 95, on_list ? 8 : 0, CLEAR | FONT_LARGE);
}

/* ---- the choice ---- */

/* 1: the player is there, on a fighter he may have. If he pressed a button that is his choice */
int cursor_choice(int player, uint8_t pressed, uint8_t *fighter)
{
    Cursor *c = cursor_of(player);
    *fighter = NOBODY;
    if (c->at == NOWHERE || (any_face != 0xFF && is_beaten(c->at))) return 0;
    if (pressed & (player ? PLAYER_TWO : PLAYER_ONE)) c->picks = 0;
    *fighter = fighter_at(c->at);
    return 1;
}

/* the fighters, and who is there. 0: another has to choose */
int select_choices(uint8_t pressed, Match *m)
{
    m->players = 0;
    if (cursor_choice(0, pressed, &m->fighter_1)) m->players |= PLAYER_ONE;
    if (cursor_choice(1, pressed, &m->fighter_2)) m->players |= PLAYER_TWO;
    return !on_list || (cursor_1->picks != 0xFF && cursor_2->picks != 0xFF);
}

static int is_in(const Match *m, uint8_t fighter) { return fighter == m->fighter_1 || fighter == m->fighter_2; }

/* a new opponent: the first eight in any order, then the bosses in theirs. first: a place to try, or -1 */
static uint8_t find_opponent(const Match *m, int first)
{
    if (first < 0 && faces_open != 8) {
        uint8_t place = 7;
        /* M. Bison meets himself */
        do place++; while (is_beaten(place) || (place < 11 && boss.on && is_in(m, fighter_at(place))));
        return place;
    }
    for (;;) {
        uint8_t place = first;
        if (first < 0) do place = rand_next() & (faces_open == 8 ? 7 : 15); while (place >= faces_open);
        if (!is_beaten(place) && !is_in(m, fighter_at(place))) return place;
        first = -1;
    }
}

/* The opponent of the one player. After he lost it is the same one again, unless he took that fighter: then his
 * old one */
void select_opponent(Match *m)
{
    if (m->players == (PLAYER_ONE | PLAYER_TWO)) return;
    uint8_t place, f;
    if (cheats.next_one && !is_in(m, fighter_at(cheats.next_one - 1))) f = fighter_at(place = cheats.next_one - 1);
    else if (goes_on == 0xFF && opponent != NOWHERE && is_in(m, fighter_at(opponent))) {
        f = fighter_at(opponent) == m->fighter_2 ? before_2 : before_1;
        place = face_of(f);
        f &= ~1;
    } else {
        place = find_opponent(m, goes_on == 0xFF && opponent != NOWHERE ? opponent : -1);
        f = fighter_at(place);
    }
    opponent = place;
    if (m->fighter_2 == NOBODY) m->fighter_2 = f; else m->fighter_1 = f;
    /* the original has these the wrong way round. They are only asked whether one of them is a fighter */
    cursor_1->fighter = m->fighter_2;
    cursor_2->fighter = m->fighter_1;
}

/* up and down change how good a player is. Returns the directions, if they are new */
uint8_t pick_level(int player)
{
    Controls *c = controls_of(player);
    Side *s = player ? side_2 : side_1;
    const uint8_t now = c->now;
    c->state &= ~CTL_IS_NEW;
    if (now == c->seen) return 0;
    c->seen = now;
    if (now & CTL_UP) { if (s->versus_level != 7) s->versus_level++; }
    else if (now & CTL_DOWN && s->versus_level) s->versus_level--;
    return now;
}

/* left and right change the stage */
void pick_stage(uint8_t directions)
{
    uint8_t s = stage_picked;
    if (directions & CTL_LEFT) s = s ? s - 2 : M_BISON;
    else if (directions & CTL_RIGHT) s = s + 2 <= M_BISON ? s + 2 : 0;
    stage_picked = s;
}

void level_bar(uint8_t level, uint16_t x)
{
    const uint16_t empty = (7 - level) * 8;
    if (empty) gfx_box(x, 120, 16, empty, 0x1C1C);
    if (empty != 56) gfx_box(x, 120 + empty, 16, 56 - empty, 0x1B1B);
}

void level_bars(void)
{
    level_bar(side_1->versus_level, 8);
    level_bar(side_2->versus_level, 296);
}

/* That of the one who does not play. Two choose it, and the levels. 0: Esc */
int select_stage(Match *m)
{
    uint8_t pressed = 0;
    if (!on_list) m->arena = m->players & PLAYER_ONE ? m->fighter_2 : m->fighter_1;
    else {
        picks_stage = 0xFF;
        do {
            flags_draw();
            level_bars();
            gfx_wait_retrace();
            gfx_show();
            idle();
            const uint8_t moved = pick_level(0);
            pick_stage(moved | pick_level(1));
            pressed = ctl_buttons_pressed();
        } while (!pressed);
        m->arena = stage_picked;
        m->players = PLAYER_ONE | PLAYER_TWO;
    }
    picks_stage = 0;
    return !(pressed & ESCAPE);
}

/* ---- the plane ---- */
#define plane_x V32(0x43C6)             /* 65536ths */
#define plane_y V32(0x43CA)
#define plane_sprite(way) V16(0x43CE + (way) * 2)       /* 8 */

/* 1P or 2P above a fighter's flag */
void mark_add(uint8_t fighter, uint16_t sprite)
{
    Object *o = obj_add(MARK_RUN);
    o->x = flag_x(fighter);
    o->y = flag_y(fighter) - 8;
    o->sprite = sprite;
    o->colours = 0x1010;
    o->flags |= OBJ_SHOWN;
}

void flag_middle(uint8_t fighter, uint16_t *x, uint16_t *y)
{
    *x = flag_x(fighter) + 16;
    *y = flag_y(fighter) + 16;
}

void plane_run(Object *o)
{
    o->x = (plane_x >> 16) - 16;
    o->y = (plane_y >> 16) - 16;
}

/* from one fighter's flag to another's */
void plane_fly(uint8_t from, uint8_t to)
{
    if (on_list) return;
    if (from != to) {
        uint16_t x0, y0, x1, y1;
        flag_middle(from, &x0, &y0);
        flag_middle(to, &x1, &y1);
        plane_x = (uint32_t)x0 << 16;
        plane_y = (uint32_t)y0 << 16;
        const uint16_t way = angle(x1 - x0, y0 - y1) + 0x1000;
        Object *o = obj_add(PLANE_RUN);
        o->sprite = plane_sprite(way >> 13);
        o->colours = COLOURS_PLANE * 0x101;
        o->flags |= OBJ_SHOWN | OBJ_SMALL;
        for (Steps s = gfx_line_steps(x0, y0, x1, y1); s.count; s.count--) {
            plane_x += s.x;
            plane_y += s.y;
            obj_wipe_all();
            obj_frame();
            gfx_wait_retrace();
            gfx_show();
        }
    }
    pause_for(5);
}

/* ---- the whole screen ---- */

/* let them choose. 0: Esc */
static int choose(Match *m)
{
    uint8_t pressed;
    do {
        do {
            obj_wipe_all();
            large_faces();
            obj_frame();
            gfx_wait_retrace();
            faces_colours();
            gfx_show();
            idle();
            pressed = ctl_buttons_pressed();
            if (pressed & ESCAPE) return 0;
        } while (!(pressed & choosers));
    } while (!select_choices(pressed & choosers, m));
    return 1;
}

int select_screen(Match *m)
{
    int chosen = 1;
    choosers = m->players;
    boss.on = boss.wanted
        || (m->players & PLAYER_ONE && IS_BOSS(m->fighter_1)) || (m->players & PLAYER_TWO && IS_BOSS(m->fighter_2));
    before_1 = m->fighter_1;
    before_2 = m->fighter_2;
    fade_out();
    obj_restart();
    cursors_begin(m);
    pal_load_once(PAL_SELECMAP, 0x70, 0x90);
    pal_load_once(PAL_PLANE000, COLOURS_PLANE, 16);
    pal_load(PAL_FLAG_CRO, COLOURS_FLAG, 16);
    pal_load(PAL_FLAG_CRO, COLOURS_FLAG_GREY, 16);
    pal_grey(COLOURS_FLAG_GREY, 16);
    res_remove(PAL_FLAG_CRO);
    res_load_list(LARGE_FACES);
    res_load_list(FACE_PALETTES);
    res_load_list(FLAG_FILES);
    if (boss.on) boss_faces_make();
    map_draw();
    flags_draw();
    small_faces_draw();
    faces_grab();
    large_faces();
    obj_frame();
    gfx_show();
    fade_in();
    ctl_stop();
    key_clear_all();
    ctl_paused = 0;
    if (opponent_chosen == 0xFF) chosen = choose(m);    /* if not, he goes on with the same fighter */
    if (chosen) {
        select_opponent(m);
        chosen = select_stage(m);
        const int first = m->players & PLAYER_ONE;
        const uint8_t own = first ? m->fighter_1 : m->fighter_2, others = first ? m->fighter_2 : m->fighter_1;
        mark_add(own, SPR_PLAY1SEL);
        mark_add(others, SPR_PLAY2SEL);
        flags_draw();
        gfx_show();
        plane_fly(own, others);
    }
    any_face = 0;
    opponent_chosen = 0xFF;
    goes_on = 0;
    faces_free();
    res_free_most();
    return chosen;
}

/* ---- before and after a bout ---- */

/* (_selDispCharFace) */
void select_face(uint8_t f, uint16_t table, int16_t x, int16_t y, uint16_t colours, int flip, int named)
{
    if (f == NOBODY) fatal(0x92A6);     /* Illegal face */
    pal_load_once(face_palette(f), colours & 0xFF, 16);
    sprite_draw(V16(table + f), x, y, colours, flip);
    res_remove(V16(table + f));
    if (named) font_text(fighter_name(f), x + 36 + name_x(f), y + 132, CLEAR | FONT_SMALL);
}

/* the two, and VS. between them */
void versus_screen(const Match *m)
{
    manual_check();
    fade_out();
    screen_clear();
    pal_load(PAL_VSLOGO, 0x60, 16);
    sprite_draw(SPR_VSLOGO, 64, 136, 0x6060, 0);
    res_remove(SPR_VSLOGO);
    select_face(m->fighter_1, LARGE_FACES, -16, 24, 0x3030, OBJ_FLIP_X, 1);
    select_face(m->fighter_2, LARGE_FACES, 208, 24, 0x4040, 0, 1);
    gfx_show();
    fade_in();
    pause_for(5);
}
