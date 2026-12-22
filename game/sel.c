/* sel.c - choosing the fighters: the map, the faces and the plane, and the picture before a bout */
#include "x86.h"
#include "fight.h"
#include "gme.h"
#include "boss.h"

#define picks_stage V8(0x4516)          /* FFh: now the stage is chosen */
#define face_colours V8(0x4517)         /* FFh: the colours of the large faces have changed */
#define before_1 V8(0x4519)             /* the fighters of the last bout */
#define before_2 V8(0x4518)
#define choosers V8(0x451B)             /* who may choose: 1, 2 or both */
#define marked V8(0x451C)
#define opponent V8(0x451F)             /* the computer's place among the faces */
#define stage_picked V16(0x4520)        /* times 2 */
#define stage_picked_low V8(0x4520)
#define before_both V16(0x4518)
#define BEHIND_1 0x43C2                 /* where behind_1 and behind_2 are */
#define BEHIND_2 0x43C4
#define CURSOR_MOVES 0x4494             /* a routine for each direction */
#define plane_sprite(way) V16(0x43CE + (way) * 2)       /* 8 */
#define TEXT_1UP 0x4537
#define TEXT_2UP 0x453A
#define TEXT_SELECT 0x453D              /* PLAYER SELECT */
#define TEXT_STAGE 0x459A
/* routines of objects */
#define CURSOR_RUN 0x9185
#define MARK_RUN 0x8D9C
#define PLANE_RUN 0x8D20
/* a cursor on the faces */
#define CURSOR_1 0x4523
#define CURSOR_2 0x4527
#define c_fighter(c) V8(c)
#define c_at(c) V8((c) + 1)             /* FFh: not there */
#define c_drawn(c) V8((c) + 2)          /* the large face there now */
#define c_picks(c) V8((c) + 3)          /* FFh, then 0: chosen */
#define fighter_at(place) V8(0x44B4 + (place))  /* times 2 */
#define is_beaten(place) (V8(OPPONENTS_BEATEN + (place)) == 0xFF)
#define FLAG_FILES 0x4448
#define SMALL_FACES 0x4464
#define SMALL_FACES_GREY 0x447C
#define map_place(f) (0x44E4 + (f) * 2) /* 4 bytes: x, y, and what to add to each */
#define small_face_x(place) V8(0x44CC + (place) * 2)
#define small_face_y(place) V8(0x44CD + (place) * 2)
#define behind_1 V16(0x43C2)            /* segments: what is behind the large faces */
#define behind_2 V16(0x43C4)

// @lift 893F near junk ax cx di es flags
/* nobody is beaten yet */
void select_reset(void)
{
    for (int i = 0; i < 12; i++) V8(OPPONENTS_BEATEN + i) = 0;
    faces_open = 8;
}

/* ---- the small faces ---- */

/* with the bosses (boss.h) there are 12: in a third row, or, where the map leaves no room below, in two more
 * columns on the side of the other player's large face. The column and row of a place, and back */
static int bosses_beside(void) { return for_two != 0xFF; }
static int left_of_faces(void) { return bosses_beside() && c_at(CURSOR_1) == 0xFF ? 2 : 0; }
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
    for (int i = 0; i < 12; i++) { int c, r; place_to_grid(i, &c, &r); if (c == column && r == row) return i; }
    return -1;
}
static int face_x(int place) { int c, r; if (!boss.on) return small_face_x(place); place_to_grid(place, &c, &r); return c * 32 - (left_of_faces() ? 64 : 0); }
static int face_y(int place) { int c, r; if (!boss.on) return small_face_y(place); place_to_grid(place, &c, &r); return r * 32 - (bosses_beside() ? 0 : 8); }

/* al: the place next to al. It steps over the other player's cursor, if they may not have the same fighter */
static void cursor_step(uint8_t way, uint8_t others)
{
    int c, r;
    place_to_grid(al, &c, &r);
    const int dc = way == 4 ? -1 : way == 8, dr = way == 1 ? -1 : way == 2;
    int to = grid_to_place(c + dc, r + dr);
    if (to == others && same_fighters != 0xFF) to = grid_to_place(c + dc * 2, r + dr * 2);
    if (to >= 0) al = to;
}

// @lift 90E9 near junk flags
/* where the first is: cx, dx, and al: how many there are */
void small_faces_place(void)
{
    ax = 8;
    cx = 96;
    dx = for_two == 0xFF ? 32 : 132;
}

// @lift 8EC0 near junk ax bx cx dx si di bp flags
void small_faces_draw(void)
{
    small_faces_place();
    const uint16_t x = cx, y = dx;
    for (int i = 0; i < (boss.on ? 12 : 8); i++) {
        const uint8_t f = fighter_at(i);
        const int grey = goes_on == 0xFF && i == marked ? i != c_at(CURSOR_1) && i != c_at(CURSOR_2) : is_beaten(i);
        if (IS_BOSS(f)) { boss_face_draw(f, grey, x + face_x(i), y + face_y(i)); continue; }
        si = V16((grey ? SMALL_FACES_GREY : SMALL_FACES) + f);
        ax = 32; bx = 32; cx = x + face_x(i); dx = y + face_y(i);
        regs_gfx_draw_res();
    }
}

// @lift 8F1E near junk flags
/* one of them, the place bl, with its colours if carry is set */
void small_face_draw(void)
{
    if (bl == 0xFF) { bl = 0; return; }
    Cpu keep = cpu;
    const int colours = get_cf();
    const uint8_t place = bl, f = fighter_at(place);
    small_faces_place();
    if (boss.on && IS_BOSS(f)) boss_face_draw(f, !colours && is_beaten(place), cx + face_x(place), dx + face_y(place));
    else {
        si = V16((!colours && is_beaten(place) ? SMALL_FACES_GREY : SMALL_FACES) + f);
        ax = 32; bx = 32; cx += face_x(place); dx += face_y(place);
        regs_gfx_draw_res();
    }
    cpu = keep;
}

/* ---- the cursors ---- */

// @lift 9184 near
/* the other directions */
void cursor_stays(void) { }

// @lift 920E near junk flags
void cursor_up(void) { if (al >= 4) al -= 4; }

// @lift 9215 near junk flags
void cursor_down(void) { if (al < 4) al += 4; }

// @lift 921C near junk flags
void cursor_left(void) { if (al & 3) al--; }

// @lift 9223 near junk ah flags
void cursor_right(void) { if ((al & 3) != 3) al++; }

// @lift 9185 near junk ax bx cx dx di bp flags
/* a cursor's object */
void cursor_run(void)
{
    const uint16_t c = obj16(0x20), other = c == CURSOR_1 ? CURSOR_2 : CURSOR_1;
    const uint16_t controls = c == CURSOR_1 ? CONTROLS_1 : CONTROLS_2;
    if (c_at(c) == 0xFF) { obj_x = -320; obj_y = -200; return; }
    if (opponent_chosen == 0xFF && c_picks(c) == 0xFF) {
        const uint8_t now = V8(controls + 4);
        V8(controls + 6) &= ~8;
        if (now != V8(controls + 5)) {
            V8(controls + 5) = now;
            if (now & 0xF && !(now & 0x10)) {
                al = c_at(c);
                bx = (now & 0x1F) * 2;
                if (boss.on) cursor_step(now & 0xF, c_at(other));
                else call_asm(V16(CURSOR_MOVES + bx));
                if (same_fighters == 0xFF || al != c_at(other)) c_at(c) = al;
            }
        }
    }
    const uint8_t place = c_at(c);
    c_fighter(c) = fighter_at(place);
    small_faces_place();
    obj_x = cx + face_x(place);
    obj_y = dx + face_y(place) - 8;
}

// @lift 915D near junk si di flags
/* the cursor dx at the place cl, with the sprite bx */
void cursor_add(void)
{
    di = CURSOR_RUN;
    regs_obj_add();
    obj_sprite = bx;
    obj16(OBJ_COLOURS) = 0x1010;
    obj16(0x20) = dx;
    c_at(dx) = cl;
    c_drawn(dx) = 0xFF;
    c_picks(dx) = 0xFF;
    obj16(OBJ_FLAGS) |= OBJ_SHOWN | OBJ_SMALL;
}

// @lift 90FE near junk bx cx dx si di flags
/* both, for the players al, on the fighters ch and cl, FFh for none */
void cursors_begin(void)
{
    const uint16_t both = cx;
    const int same = any_face == 0xFF || opponent_chosen != 0xFF;
    const uint8_t f1 = both >> 8, f2 = (uint8_t)both;
    cl = same && f1 != 0xFF ? face_of(f1) : al & 1 ? 0 : 0xFF;
    bx = SPR_PLAY1SEL; dx = CURSOR_1; cursor_add();
    cl = same && f2 != 0xFF ? face_of(f2) : al & 2 ? 4 : 0xFF;
    bx = SPR_PLAY2SEL; dx = CURSOR_2; cursor_add();
}

/* ---- the large faces ---- */

static uint16_t large_face_y(void) { return for_two == 0xFF ? 0 : 88; }

// @lift 908B near junk ax bx cx dx si di bp es flags
/* keep what is behind the large face at cx, in the segment at di (_selGrabBack) */
void face_grab(void)
{
    const uint16_t x = cx;
    ax = 88 * 112; dx = 0;
    regs_mem_alloc_evict();
    if (get_cf()) fatal(0x9098);        /* Out of memory */
    V16(di) = ax;
    const uint16_t block = ax;
    es = ax;
    regs_mem_lock();
    ax = 88; bx = 112; cx = x; dx = large_face_y(); si = 0;
    regs_gfx_grab();
    ax = block;
    regs_mem_unlock_ax();
}

// @lift 907D near junk ax bx cx dx si di bp es flags
void faces_grab(void)
{
    cx = 0; di = BEHIND_1; face_grab();
    cx = 232; di = BEHIND_2; face_grab();
}

// @lift 90C2 near junk es flags
void faces_free(void)
{
    const uint16_t a = ax;
    es = behind_1; regs_mem_free();
    es = behind_2; regs_mem_free();
    ax = a;
}

// @lift 8FAE near junk ax bx cx dx si es flags
/* the large face of the cursor di at cx, its name at bx, if it has moved. bp: the colours, ax: 4 to
 * look the other way */
void large_face(void)
{
    if (c_at(di) == 0xFF || c_at(di) == c_drawn(di)) return;
    const uint16_t flip = ax, name_x = bx, x = cx, colours = bp, c = di;
    bx = c_drawn(c); set_cf(0); small_face_draw();
    bx = c_at(c); set_cf(1); small_face_draw();
    c_drawn(c) = c_at(c);
    const uint8_t f = fighter_at(c_at(c));
    c_fighter(c) = f;
    const uint16_t block = colours == 0x3030 ? behind_1 : behind_2;
    es = block;
    regs_mem_lock();
    ax = 88; bx = 112; cx = colours == 0x3030 ? 0 : 232; dx = large_face_y(); si = 0;
    regs_gfx_draw_solid();
    es = block;
    regs_mem_unlock();
    si = V16(FACE_PALETTES + f); bx = (uint8_t)colours; cx = 16;
    regs_pal_load();
    face_colours = 0xFF;
    ax = flip; bp = colours; cx = x; dx = for_two == 0xFF ? -24 : 88;
    si = V16(LARGE_FACES + f);
    regs_sprite_draw();
    bp = CLEAR | FONT_SMALL;
    cx = name_x + name_x(f);
    dx = (for_two == 0xFF ? -24 + 16 : 88) + 100;
    si = fighter_name(f);
    regs_font_text();
    di = c;
}

// @lift 906D near junk cx dx si bp flags
/* 1P or 2P (si) at cx, if the cursor di is there */
void large_face_label(void)
{
    if (c_at(di) == 0xFF) return;
    bp = CLEAR | FONT_LARGE; dx = 88;
    regs_font_text();
}

/* ---- the flags on the map, or the stages ---- */

static uint16_t map_x(uint8_t f) { return V8(map_place(f)) + (int8_t)V8(map_place(f) + 2) + 32; }
static uint16_t map_y(uint8_t f) { return V8(map_place(f) + 1) + (int8_t)V8(map_place(f) + 3); }

static void draw_flag(uint16_t sprite, uint16_t colours, uint16_t x, uint16_t y)
{
    ax = 0; bp = colours; cx = x; dx = y; si = sprite;
    regs_sprite_draw();
}

// @lift 8DC1 near junk bx si di bp flags
void flags_draw(void)
{
    const uint16_t a = ax, c = cx, d = dx;
    if (for_two == 0xFF) {
        if (picks_stage != 0xFF) return;
        for (int i = 0; i < 12; i++)
            draw_flag(V16(FLAG_FILES + i * 2), i * 2 == stage_picked ? 0x60 : 0x70, 54 + i % 6 * 36, 136 + i / 6 * 32);
        ax = 64; bx = 120; cx = 192; dx = 12; bp = 0;
        regs_gfx_box();
        const uint16_t f = stage_picked;
        bp = SOLID | FONT_TEXT; cx = 160 - (name_length(f) + 7) * 6; dx = 120; si = fighter_name(f);
        regs_font_text();
        si = TEXT_STAGE;
        regs_font_text();
    } else {
        for (int i = 0; i < (boss.on ? 12 : faces_open); i++) {
            const uint8_t f = fighter_at(i);
            const int here = (c_at(CURSOR_1) != 0xFF && f == c_fighter(CURSOR_1)) || (c_at(CURSOR_2) != 0xFF && f == c_fighter(CURSOR_2));
            if (i >= faces_open && !here) continue;
            draw_flag(V16(FLAG_FILES + f), here ? 0x60 : 0x70, map_x(f), map_y(f));
            if (is_beaten(i)) draw_flag(SPR_FLAG_CRO, 0x60, map_x(f), map_y(f));
        }
    }
    dx = d; cx = c; ax = a;
}

// @lift 8F68 near junk ax bx cx dx si di bp es flags
void large_faces(void)
{
    ax = 4; bp = 0x3030; bx = 16; cx = -40; di = CURSOR_1; large_face();
    ax = 0; bp = 0x4040; bx = 248; cx = 232; di = CURSOR_2; large_face();
    flags_draw();
    if (for_two == 0xFF) return;
    cx = 24; di = CURSOR_1; si = TEXT_1UP; large_face_label();
    cx = 280; di = CURSOR_2; si = TEXT_2UP; large_face_label();
}

// @lift 90D3 near junk bx cx flags
void faces_colours(void)
{
    if (face_colours != 0xFF) return;
    bx = 0x30; cx = 0x20;
    regs_pal_show();
    face_colours = 0;
}

// @lift 8D34 near junk ax bx cx dx si bp flags
void map_draw(void)
{
    screen_clear();
    if (for_two != 0xFF) {
        ax = 256; bx = 128; cx = 32; dx = 0; si = LIN_SELECMAP;
        regs_gfx_draw_res();
        regs_res_remove();
    }
    bp = CLEAR | FONT_LARGE; cx = 95; dx = for_two == 0xFF ? 8 : 0; si = TEXT_SELECT;
    regs_font_text();
}

/* ---- the choice ---- */

// @lift 8A6B near junk flags
/* the cursor di of the player ah. If he is in al he has opponent_chosen. cl: his fighter, FFh for none */
void cursor_choice(void)
{
    cl = 0xFF;
    const uint8_t place = c_at(di);
    bx = place;
    if (place == 0xFF || (any_face != 0xFF && is_beaten(place))) return;
    if (ah & al) c_picks(di) = 0;
    dl |= ah;
    cl = fighter_at(place);
}

// @lift 8A4F near junk si di zf
/* ch, cl: the fighters, dl: who is there. al: who pressed */
void cursor_choices(void)
{
    dl = 0;
    ah = 1; di = CURSOR_1; cursor_choice();
    ch = cl;
    ah = 2; di = CURSOR_2; cursor_choice();
    set_cf(0);
}

// @lift 8A34 near junk si di zf
/* the same. Carry: another has to choose */
void select_choices(void)
{
    cursor_choices();
    set_cf(for_two == 0xFF && (c_picks(CURSOR_1) == 0xFF || c_picks(CURSOR_2) == 0xFF));
}

// @lift 8A9D near junk flags
/* the opponent of the one player: the first eight in any order, then the bosses in theirs. After he
 * lost it is the same one again */
void select_opponent(void)
{
    if (al == 3) return;
    const uint16_t a = ax, b = bx;
    uint8_t place = 0, f = 0;
    int found = 0, try_place = -1;
    if (goes_on == 0xFF && opponent != 0xFF) {
        place = opponent;
        f = fighter_at(place);
        if (f == cl || f == ch) {       /* unless he took that fighter: then his old one */
            f = f == cl ? before_2 : before_1;
            place = face_of(f);
            f &= 0xFE;
            found = 1;
        } else try_place = place;
    } else if (faces_open != 8) {
        place = 7;
        do place++; while (is_beaten(place) || (place < 11 && boss.on && (fighter_at(place) == cl || fighter_at(place) == ch)));    /* M. Bison meets himself */
        f = fighter_at(place);
        found = 1;
    }
    while (!found) {
        if (try_place < 0) {
            do {
                regs_rand_next();
                place = al & (faces_open == 8 ? 7 : 15);
            } while (place >= faces_open);
        }
        try_place = -1;
        f = fighter_at(place);
        found = !is_beaten(place) && f != cl && f != ch;
    }
    opponent = place;
    if (cl == 0xFF) { cl = f; c_fighter(CURSOR_1) = f; c_fighter(CURSOR_2) = ch; }
    else { ch = f; c_fighter(CURSOR_1) = cl; c_fighter(CURSOR_2) = f; }
    bx = b; ax = a;
}

// @lift 8B8F near junk bx flags
/* new directions al of the controls bx: up and down change the level of the side di */
void pick_level(void)
{
    al = V8(bx + 4);
    V8(bx + 6) &= ~8;
    if (al == V8(bx + 5)) { al = 0; return; }
    V8(bx + 5) = al;
    if (al & 1) { if (s_versus_level(di) != 7) s_versus_level(di)++; }
    else if (al & 2 && s_versus_level(di)) s_versus_level(di)--;
}

// @lift 8BBF near junk bx flags
/* left and right in al change the stage */
void pick_stage(void)
{
    uint8_t s = stage_picked_low;
    if (al & 4) s = s ? s - 2 : M_BISON;
    else if (al & 8) s = s + 2 <= M_BISON ? s + 2 : 0;
    stage_picked_low = s;
}

// @lift 8C0D near junk ax bx cx dx bp flags
/* the level al as a bar at cx */
void level_bar(void)
{
    const uint16_t empty = (7 - al) * 8;
    ax = cx; bx = 120; cx = 16;
    if (empty) { dx = empty; bp = 0x1C1C; regs_gfx_box(); bx += empty; }
    if (empty != 56) { dx = 56 - empty; bp = 0x1B1B; regs_gfx_box(); }
}

// @lift 8BF8 near junk ax bx dx bp flags
void level_bars(void)
{
    const uint16_t c = cx;
    al = s_versus_level(SIDE_1); cx = 8; level_bar();
    al = s_versus_level(SIDE_2); cx = 296; level_bar();
    cx = c;
}

// @lift 8B4C near nocheck
/* dl: the stage, that of the one who does not play. For two they choose it and the levels; al: 80h Esc */
void select_stage(void)
{
    if (for_two != 0xFF) {
        dh = ch; dl = cl;
        if (!(al & 1)) { dh = cl; dl = ch; }
    } else {
        picks_stage = 0xFF;
        for (;;) {
            flags_draw();
            level_bars();
            gfx_wait_retrace();
            gfx_show();
            idle();
            bx = CONTROLS_1; di = SIDE_1; pick_level();
            const uint8_t moved = al;
            bx = CONTROLS_2; di = SIDE_2; pick_level();
            al |= moved;
            pick_stage();
            dl = stage_picked_low;
            regs_ctl_buttons_pressed();
            if (al & 0x80) break;
            if (al) { al = 3; break; }
        }
    }
    picks_stage = 0;
}

/* ---- the plane ---- */
#define plane_x V32(0x43C6)             /* 65536ths */
#define plane_y V32(0x43CA)

// @lift 8D9C near
/* the object of a mark */
void mark_run(void) { }

// @lift 8D9D near junk ax bx flags
/* cx, dx: above the fighter bl's flag */
void mark_place(void)
{
    cx = map_x(bl);
    dx = map_y(bl) - 8;
}

// @lift 8D7C near junk bx si di flags
/* the mark bp there */
void mark_add(void)
{
    const uint16_t a = ax, c = cx, d = dx;
    mark_place();
    di = MARK_RUN;
    regs_obj_add();
    obj_x = cx; obj_y = dx;
    obj_sprite = bp;
    obj16(OBJ_COLOURS) = 0x1010;
    obj16(OBJ_FLAGS) |= OBJ_SHOWN;
    dx = d; cx = c; ax = a;
}

// @lift 8D6F near junk bx si di bp flags
/* 1P and 2P above dh and dl */
void marks_add(void)
{
    bl = dh; bp = SPR_PLAY1SEL; mark_add();
    bl = dl; bp = SPR_PLAY2SEL; mark_add();
}

// @lift 8CEA near junk flags
/* ax, bx: the middle of the fighter bl's flag */
void flag_middle(void)
{
    const uint8_t f = bl;
    ax = map_x(f) + 16;
    bx = map_y(f) + 16;
}

// @lift 8D20 near junk cx dx flags
void plane_run(void)
{
    obj_x = (plane_x >> 16) - 16;
    obj_y = (plane_y >> 16) - 16;
}

// @lift 8C44 near nocheck
/* it flies from dh to dl */
void plane_fly(void)
{
    if (for_two == 0xFF) return;
    const uint16_t a = ax, c = cx, d = dx;
    if (dl != dh) {
        bx = dh; flag_middle();
        const uint16_t x0 = ax, y0 = bx;
        plane_x = (uint32_t)x0 << 16;
        plane_y = (uint32_t)y0 << 16;
        bx = dl; flag_middle();
        const uint16_t x1 = ax, y1 = bx;
        cx = x1 - x0; dx = y0 - y1;
        regs_angle();
        ax += 0x1000;
        const uint16_t sprite = plane_sprite(ah >> 5);    /* one of eight */
        di = PLANE_RUN;
        regs_obj_add();
        obj_sprite = sprite;
        obj16(OBJ_COLOURS) = 0x5050;
        obj16(OBJ_FLAGS) |= OBJ_SHOWN | OBJ_SMALL;
        ax = x0; bx = y0; cx = x1; dx = y1;
        regs_gfx_line_steps();
        const uint32_t step_x = (uint32_t)bx << 16 | ax, step_y = (uint32_t)cx << 16 | dx;
        for (uint16_t n = bp; n; n--) {
            plane_x += step_x;
            plane_y += step_y;
            regs_obj_wipe_all();
            regs_obj_frame();
            gfx_wait_retrace();
            gfx_show();
        }
    }
    ax = 5;
    pause_for();
    dx = d; cx = c; ax = a;
}

/* ---- the whole screen ---- */

// @lift 8953 near nocheck
/* The players al choose. ch, cl: the fighters of the last bout, FFh for none, and then the new ones.
 * dl: the stage, al: 80h for Esc */
void select_screen(void)
{
    const uint16_t players = ax, before = cx;
    choosers = al;
    boss.on = boss.wanted || (al & 1 && IS_BOSS(ch)) || (al & 2 && IS_BOSS(cl));
    before_both = cx;
    fade_out();
    regs_obj_restart();
    ax = players; cx = before;
    cursors_begin();
    si = PAL_SELECMAP; bx = 0x70; cx = 0x90; regs_pal_load(); regs_res_remove();
    si = PAL_PLANE000; bx = 0x50; cx = 0x10; regs_pal_load(); regs_res_remove();
    si = PAL_FLAG_CRO; bx = 0x60; cx = 0x10; regs_pal_load();
    bx = 0x70; regs_pal_load();
    regs_pal_grey();
    regs_res_remove();
    di = LARGE_FACES; regs_res_load_list();
    di = FACE_PALETTES; regs_res_load_list();
    di = FLAG_FILES; regs_res_load_list();
    if (boss.on) boss_faces_make();
    map_draw();
    flags_draw();
    small_faces_draw();
    faces_grab();
    large_faces();
    regs_obj_frame();
    gfx_show();
    fade_in();
    regs_ctl_stop();
    regs_key_clear_all();
    ctl_paused = 0;
    ax = players; cx = before;
    int left = 0;
    if (opponent_chosen == 0xFF) {
        do {
            do {
                regs_obj_wipe_all();
                large_faces();
                regs_obj_frame();
                ctl_none();
                gfx_wait_retrace();
                faces_colours();
                gfx_show();
                idle();
                regs_ctl_buttons_pressed();
                if (al & 0x80) { left = 1; break; }
                al &= choosers;
            } while (!al);
            if (left) break;
            select_choices();
        } while (get_cf());
        if (!left) al = dl;
    }
    if (!left) {
        select_opponent();
        select_stage();
        marks_add();
        flags_draw();
        gfx_show();
        plane_fly();
    }
    any_face = 0;
    opponent_chosen = 0xFF;
    goes_on = 0;
    faces_free();
    regs_res_free_most();
    flags_al();
}

/* ---- before and after a bout ---- */

// @lift 929E near junk ax bx cx dx si bp es flags
/* the large face bl from the table di at cx, dx, in colours bp, ax: 4 to look the other way. Carry: with
 * the name (_selDispCharFace) */
void select_face(void)
{
    const int named = get_cf();
    if (bl == 0xFF) fatal(0x92A6);      /* Illegal face */
    const uint8_t f = bl;
    const uint16_t x = cx;
    bx = (uint8_t)bp; cx = 16; si = V16(FACE_PALETTES + f);
    regs_pal_load();
    regs_res_remove();
    cx = x;
    bx = f;
    si = V16(di + f);
    regs_sprite_draw();
    regs_res_remove();
    if (!named) return;
    cx = x + 36 + name_x(f);
    dx += 132;
    bp = CLEAR | FONT_SMALL;
    si = fighter_name(f);
    regs_font_text();
}

// @lift 9230 near nocheck
/* the fighters ch and cl, and VS. between them */
void versus_screen(void)
{
    const uint16_t a = ax, both = cx, d = dx;
    manual_check();
    fade_out();
    screen_clear();
    bx = 0x60; cx = 16; si = PAL_VSLOGO; regs_pal_load();
    ax = 0; bp = 0x6060; cx = 64; dx = 136; si = SPR_VSLOGO; regs_sprite_draw();
    regs_res_remove();
    bl = both >> 8; ax = 4; bp = 0x3030; cx = -16; dx = 24; di = LARGE_FACES;
    set_cf(1);
    select_face();
    bx = both; ax = 0; bp = 0x4040; cx = 208; dx = 24; di = LARGE_FACES;
    set_cf(1);
    select_face();
    gfx_show();
    fade_in();
    ax = 5;
    pause_for();
    dx = d; cx = both; ax = a;
}
