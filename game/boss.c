/* boss.c - an extra: what the four bosses need to be played (boss.h) */
#include "gme.h"
#include "boss.h"
#include <string.h>

#define winner_text(f, n) V16(0x2924 + (f) * 2 + (n) * 2)       /* two for each */

Boss boss;

/* ---- moves ---- */

/* by state (crouching, standing, in the air), then light, medium and heavy punch, and the same for kicks. They
 * have fewer moves than the others, so some are there twice. Balrog only punches */
static const uint8_t MOVES[4][3][6] = {
    { { 0x03, 0x00, 0x02, 0x03, 0x01, 0x02 }, { 0x0B, 0x0C, 0x08, 0x0B, 0x09, 0x0A }, { 0x18, 0x18, 0x18, 0x18, 0x18, 0x18 } },
    { { 0x00, 0x00, 0x01, 0x05, 0x05, 0x04 }, { 0x08, 0x08, 0x08, 0x10, 0x10, 0x10 }, { 0x21, 0x21, 0x21, 0x21, 0x20, 0x20 } },
    { { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, { 0x09, 0x09, 0x08, 0x12, 0x11, 0x10 }, { 0x21, 0x21, 0x21, 0x21, 0x20, 0x20 } },
    { { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, { 0x08, 0x08, 0x09, 0x10, 0x10, 0x10 }, { 0x21, 0x21, 0x21, 0x21, 0x20, 0x20 } },
};
#define BOSS_THROW 0x2C                 /* Vega and M. Bison have one */

static int number(uint8_t f) { return (f - BALROG) >> 1; }

uint8_t boss_move(uint8_t f, int state, int kick, int strength, int near)
{
    if (near && !kick && strength != BOSS_LIGHT && state == STANDS && (f == VEGA || f == M_BISON)) return BOSS_THROW;
    return MOVES[number(f)][state > IN_AIR ? STANDS : state][(kick ? 3 : 0) + strength];
}

/* The steps as in the game's lists (ctl.c): a word of flags, then the time, 1 for more or 2 for up to, what is
 * pressed and 0. The directions are for one who faces right. In the last step any of the bits will do */
#define UP_TO(what) 0x1A, 2, what, 0
#define HOLD(what) 0x64, 1, what, 0
enum { UP = 1, DOWN = 2, FORWARDS = 8, BACK = 4, PUNCH = 0xA0, KICK = 0xC0, ANY = 0xE0 };
static const uint8_t
    CHARGE_ANY[] = { 0, 0, HOLD(BACK), UP_TO(FORWARDS), UP_TO(ANY), 0, 0 },
    CHARGE_PUNCH[] = { 0, 0, HOLD(BACK), UP_TO(FORWARDS), UP_TO(PUNCH), 0, 0 },
    CHARGE_KICK[] = { 0, 0, HOLD(BACK), UP_TO(FORWARDS), UP_TO(KICK), 0, 0 },
    CHARGE_UP_KICK[] = { 0, 0, HOLD(DOWN), UP_TO(UP), UP_TO(KICK), 0, 0 },
    ROLL_PUNCH[] = { 0, 0, UP_TO(DOWN), UP_TO(DOWN | FORWARDS), UP_TO(FORWARDS), UP_TO(PUNCH), 0, 0 },
    ROLL_KICK[] = { 0, 0, UP_TO(DOWN), UP_TO(DOWN | FORWARDS), UP_TO(FORWARDS), UP_TO(KICK), 0, 0 },
    RISE_PUNCH[] = { 0, 0, UP_TO(FORWARDS), UP_TO(DOWN), UP_TO(DOWN | FORWARDS), UP_TO(PUNCH), 0, 0 },
    RISE_PUNCH_2[] = { 0, 0, UP_TO(FORWARDS), UP_TO(DOWN), UP_TO(FORWARDS), UP_TO(PUNCH), 0, 0 };

static const struct { uint8_t f, move; const uint8_t *steps; } SPECIALS[] = {
    { BALROG, 0x34, CHARGE_ANY },         /* the dash */
    { VEGA, 0x34, CHARGE_UP_KICK },     /* the climb and dive */
    { SAGAT, 0x34, ROLL_PUNCH },         /* the high shot */
    { SAGAT, 0x36, ROLL_KICK },          /* the low one */
    { SAGAT, 0x35, RISE_PUNCH }, { SAGAT, 0x35, RISE_PUNCH_2 },
    { M_BISON, 0x34, CHARGE_PUNCH },       /* the burning dive */
    { M_BISON, 0x35, CHARGE_KICK },        /* the somersault kick */
};

uint8_t boss_special(uint8_t f, int n)
{
    for (unsigned i = 0; i < sizeof SPECIALS / sizeof *SPECIALS; i++)
        if (SPECIALS[i].f == f && ctl_pattern(SPECIALS[i].steps, n)) return SPECIALS[i].move;
    return 0;
}

/* as the other eight's: 8 light, 0Dh medium, 11h heavy, 19h a throw */
uint8_t boss_damage(uint8_t f, uint8_t move)
{
    static const struct { uint8_t f, move, points; } DAMAGE[] = {
        { BALROG, 0x03, 0x08 }, { BALROG, 0x0B, 0x08 }, { BALROG, 0x02, 0x11 }, { BALROG, 0x08, 0x11 }, { BALROG, 0x0A, 0x11 }, { BALROG, 0x34, 0x11 },
        { VEGA, 0x05, 0x08 }, { VEGA, 0x21, 0x0A }, { VEGA, 0x10, 0x11 }, { VEGA, 0x34, 0x11 },
        { SAGAT, 0x00, 0x0A }, { SAGAT, 0x09, 0x0A }, { SAGAT, 0x12, 0x08 }, { SAGAT, 0x21, 0x0A }, { SAGAT, 0x08, 0x11 }, { SAGAT, 0x10, 0x11 },
        { SAGAT, 0x20, 0x11 }, { SAGAT, 0x34, 0x08 }, { SAGAT, 0x36, 0x08 }, { SAGAT, 0x35, 0x13 },
        { M_BISON, 0x00, 0x0A }, { M_BISON, 0x08, 0x0A }, { M_BISON, 0x21, 0x0A }, { M_BISON, 0x09, 0x11 }, { M_BISON, 0x20, 0x11 }, { M_BISON, 0x34, 0x11 },
    };
    if (move == BOSS_THROW) return 0x19;
    for (unsigned i = 0; i < sizeof DAMAGE / sizeof *DAMAGE; i++) if (DAMAGE[i].f == f && DAMAGE[i].move == move) return DAMAGE[i].points;
    return 0x0D;
}

/* ---- the small faces ---- */
#define FACE 32
#define LARGE 128
#define FIRST_COLOUR 0x80               /* the flags have the 16 before */
#define FRAME_COLOUR 0xD0

static uint8_t faces[4][2][FACE * FACE];        /* in colours, and grey */

static uint8_t nearest(const uint8_t *colours, const int *want)
{
    int best = 0, least = 1 << 30;
    for (int i = FIRST_COLOUR; i < 256; i++) {
        int d = 0;
        for (int k = 0; k < 3; k++) { const int e = colours[(i - 0x70) * 3 + k] - want[k]; d += e * e; }
        if (d < least) { least = d; best = i; }
    }
    return best;
}

/* a part of the large face, `size` wide and high, from x, y */
static void face_make(uint8_t f, int x, int y, int size)
{
    static uint8_t pixels[LARGE * LARGE];
    uint8_t own[48], map[432];
    uint16_t seg = res_open(PAL_SELECMAP);
    for (int i = 0; i < 432; i++) map[i] = M8(seg, i);
    res_close(PAL_SELECMAP);
    seg = res_open(V16(FACE_PALETTES + f));
    for (int i = 0; i < 48; i++) own[i] = M8(seg, i);
    res_close(V16(FACE_PALETTES + f));
    seg = res_open(V16(LARGE_FACES + f));
    const int wide = M8(seg, 0), high = M8(seg, 1);
    memset(pixels, 0, sizeof pixels);
    for (int at = 0, from = 2; at < wide * high;) {     /* as obj_unpack in spr.c */
        const uint8_t two = M8(seg, from++);
        if (!two) { at += M8(seg, from++) * 2; continue; }
        if (at / wide < LARGE && at % wide + 1 < LARGE) {
            uint8_t *p = pixels + at / wide * LARGE + at % wide;
            p[0] = two >> 4; p[1] = two & 15;
        }
        at += 2;
    }
    res_close(V16(LARGE_FACES + f));
    uint8_t *to = faces[number(f)][0], *grey = faces[number(f)][1];
    for (int v = 0; v < FACE; v++) for (int u = 0; u < FACE; u++, to++, grey++) {
        if (!u || !v || u == FACE - 1 || v == FACE - 1) { *to = *grey = FRAME_COLOUR; continue; }
        int sum[3] = { 0, 0, 0 }, n = 0;
        for (int b = y + (v - 1) * size / 30; b < y + v * size / 30; b++) for (int a = x + (u - 1) * size / 30; a < x + u * size / 30; a++, n++) {
            const uint8_t c = pixels[b * LARGE + a];
            if (c) for (int k = 0; k < 3; k++) sum[k] += own[c * 3 + k];
        }
        for (int k = 0; k < 3; k++) sum[k] /= n;
        *to = nearest(map, sum);
        sum[0] = sum[1] = sum[2] = (sum[0] * 3 + sum[1] * 6 + sum[2]) / 10;
        *grey = nearest(map, sum);
    }
}

int boss_faces_made;
void boss_again(void) { boss_faces_made = 0; boss = (Boss){ 0, 0 }; }

void boss_faces_make(void)
{
    if (boss_faces_made) return;
    face_make(BALROG, 28, 18, 76);
    face_make(VEGA, 6, 26, 72);
    face_make(SAGAT, 14, 22, 80);
    face_make(M_BISON, 20, 24, 88);
    boss_faces_made = 1;
}

void boss_face_draw(uint8_t f, int grey, int x, int y)
{
    const uint16_t block = mem_alloc_evict(FACE * FACE);
    if (!block) return;
    const uint16_t seg = mem_lock(block);
    for (int i = 0; i < FACE * FACE; i++) SET8(seg, i, faces[number(f)][grey][i]);
    gfx_draw_solid(seg, 0, x, y, FACE, FACE);
    mem_unlock(block, CHANGED);
    mem_free(block);
}

/* ---- the ending ---- */

/* the game has none for them: his face, and the two things he says when he wins */
void boss_ending(uint8_t f)
{
    music_back();
    music_play(5);
    for (int i = 0; i < 2; i++) {
        fade_out();
        screen_clear();
        select_face(f, LARGE_FACES, 96, 8, 0x3030, OBJ_FLIP_X, 0);
        gfx_show();
        fade_in();
        type_text(winner_text(f, i), 1, 144, 26);
        pause_for(5);
    }
}
