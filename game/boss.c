/* boss.c - an extra: what the four bosses need to be played (boss.h) */
#include "x86.h"
#include "fight.h"
#include "gme.h"
#include "boss.h"
#include <string.h>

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

static int number(uint8_t f) { return (f - 0x10) >> 1; }

uint8_t boss_move(uint8_t f, int state, int kick, int strength, int near)
{
    if (near && !kick && strength != BOSS_LIGHT && state == STANDS && (f == 0x12 || f == 0x16)) return BOSS_THROW;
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
    { 0x10, 0x34, CHARGE_ANY },         /* the dash */
    { 0x12, 0x34, CHARGE_UP_KICK },     /* the climb and dive */
    { 0x14, 0x34, ROLL_PUNCH },         /* the high shot */
    { 0x14, 0x36, ROLL_KICK },          /* the low one */
    { 0x14, 0x35, RISE_PUNCH }, { 0x14, 0x35, RISE_PUNCH_2 },
    { 0x16, 0x34, CHARGE_PUNCH },       /* the burning dive */
    { 0x16, 0x35, CHARGE_KICK },        /* the somersault kick */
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
        { 0x10, 0x03, 0x08 }, { 0x10, 0x0B, 0x08 }, { 0x10, 0x02, 0x11 }, { 0x10, 0x08, 0x11 }, { 0x10, 0x0A, 0x11 }, { 0x10, 0x34, 0x11 },
        { 0x12, 0x05, 0x08 }, { 0x12, 0x21, 0x0A }, { 0x12, 0x10, 0x11 }, { 0x12, 0x34, 0x11 },
        { 0x14, 0x00, 0x0A }, { 0x14, 0x09, 0x0A }, { 0x14, 0x12, 0x08 }, { 0x14, 0x21, 0x0A }, { 0x14, 0x08, 0x11 }, { 0x14, 0x10, 0x11 },
        { 0x14, 0x20, 0x11 }, { 0x14, 0x34, 0x08 }, { 0x14, 0x36, 0x08 }, { 0x14, 0x35, 0x13 },
        { 0x16, 0x00, 0x0A }, { 0x16, 0x08, 0x0A }, { 0x16, 0x21, 0x0A }, { 0x16, 0x09, 0x11 }, { 0x16, 0x20, 0x11 }, { 0x16, 0x34, 0x11 },
    };
    if (move == BOSS_THROW) return 0x19;
    for (unsigned i = 0; i < sizeof DAMAGE / sizeof *DAMAGE; i++) if (DAMAGE[i].f == f && DAMAGE[i].move == move) return DAMAGE[i].points;
    return 0x0D;
}

/* ---- the small faces ---- */
#define FACE 32
#define LARGE 128
#define LARGE_FACES 0x43E8
#define FACE_PALETTES 0x4430
#define MAP_PALETTE 0xF2B1              /* the colours from 70h, also those of the small faces */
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
    si = MAP_PALETTE; res_open(); for (int i = 0; i < 432; i++) map[i] = M8(es, i); si = MAP_PALETTE; res_close();
    si = V16(FACE_PALETTES + f); res_open(); for (int i = 0; i < 48; i++) own[i] = M8(es, i); si = V16(FACE_PALETTES + f); res_close();
    si = V16(LARGE_FACES + f);
    res_open();
    const int wide = M8(es, 0), high = M8(es, 1);
    memset(pixels, 0, sizeof pixels);
    for (int at = 0, from = 2; at < wide * high;) {
        const uint8_t two = M8(es, from++);
        if (!two) { at += M8(es, from++) * 2; continue; }
        if (at / wide < LARGE && at % wide + 1 < LARGE) { uint8_t *p = pixels + at / wide * LARGE + at % wide; p[0] = two >> 4; p[1] = two & 15; }
        at += 2;
    }
    si = V16(LARGE_FACES + f);
    res_close();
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

void boss_faces_make(void)
{
    static int made;
    if (made) return;
    Cpu keep = cpu;
    face_make(0x10, 28, 18, 76);
    face_make(0x12, 6, 26, 72);
    face_make(0x14, 14, 22, 80);
    face_make(0x16, 20, 24, 88);
    cpu = keep;
    made = 1;
}

void boss_face_draw(uint8_t f, int grey, int x, int y)
{
    Cpu keep = cpu;
    dx = 0; ax = FACE * FACE;
    mem_alloc_evict();
    if (!get_cf()) {
        const uint16_t block = ax;
        es = block; mem_lock();
        const uint16_t at = es;
        for (int i = 0; i < FACE * FACE; i++) SET8(at, i, faces[number(f)][grey][i]);
        es = at; si = 0; ax = FACE; bx = FACE; cx = x; dx = y;
        gfx_draw_solid();
        es = block; mem_unlock();
        es = block; mem_free();
    }
    cpu = keep;
}

/* ---- the ending ---- */

/* the game has none for them: his face, and the two things he says when he wins */
void boss_ending(uint8_t f)
{
    music_back();
    al = 5;
    music_play();
    for (int i = 0; i < 2; i++) {
        fade_out();
        screen_clear();
        bl = f; di = LARGE_FACES; ax = 4; bp = 0x3030; cx = 96; dx = 8;
        set_cf(0);
        select_face();
        gfx_show();
        fade_in();
        si = V16(0x2924 + f * 2 + i * 2);
        bx = 26; cx = 1; dx = 144;
        type_text();
        ax = 5;
        pause_for();
    }
}
