/* sco.c - scores: the line at the top, the table of the highest, and the health bars */
#include "memory.h"
#include "gme.h"

/* ---- the line at the top ---- */
#define high_score_changed V8(0x42DA)   /* FFh: its text has to be made again */
#define TEXT_LENGTH 12
#define TEXT_NOTHING 0x428F
#define TEXT_PRESS_FIRE 0x42A7
#define TEXT_PAUSED 0x429B
#define TEXT_SCORE_1 0x4275             /* 1PLR and 7 digits */
#define TEXT_SCORE_2 0x4282
#define TEXT_TOP_1 0x42C0               /* what is there now: one of these */
#define TEXT_TOP_2 0x42CD
#define TEXT_HIGH 0x42B3                /* HIGH and 7 digits */

void scores_init(void)                  /* (_scoInit) */
{
    high_score_changed = 0xFF;
    if (!str_add(TEXT_HIGH, 112, 1, CLEAR | FONT_SMALL)) fatal(0x8249); /* Out of string space (HIGH) */
    if (!str_add(TEXT_TOP_1, 8, 1, CLEAR | FONT_SMALL)) fatal(0x825D);  /* Out of string space (PLR1) */
    if (!str_add(TEXT_TOP_2, 216, 1, CLEAR | FONT_SMALL)) fatal(0x8271);        /* Out of string space (PLR2) */
    score_lines();
}

/* a player's part: his score, or what blinks there */
void score_line(int player)
{
    Player *p = player ? player_2 : player_1;
    const uint16_t top = player ? TEXT_TOP_2 : TEXT_TOP_1, score = player ? TEXT_SCORE_2 : TEXT_SCORE_1;
    uint16_t text = score;
    if (is_paused == 0xFF || !controls_of(player)->kind) {
        text = is_paused == 0xFF ? TEXT_PAUSED : in_demo == 0xFF ? TEXT_PRESS_FIRE : TEXT_NOTHING;
        if (blink_slow != 0xFF) text = TEXT_NOTHING;
    } else if (p->flags & P_SCORE_CHANGED) {
        num_to_text(p->score, 7, score + 5);
        p->flags &= ~P_SCORE_CHANGED;
    }
    for (int i = 0; i < TEXT_LENGTH; i++) V8(top + i) = V8(text + i);
}

// @lift 827B near junk flags
/* bring it up to date */
void score_lines(void)
{
    if (high_score_changed == 0xFF) {
        num_to_text(high_score, 7, TEXT_HIGH + 5);
        high_score_changed = 0;
    }
    score_line(0);
    score_line(1);
}

/* ---- points ---- */

void score_add(Player *p, uint16_t points)
{
    p->score += points;
    if (p->score > high_score) {
        high_score = p->score;
        high_score_changed = 0xFF;
    }
    p->flags |= P_SCORE_CHANGED;
}

void score_hit(Player *by, Player *hit)
{
    const uint8_t fighter = V8(by->obj + OBJ_FIGHTER);
    score_add(by, fighter_info(fighter, 8, hit->hit_by));
}

/* ---- the table of high scores ---- */
typedef struct __attribute__((packed, may_alias)) {
    char place[4];                      /* "1ST " */
    char name[10];
    uint32_t score;
} HighScore;
#define high_score_at(i) ((HighScore *)&V8(0x4202) + (i))
enum { HIGH_SCORES = 5 };
/* the file has the high score and the table */
#define SCORES_NAME 0x4268              /* HIGHSCOR.SF2 */
#define SCORES 0x41FE
#define SCORES_SIZE (4 + HIGH_SCORES * sizeof(HighScore))
#define scores_file V16(0x4266)
#define TEXT_RANKING 0x42EF
#define TEXT_YOUR_NAME 0x42FD
#define TEXT_ANON 0x42E5                /* for those who type no name */
#define NEW_NAME 0x42DB

void scores_load(void)
{
    const int file = file_open(SCORES_NAME);
    if (file < 0) return;
    scores_file = file;
    if (file_size(file) == SCORES_SIZE) file_read(file, game_dseg, SCORES, SCORES_SIZE);
    file_close(file);
}

void scores_save(void)
{
    const int file = file_create(SCORES_NAME);
    if (file < 0) return;
    scores_file = file;
    file_write(file, game_dseg, SCORES, SCORES_SIZE);
    file_close(file);
}

void high_scores_show(void)
{
    font_text(TEXT_RANKING, 95, 20, CLEAR | FONT_LARGE);
    for (int i = 0; i < HIGH_SCORES; i++) {
        const HighScore *h = high_score_at(i);
        const uint16_t y = 56 + i * 24;
        font_text(address_of(h->place), 30, y, CLEAR | FONT_LARGE);
        number_draw(h->score, 7, 110, y);
        font_text(address_of(h->name), 210, y, CLEAR | FONT_LARGE);
    }
}

static void keep_name(int at, uint8_t c) { V8(NEW_NAME + at) = c; }

/* ask for a name, and show the table */
void high_score_enter(uint32_t score)
{
    int place = 0;
    while (place < HIGH_SCORES && score <= high_score_at(place)->score) place++;
    if (place == HIGH_SCORES) return;
    for (int i = HIGH_SCORES - 1; i > place; i--) {
        for (int c = 0; c < 10; c++) high_score_at(i)->name[c] = high_score_at(i - 1)->name[c];
        high_score_at(i)->score = high_score_at(i - 1)->score;
    }
    high_score_at(place)->score = score;
    fade_out();
    screen_clear();
    logo_background();
    pal_grey(0x70, 0x90);
    font_text(TEXT_YOUR_NAME, 28, 112, CLEAR | FONT_TEXT);
    gfx_show();
    fade_in();
    key_clear_all();
    const int n = line_read(115, 144, SOLID | FONT_LARGE, 9, ' ', keep_name);
    if (n) V8(NEW_NAME + n) = 0;
    text_copy(n ? NEW_NAME : TEXT_ANON, address_of(high_score_at(place)->name));
    high_scores_screen();
}

/* ---- the health bars ---- */
#define BARS 0x4316                     /* what extras_add is given for them */
#define bars_extra V16(0x4314)          /* and what it gave */
enum { BAR_WIDE = 128, BAR_Y = 14, BAR_HIGH = 8, COLOUR_HEALTH = 0x1E1E, COLOUR_LOST = 0x1B1B, COLOUR_FRAME = 0x1F1F };

void bars_init(void)                    /* (_damInit) */
{
    low_health = 0;
    bars_extra = extras_add(BARS);
    if (!bars_extra) fatal(0x8517);     /* Out of draw/restore space */
}

static void part(uint16_t x, uint16_t wide, uint16_t colours) { if (wide) gfx_box(x, BAR_Y, wide, BAR_HIGH, colours); }

/* What is shown goes after the true health by 3 a frame. The bars are lost from the middle of the
 * screen for the first player and from the outside for the second */
void health_bar(Player *p, uint16_t x)
{
    const int second = V8(p->obj + OBJ_PLAYER) != 0;
    const int health = (int8_t)p->health;
    int now = (int8_t)p->health_shown;
    if (now < health) now = now + 3 < health ? now + 3 : health;
    else if (now > health) now = now - 3 > health ? now - 3 : health;
    p->health_shown = p->health_drawn = now;
    const uint8_t left = now == 100 ? BAR_WIDE : (uint8_t)((uint32_t)(uint16_t)now * 0x8000 / 0x6400), lost = BAR_WIDE - left;
    if (second) {
        part(x, left, COLOUR_HEALTH);
        part(x + left, lost, COLOUR_LOST);
    } else {
        part(x, lost, COLOUR_LOST);
        part(x + lost, left, COLOUR_HEALTH);
    }
    gfx_box(x, BAR_Y - 1, BAR_WIDE, 1, COLOUR_FRAME);
    gfx_box(x, BAR_Y + BAR_HIGH, BAR_WIDE, 1, COLOUR_FRAME);
    gfx_box(second ? x + BAR_WIDE : x - 1, BAR_Y, 1, BAR_HIGH, COLOUR_FRAME);
}

/* the mark of a round won */
void win_mark(const Side *s, uint16_t x) { if (s->wins) sprite_draw(SPR_WON1LOGO, x, 10, 0, 0); }

// @lift 8709 near junk ax bx cx dx si flags
/* KO, which would flash */
void ko_sign(void) { gfx_draw_res(low_health == 0xFF && blink_fast != 0xFF ? LIN_KOF : LIN_KO, 152, 11, 16, 14); }

void bar_name(const Player *p, uint16_t x)
{
    if (!(p->flags & P_ABSENT)) font_text(fighter_name(V8(p->obj + OBJ_FIGHTER)), x, 27, CLEAR | FONT_SMALL);
}

// @lift 8521 near junk ax bx cx dx si di bp flags
/* all of it, over each frame of the fight. The bonus stages have only the names */
void bars_draw(void)
{
    if (stage < CARS) {
        health_bar(player_1, 24);
        win_mark(side_1, 4);
        health_bar(player_2, 168);
        win_mark(side_2, 300);
        ko_sign();
    }
    bar_name(player_1, 24);
    bar_name(player_2, 296 - name_length(V8(player_2->obj + OBJ_FIGHTER)) * 8);
}
