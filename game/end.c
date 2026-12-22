/* end.c - pictures with a text typed under them: the endings, and the question from the manual */
#include "x86.h"
#include "watch.h"
#include "fight.h"
#include "gme.h"
#include "boss.h"

#define EXTRAS_NAME 0x4E40              /* EXTRAS.SF2, with the questions from the manual */

/* set, but not used */
#define typed_x V16(0x45A2)
#define typed_y V16(0x45A4)
#define block_x V16(0x4E38)
#define ending_scenes(f) V16(0x45AC + (f))

// @lift 9505 near
/* bh: the characters of the next word at si, with the spaces before it */
void word_length(void)
{
    uint16_t s = si;
    bh = 0;
    while ((al = V8(s)) != 0 && al <= ' ') { s++; bh++; }
    while ((al = V8(s)) > ' ') { s++; bh++; }
    flags_logic(bh);
}

// @lift 9720 near
/* the same again */
void word_length_2(void) { word_length(); }

/* the text at si in lines of bl characters at most, from cx, dx. slowly: 6 screens for each */
static void text_in_lines(int slowly)
{
    const uint16_t left = cx;
    uint8_t used = 0;
    bp = CLEAR | FONT_TEXT;
    for (;;) {
        word_length();
        if (!bh) return;
        if ((uint8_t)(used + bh) > bl) {
            used = 0;
            cx = left;
            dx += 12;
            while (V8(si) == ' ') si++;
            if (!V8(si)) return;
            continue;
        }
        used += bh;
        for (; bh; bh--) {
            al = V8(si++);
            if (!al) return;
            regs_font_char();
            if (!slowly) continue;
            for (int i = 0; i < 6; i++) gfx_wait_retrace();
            gfx_show();
        }
    }
}

// @lift 94B7 near junk ax bx cx dx si bp flags
void type_text(void)
{
    typed_x = cx;
    typed_y = dx;
    text_in_lines(1);
}

// @lift 96E3 near junk ax bx cx dx si bp flags
void text_block(void)
{
    block_x = cx;
    text_in_lines(0);
}

/* ---- the endings ---- */
#define picture_now V16(0x45AA)         /* resource */
#define picture_x V16(0x45A6)
#define picture_y V16(0x45A8)

// @lift 9457 near junk ax cx dx si flags
/* the picture si, whose record is at di: resource, width, height, colours. When it is there already it
 * is drawn again, without the text */
void story_picture(void)
{
    const uint16_t b = bx, d = di, res = si;
    const int same = res == picture_now;
    if (!same) fade_out();
    screen_clear();
    if (!same) { picture_x = 160 - (V16(d + 2) >> 1); picture_y = 0; }
    ax = V16(d + 2); bx = V16(d + 4); cx = picture_x; dx = picture_y; si = res;
    regs_gfx_draw_res();
    si = V16(d + 6); bx = 0x20; cx = 0xE0;
    regs_pal_load();
    gfx_show();
    if (!same) fade_in();
    picture_now = res;
    di = d; bx = b;
}

// @lift 93D8 near nocheck
/* that of the fighter bl, for the side si. On the lower four levels only a word that it was easy */
void ending(void)
{
    if (s_level(si) < 3) {
        fade_out();
        picture(LIN_EASYMESS, PAL_EASYMESS);
        ax = 20;
        pause_for();
        return;
    }
    const uint8_t f = bl;
    if (IS_BOSS(f)) { boss_ending(f); return; }
    music_back();
    al = 5;
    music_play();
    picture_now = 0;
    for (uint16_t scene = ending_scenes(f); V16(scene); scene += 6) {   /* text, picture, height of the text */
        di = V16(scene + 2);
        si = V16(di);
        story_picture();
        cx = 2; dx = V16(scene + 4); si = V16(scene); bx = 26;
        type_text();
        ax = 5;
        pause_for();
    }
}

/* ---- the question from the manual, once each time the game is started ---- */
#define question_file V16(0x4E3A)
#define question_count V16(0x4E3C)
#define answer_length V8(0x4E3F)
#define RECORD 0x4F0C                   /* length, page, line, word, then the word */
#define KEY 0x4EF4                      /* the first 4 of it. The word is mixed with them */
#define ANSWER 0x4EF8                   /* what is typed, mixed the same way */
#define QUESTION 0x4E4B                 /* with %p, %l and %w */
#define QUESTION_FILLED 0x4E74

// @lift 965A near junk ax bx dx flags
void question_open(void)
{
    dx = EXTRAS_NAME;
    regs_file_open();
    if (get_cf()) game_exit(0xCCD);     /* can't read EXTRAS.SF2 */
    question_file = ax;
}

// @lift 9762 near junk flags
/* dx:ax as up to cx digits at es:di, without zeros in front, and leave di after them and a 0 */
void number_short(void)
{
    uint32_t n = (uint32_t)dx << 16 | ax;
    uint8_t digit[256];
    int started = 0;
    for (int i = cx; i-- > 0; n /= 10) digit[i & 255] = '0' + n % 10;
    for (int i = 0; i < cx; i++) {
        if (digit[i] != '0' || i == cx - 1) started = 1;
        if (started) SET8(es, di++, digit[i]);
    }
    SET8(es, di++, 0);
}

// @lift 9587 near junk ax bx cx dx si di bp es flags
/* choose one and show it (_manDispPos) */
void question_draw(void)
{
    bp = SOLID | FONT_LARGE; dx = 176; cx = 20;
    do { al = ' '; regs_font_char(); } while (--bx);
    if (question_count < 15) game_exit(0xCAA);
    do { regs_rand_next(); ax = (ax & 0xFFF) | 1; } while (ax >= question_count);
    const uint16_t n = ax;
    cx = 0; dx = 2; bx = question_file;
    regs_file_seek();
    for (int i = 0; i < n; i++) {
        dx = ds; ax = RECORD; cx = 4; bx = question_file;
        regs_file_read();
        cx = (uint8_t)(V8(RECORD) - 4); dx = ds; ax = RECORD + 4; bx = question_file;
        regs_file_read();
    }
    for (int i = 0; i < 4; i++) V8(KEY + i) = V8(RECORD + i);
    es = data_seg;
    di = QUESTION_FILLED;
    for (uint16_t s = QUESTION;;) {
        const uint8_t c = V8(s++);
        if (c != '%') { V8(di++) = c; if (c) continue; break; }
        const uint8_t what = V8(s++) | 0x20;
        if (what != 'p' && what != 'l' && what != 'w') fatal(0x9631); /* Illegal '%' option */
        ax = V8(KEY + (what == 'p' ? 1 : what == 'l' ? 2 : 3));
        dx = 0; cx = 4;
        number_short();
        di--;
    }
    bx = 26; cx = 4; dx = 128; si = QUESTION_FILLED;
    text_block();
}

/* Read a line at cx, dx in font bp: up to `most` characters from `first` to 7Eh. keep() is called for
 * each, and with 0 for one taken back. Returns the length */
int line_read(int most, int first, void (*keep)(int at, uint8_t c))
{
    int n = 0;
    const uint16_t y = dx, font = bp;
    uint16_t x = cx;
    WATCH(WATCH_TYPING, 1, 0, 0, 0);
    for (;;) {
        idle();
        regs_key_char();
        uint8_t c = al;
        bp = font; cx = x; dx = y;
        if (c == '\r') { WATCH(WATCH_TYPING, 0, 0, 0, 0); return n; }
        if (c == '\b' && n) {
            al = ' ';
            regs_font_char();
            x = cx - 20;
            keep(--n, 0);
        } else if (c >= first && c <= 0x7E && n < most) {
            al = c;
            regs_font_char();
            x = cx;
            keep(n++, c);
            continue;
        }
        cx = x;
        al = blink_slow == 0xFF ? '_' : ' ';
        regs_font_char();
        gfx_show();
    }
}

static void keep_answer(int at, uint8_t c)
{
    if (c >= 'a' && c <= 'z') c -= 32;
    V8(ANSWER + at) = c ? c ^ V8(KEY + at) : 0;
}

// @lift 966D near nocheck
void question_read(void)
{
    const uint16_t c = cx;
    regs_key_clear_all();
    int n;
    do {
        bp = SOLID | FONT_LARGE; cx = 60; dx = 176;
        n = line_read(20, 0x21, keep_answer);
    } while (!n);
    answer_length = n;
    cx = c;
}

// @lift 973B near junk si di es zf
/* carry: it is wrong */
void question_check(void)
{
    int right = (uint8_t)(answer_length + 5) == V8(RECORD);
    for (int i = 0; right && i < answer_length; i++) right = V8(ANSWER + i) == V8(RECORD + 4 + i);
    set_cf(!right);
}

// @lift 9520 near nocheck
/* three tries, and then the game ends */
void manual_check(void)
{
    if (in_demo == 0xFF || question_answered == 0xFF) return;
    Cpu keep = cpu;
    question_open();
    for (int tries = 3;;) {
        fade_out();
        screen_clear();
        logo_background();
        bx = 0x70; cx = 0x90;
        regs_pal_grey();
        question_draw();
        gfx_show();
        fade_in();
        question_read();
        question_check();
        if (!get_cf()) break;
        if (!--tries) { game_exit(0xCA8); return; }
    }
    bx = question_file;
    regs_file_close();
    question_answered = 0xFF;
    cpu = keep;
}
