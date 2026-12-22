/* end.c - pictures with a text typed under them: the endings, and the question from the manual */
#include "memory.h"
#include "watch.h"
#include "gme.h"
#include "boss.h"

/* ---- texts in lines ---- */
/* set, but not used */
#define typed_x V16(0x45A2)
#define typed_y V16(0x45A4)
#define block_x V16(0x4E38)

/* the characters of the next word, with the spaces before it */
uint8_t word_length(uint16_t text)
{
    uint8_t n = 0;
    while (V8(text + n) && V8(text + n) <= ' ') n++;
    while (V8(text + n) > ' ') n++;
    return n;
}

/* `wide` characters at most in each. slowly: 6 screens for each character */
static void text_in_lines(uint16_t text, uint16_t left, uint16_t y, uint8_t wide, int slowly)
{
    uint16_t x = left;
    uint8_t used = 0;
    for (;;) {
        uint8_t word = word_length(text);
        if (!word) return;
        if ((uint8_t)(used + word) > wide) {    /* a new line */
            used = 0;
            x = left;
            y += 12;
            while (V8(text) == ' ') text++;
            continue;
        }
        used += word;
        while (word--) {
            x = font_char(V8(text++), x, y, CLEAR | FONT_TEXT);
            if (!slowly) continue;
            for (int i = 0; i < 6; i++) gfx_wait_retrace();
            gfx_show();
        }
    }
}

void type_text(uint16_t text, uint16_t x, uint16_t y, uint8_t wide)
{
    typed_x = x;
    typed_y = y;
    text_in_lines(text, x, y, wide, 1);
}

/* all at once */
void text_block(uint16_t text, uint16_t x, uint16_t y, uint8_t wide)
{
    block_x = x;
    text_in_lines(text, x, y, wide, 0);
}

/* ---- the endings ---- */
/* lists, by fighter. 0 ends them */
typedef struct __attribute__((packed, may_alias)) { uint16_t text, picture, text_y; } Scene;
#define ending_scenes(f) ((Scene *)&V8(V16(0x45AC + (f))))
typedef struct __attribute__((packed, may_alias)) { uint16_t res, wide, high, palette; } Picture;
#define picture_now V16(0x45AA)         /* resource */
#define picture_x V16(0x45A6)
#define picture_y V16(0x45A8)

/* When it is there already it is drawn again, without the text */
void story_picture(uint16_t record)
{
    const Picture *p = (Picture *)&V8(record);
    const int same = p->res == picture_now;
    if (!same) fade_out();
    screen_clear();
    if (!same) { picture_x = 160 - (p->wide >> 1); picture_y = 0; }
    gfx_draw_res(p->res, picture_x, picture_y, p->wide, p->high);
    pal_load(p->palette, 0x20, 0xE0);
    gfx_show();
    if (!same) fade_in();
    picture_now = p->res;
}

/* that of the winner's fighter. On the lower levels only a word that it was easy */
void ending(const Side *winner)
{
    if (winner->level < 3) {
        fade_out();
        picture(LIN_EASYMESS, PAL_EASYMESS);
        pause_for(20);
        return;
    }
    if (IS_BOSS(winner->fighter)) { boss_ending(winner->fighter); return; }
    music_back();
    music_play(5);
    picture_now = 0;
    for (const Scene *s = ending_scenes(winner->fighter); s->text; s++) {
        story_picture(s->picture);
        type_text(s->text, 2, s->text_y, 26);
        pause_for(5);
    }
}

/* ---- reading a line ---- */

int line_read(uint16_t x, uint16_t y, uint16_t font, int most, int first, void (*keep)(int at, uint8_t c))
{
    int n = 0;
    WATCH(WATCH_TYPING, 1);
    for (;;) {
        idle();
        const uint8_t c = key_char();
        if (c == '\r') { WATCH(WATCH_TYPING, 0); return n; }
        if (c == '\b' && n) {
            x = font_char(' ', x, y, font) - 20;
            keep(--n, 0);
        } else if (c >= first && c <= 0x7E && n < most) {
            x = font_char(c, x, y, font);
            keep(n++, c);
            continue;
        }
        font_char(blink_slow == 0xFF ? '_' : ' ', x, y, font);
        gfx_show();
    }
}

/* ---- the question from the manual, once each time the game is started ---- */
#define EXTRAS_NAME 0x4E40              /* EXTRAS.SF2, with the questions */
#define question_file V16(0x4E3A)
#define question_count V16(0x4E3C)
#define answer_length V8(0x4E3F)
/* a question: how long it is, page, line and word, then the word that is there, mixed with these four */
#define RECORD 0x4F0C
#define KEY 0x4EF4                      /* the four */
#define ANSWER 0x4EF8                   /* what is typed, mixed the same way */
#define QUESTION 0x4E4B                 /* with %p, %l and %w */
#define QUESTION_FILLED 0x4E74

void question_open(void)
{
    const int file = file_open(EXTRAS_NAME);
    if (file < 0) game_exit(0xCCD);     /* can't read EXTRAS.SF2 */
    question_file = file;
}

/* a number without zeros in front. Returns the end of it */
uint16_t number_short(uint32_t n, int digits, uint16_t to)
{
    uint8_t digit[256];
    int started = 0;
    for (int i = digits; i-- > 0; n /= 10) digit[i & 255] = '0' + n % 10;
    for (int i = 0; i < digits; i++) {
        if (digit[i] != '0' || i == digits - 1) started = 1;
        if (started) V8(to++) = digit[i];
    }
    V8(to) = 0;
    return to;
}

/* read question n, one after the other: each has its own length */
static void question_find(uint16_t n)
{
    file_seek(question_file, 2);
    while (n--) {
        file_read(question_file, game_dseg, RECORD, 4);
        file_read(question_file, game_dseg, RECORD + 4, (uint8_t)(V8(RECORD) - 4));
    }
}

/* choose one and show it (_manDispPos). The answer goes in row 176, which is cleared: the
 * original goes on past the edge, by a count it never set */
void question_draw(void)
{
    uint16_t n, to = QUESTION_FILLED;
    for (int x = 20; x < 320;) x = font_char(' ', x, 176, SOLID | FONT_LARGE);
    if (question_count < 15) game_exit(0xCAA);
    do n = (rand_next() & 0xFFF) | 1; while (n >= question_count);
    question_find(n);
    for (int i = 0; i < 4; i++) V8(KEY + i) = V8(RECORD + i);
    for (uint16_t from = QUESTION;;) {
        const uint8_t c = V8(from++);
        if (c != '%') {
            V8(to++) = c;
            if (!c) break;
            continue;
        }
        switch (V8(from++) | 0x20) {
        case 'p': to = number_short(V8(KEY + 1), 4, to); break;
        case 'l': to = number_short(V8(KEY + 2), 4, to); break;
        case 'w': to = number_short(V8(KEY + 3), 4, to); break;
        default: fatal(0x9631);         /* Illegal '%' option */
        }
    }
    text_block(QUESTION_FILLED, 4, 128, 26);
}

static void keep_answer(int at, uint8_t c)
{
    if (c >= 'a' && c <= 'z') c -= 32;
    V8(ANSWER + at) = c ? c ^ V8(KEY + at) : 0;
}

void question_read(void)
{
    int n;
    key_clear_all();
    do n = line_read(60, 176, SOLID | FONT_LARGE, 20, '!', keep_answer); while (!n);
    answer_length = n;
}

int question_right(void)
{
    if ((uint8_t)(answer_length + 5) != V8(RECORD)) return 0;
    for (int i = 0; i < answer_length; i++) if (V8(ANSWER + i) != V8(RECORD + 4 + i)) return 0;
    return 1;
}

/* three tries, and then the game ends */
void manual_check(void)
{
    if (in_demo == 0xFF || question_answered == 0xFF) return;
    question_open();
    for (int tries = 3;;) {
        fade_out();
        screen_clear();
        logo_background();
        pal_grey(0x70, 0x90);
        question_draw();
        gfx_show();
        fade_in();
        question_read();
        if (question_right()) break;
        if (!--tries) { game_exit(0xCA8); return; }
    }
    file_close(question_file);
    question_answered = 0xFF;
}
