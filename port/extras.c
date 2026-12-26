/* extras.c - the extras' settings and their menu (extras.h) */
#include "extras.h"
#include "chat.h"
#include "net.h"
#include "port.h"
#include "file.h"
#include "state.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define AS_ORIGINALLY { .speed = 100, .music = 10, .effects = 10 }
static const Extras as_original = AS_ORIGINALLY;
Extras extras = AS_ORIGINALLY;
int menu_open;
int six_ruled = -1;
int six_buttons(void) { return six_ruled < 0 ? extras.six : six_ruled; }

static const char *const players[] = { "OFF", "PLAYER 1", "PLAYER 2", "BOTH" };
static const char *const opponents[] = { "OFF", "RYU", "E.HONDA", "BLANKA", "GUILE", "KEN", "CHUN LI", "ZANGIEF", "DHALSIM", "BALROG",
    "VEGA", "SAGAT", "M.BISON" };       /* as the faces are on the screen */

static const char *const screens[] = { "OFF", "SCANLINES", "CRT", "CURVED CRT" };
static const char *const motions[] = { "OFF", "MOVEMENT", "POSES TOO" };
static const char *const reverbs[] = { "OFF", "ROOM", "HALL" };
static const char *const colours[] = { "ORIGINAL", "VIVID", "SOFT", "WARM", "GREY", "AMBER", "GREEN" };

static const struct { const char *label, *name; int *v, most, least, step; const char *const *names; } items[] = {
    { "SIX BUTTONS", "six", &extras.six, 1, 0, 1 },
    { "PLAY AS BOSSES", "bosses", &extras.bosses, 1, 0, 1 },
    { "TRAINING", "training", &extras.training, 1, 0, 1 },
    { "REWIND", "rewind", &extras.rewind, 1, 0, 1 },
    { "GAME SPEED", "speed", &extras.speed, 150, 50, 10 },
    { "HIT STOP", "stop", &extras.stop, 1, 0, 1 },
    { "RUMBLE", "rumble", &extras.rumble, 1, 0, 1 },
    /* the page for the picture */
    { "WIDE SCREEN", "wide", &extras.wide, 1, 0, 1 },
    { "SMOOTH MOTION", "smooth", &extras.smooth, 2, 0, 1, motions },
    { "WHOLE PIXELS", "whole", &extras.whole, 1, 0, 1 },
    { "ROUND EDGES", "edges", &extras.edges, 1, 0, 1 },
    { "SCREEN", "lines", &extras.screen, 3, 0, 1, screens },
    { "COLOURS", "colours", &extras.colours, 6, 0, 1, colours },
    { "HIT FLASH", "flash", &extras.flash, 1, 0, 1 },
    { "SHAKE", "shake", &extras.shake, 1, 0, 1 },
    { "MY PICTURES", "pictures", &extras.pictures, 1, 0, 1 },
    /* the page for the sound */
    { "MUSIC", "music", &extras.music, 10, 0, 1 },
    { "EFFECTS", "effects", &extras.effects, 10, 0, 1 },
    { "EFFECTS TOGETHER", "many", &extras.many, 1, 0, 1 },
    { "REVERB", "reverb", &extras.reverb, 2, 0, 1, reverbs },
    { "MY MUSIC", "tracks", &extras.tracks, 1, 0, 1 },
    /* the page of cheats */
    { "NEVER HURT", "hurt", &extras.never_hurt, 3, 0, 1, players },
    { "ONE HIT WINS", "onehit", &extras.one_hit, 3, 0, 1, players },
    { "NEXT OPPONENT", "opponent", &extras.opponent, 12, 0, 1, opponents },
    { "ENDLESS CREDITS", "credits", &extras.credits, 1, 0, 1 },
    { "SAME FIGHTERS", "same", &extras.same, 1, 0, 1 },
    { "HEALTH KEYS", "healthkeys", &extras.health_keys, 1, 0, 1 },
};
#define ALL_ITEMS ((int)(sizeof items / sizeof *items))
enum { CHEATS = 6, LOOKS = 9, SOUNDS = 5, ITEMS = ALL_ITEMS - CHEATS - LOOKS - SOUNDS };

/* the gamepads' buttons */
#define USUAL { { 1, 1, 2, 2 }, { 1, 2, 4, 5, 0, 3, 0, 6 } }
static const uint8_t usual[2][PAD_BUTTONS] = USUAL;
uint8_t pad_does[2][2][PAD_BUTTONS] = { USUAL, USUAL };
static int which_pad;
static uint8_t *pad_buttons(void) { return pad_does[which_pad][!!six_buttons()]; }

int fight_slot, menu_asks;
char my_name[NET_NAME], join_address[NET_ADDRESS], net_lines[NET_LINES][40];

/* a word to the player, over the game */
static char said_text[48]; static int said_for;
void menu_say(const char *text) { snprintf(said_text, sizeof said_text, "%s", text); said_for = *text ? 80 + (int)strlen(text) * 5 : 1; }
int menu_said(void) { return said_for && !--said_for; }

/* ---- the command line ----
 * --six-buttons, --speed=120 or --screen=curved-crt: an item's label, and its value as in the menu. It counts until the
 * player changes it in the menu, and the file keeps the value from before */
static struct { int on, v, before; } given[ALL_ITEMS];

/* only letters and digits count */
static int same_word(const char *a, const char *b, size_t n)
{
    const char *const end = a + n;
    for (;;) {
        while (a < end && !isalnum((uint8_t)*a)) a++;
        while (*b && !isalnum((uint8_t)*b)) b++;
        if (a == end || !*b) return a == end && !*b;
        if (toupper((uint8_t)*a++) != *b++) return 0;
    }
}

int extras_argument(const char *s)
{
    const char *const is = strchr(s, '='), *const value = is ? is + 1 : "ON";
    const size_t n = is ? (size_t)(is - s) : strlen(s);
    for (int i = 0; i < ALL_ITEMS; i++) if (same_word(s, items[i].label, n)) {
        int v = -1, end = 0;
        if (items[i].names) { for (int k = 0; k <= items[i].most; k++) if (same_word(value, items[i].names[k], strlen(value))) v = k; }
        else if (items[i].most == 1) v = same_word(value, "ON", strlen(value)) ? 1 : same_word(value, "OFF", strlen(value)) ? 0 : -1;
        else if (sscanf(value, "%4d%n", &v, &end) != 1 || value[end]) v = -1;
        if (v < items[i].least || v > items[i].most) return 0;
        given[i].on = 1;
        given[i].v = v;
        return 1;
    }
    return 0;
}

static size_t as_argument(char *to, size_t most, const char *s)
{
    size_t n = 0;
    for (; *s && n + 1 < most; s++) if (*s != '.') to[n++] = *s == ' ' ? '-' : (char)tolower((uint8_t)*s);
    to[n] = 0;
    return n;
}

void extras_usage(char *to, size_t most)
{
    size_t n = 0;
    char s[32];
    for (int i = 0; i < ALL_ITEMS && n + 200 < most; i++) {
        as_argument(s, sizeof s, items[i].label);
        n += (size_t)snprintf(to + n, most - n, "  --%s", s);
        if (items[i].names) for (int k = 0; k <= items[i].most; k++) {
            as_argument(s, sizeof s, items[i].names[k]);
            n += (size_t)snprintf(to + n, most - n, "%c%s", k ? '|' : '=', s);
        }
        else if (items[i].most > 1) n += (size_t)snprintf(to + n, most - n, "=%d to %d", items[i].least, items[i].most);
        n += (size_t)snprintf(to + n, most - n, "\n");
    }
}

/* ---- the file ---- */
static char path[1024];

static void load_pad(const char *line)
{
    int n, kind, d[PAD_BUTTONS];
    if (sscanf(line, "pad %d %d %d %d %d %d %d %d %d %d", &n, &kind, d, d + 1, d + 2, d + 3, d + 4, d + 5, d + 6, d + 7) != 2 + PAD_BUTTONS) return;
    if (n < 1 || n > 2 || (kind != 2 && kind != 6)) return;
    for (int b = 0; b < PAD_BUTTONS; b++) if (d[b] < 0 || d[b] > kind) return;
    for (int b = 0; b < PAD_BUTTONS; b++) pad_does[n - 1][kind == 6][b] = (uint8_t)d[b];
}

static void save(void)
{
    FILE *f = path[0] ? file_begin(path) : NULL;
    if (!f) return;
    for (int i = 0; i < ALL_ITEMS; i++) fprintf(f, "%s=%d\n", items[i].name, given[i].on ? given[i].before : *items[i].v);
    fprintf(f, "myname=%s\naddress=%s\n", my_name, join_address);
    for (int i = 0; i < 4; i++) {
        fprintf(f, "pad %d %d", i / 2 + 1, i % 2 ? 6 : 2);
        for (int b = 0; b < PAD_BUTTONS; b++) fprintf(f, " %d", pad_does[i / 2][i % 2][b]);
        fputc('\n', f);
    }
    file_end(f, path, 1);
}

static void load(const char *dir)
{
    char line[128], name[32];
    int v;
    if (!dir) return;
    snprintf(path, sizeof path, "%sextras.txt", dir);
    FILE *f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        load_pad(line);
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "myname=", 7)) snprintf(my_name, sizeof my_name, "%s", line + 7);
        if (!strncmp(line, "address=", 8)) snprintf(join_address, sizeof join_address, "%s", line + 8);
        if (sscanf(line, "%31[a-z]=%d", name, &v) != 2) continue;
        for (int i = 0; i < ALL_ITEMS; i++) if (!strcmp(items[i].name, name) && v >= items[i].least && v <= items[i].most) *items[i].v = v;
    }
    fclose(f);
}

void extras_load(const char *dir)
{
    load(dir);
    for (int i = 0; i < ALL_ITEMS; i++) if (given[i].on) { given[i].before = *items[i].v; *items[i].v = given[i].v; }
}

/* ---- the pages of the menu ----
 * A page is rows, and the first ones (values) have a value to change; the others do something */
enum { MAIN, PICTURE, SOUND, CHEATING, SAVED, PADS, ONLINE, ABOUT, PAGES };
enum { NET_PAGE = ITEMS, LOOK_PAGE, SOUND_PAGE, CHEAT_PAGE, FIGHTS, GAMEPADS, AS_ORIGINAL, GAME_ESC, ABOUT_PAGE, CLOSE, ROWS };
enum { SLOT, SAVE, LOAD, FIGHTS_BACK, FIGHT_ROWS };
enum { WHICH_PAD, FIRST_BUTTON, USUAL_BUTTONS = FIRST_BUTTON + PAD_BUTTONS, PADS_BACK, PAD_ROWS };
enum { MY_NAME, HOST, ADDRESS, JOIN, LEAVE, CHAT, NET_BACK, NET_ROWS };

static int page;
static int typing = -1;                 /* in this row of the Online page */
int menu_typing(void) { return menu_open && typing >= 0; }

typedef struct {
    const char *title;
    int rows, values;
    void (*change)(int row, int by);
    void (*pick)(int row);
    const char *(*text)(int row, char *v, size_t most);     /* its label, and its value in v */
    int first;                          /* of items */
    int at;                             /* the row that is chosen */
} Page;
static Page pages[PAGES];

static void open_page(int which) { page = which; if (which != MAIN) pages[which].at = 0; }

/* items: the main page, the picture, the sound and the cheats */
static void change_item(int row, int by)
{
    const int i = pages[page].first + row, most = items[i].most, least = items[i].least;
    int *const v = items[i].v;
    given[i].on = 0;
    if (most == 1) *v = !*v;
    else if (items[i].names) *v = (*v + most + 1 + by) % (most + 1);
    else { *v += by * items[i].step; if (*v < least) *v = least; if (*v > most) *v = most; }
    save();
}

static const char *item_text(int row, char *v, size_t most)
{
    if (row >= pages[page].values) return "BACK";
    const int i = pages[page].first + row, is = *items[i].v;
    if (items[i].names) snprintf(v, most, "%s", items[i].names[is]);
    else if (items[i].most == 1) snprintf(v, most, "%s", is ? "ON" : "OFF");
    else snprintf(v, most, "%d", is);
    return items[i].label;
}

static void go_to_main(int row) { (void)row; open_page(MAIN); }

static void main_pick(int row)
{
    switch (row) {
    case NET_PAGE: open_page(ONLINE); break;
    case LOOK_PAGE: open_page(PICTURE); break;
    case SOUND_PAGE: open_page(SOUND); break;
    case CHEAT_PAGE: open_page(CHEATING); break;
    case FIGHTS: open_page(SAVED); break;
    case GAMEPADS: open_page(PADS); break;
    case AS_ORIGINAL: extras = as_original; memset(given, 0, sizeof given); save(); break;
    case GAME_ESC: menu_asks = ASK_ESC; menu_open = 0; break;
    case ABOUT_PAGE: open_page(ABOUT); break;
    case CLOSE: menu_open = 0; break;
    }
}

static const char *main_text(int row, char *v, size_t most)
{
    static const char *const labels[] = { "ONLINE", "PICTURE", "SOUND", "CHEATS", "SAVED FIGHTS", "GAMEPAD BUTTONS", "ALL AS THE ORIGINAL", "GAME'S ESC KEY", "ABOUT", "CLOSE" };
    return row < ITEMS ? item_text(row, v, most) : labels[row - ITEMS];
}

/* saved fights */
static void change_slot(int row, int by) { (void)row; fight_slot = (fight_slot + STATES + by) % STATES; }

static void fight_pick(int row)
{
    if (row == FIGHTS_BACK) { open_page(MAIN); return; }
    menu_asks = row == SAVE ? ASK_SAVE : ASK_LOAD;
    menu_open = 0;
}

static const char *fight_text(int row, char *v, size_t most)
{
    static const char *const labels[] = { "SLOT", "SAVE THIS FIGHT", "LOAD", "BACK" };
    if (row == SLOT) snprintf(v, most, "%d", fight_slot + 1);
    if (row == LOAD && !state_text(fight_slot, v, most)) snprintf(v, most, "EMPTY");
    return labels[row];
}

/* the gamepads' buttons */
static void change_pad(int row, int by)
{
    if (row == WHICH_PAD) { which_pad = !which_pad; return; }
    const int n = six_buttons() ? 7 : 3;
    uint8_t *const does = pad_buttons() + row - FIRST_BUTTON;
    *does = (uint8_t)((*does + n + by) % n);
    save();
}

static void pad_pick(int row)
{
    if (row == PADS_BACK) { open_page(MAIN); return; }
    memcpy(pad_buttons(), usual[!!six_buttons()], PAD_BUTTONS);
    save();
}

static const char *pad_text(int row, char *v, size_t most)
{
    static const char *const names[PAD_BUTTONS] = { "X", "Y", "A", "B", "LEFT SHOULDER", "RIGHT SHOULDER", "LEFT TRIGGER", "RIGHT TRIGGER" };
    static const char *const two[] = { "NOTHING", "BUTTON 1", "BUTTON 2" };
    static const char *const six[] = { "NOTHING", "LIGHT PUNCH", "MEDIUM PUNCH", "HEAVY PUNCH", "LIGHT KICK", "MEDIUM KICK", "HEAVY KICK" };
    if (row == USUAL_BUTTONS) return "AS THEY WERE";
    if (row == PADS_BACK) return "BACK";
    if (row == WHICH_PAD) { snprintf(v, most, "%d", which_pad + 1); return "GAMEPAD"; }
    const int does = pad_buttons()[row - FIRST_BUTTON];
    snprintf(v, most, "%s", six_buttons() ? six[does] : two[does]);
    return names[row - FIRST_BUTTON];
}

/* online */
static void net_pick(int row)
{
    switch (row) {
    case MY_NAME: case ADDRESS: typing = row; break;
    case HOST: menu_asks = ASK_HOST; break;
    case JOIN: menu_asks = ASK_JOIN; break;
    case LEAVE: menu_asks = ASK_LEAVE; break;
    case CHAT: menu_asks = ASK_CHAT; break;
    case NET_BACK: open_page(MAIN); break;
    }
}

static const char *net_page_text(int row, char *v, size_t most)
{
    static const char *const labels[] = { "NAME", "HOST A GAME", "ADDRESS", "JOIN THAT ADDRESS", "LEAVE", "CHAT", "BACK" };
    const char *const s = row == MY_NAME ? my_name : row == ADDRESS ? join_address : "";
    const int n = (int)strlen(s), some = (int)most - 2;         /* its end, if it is too long */
    if (*s || row == typing) snprintf(v, most, "%s%s", s + (n > some ? n - some : 0), row == typing ? "_" : "");
    return labels[row];
}

/* about */
static const char *const about[] = {
    "SF2DOSDECOMP " VERSION, "BY WOOTBEER", "GITHUB.COM/WOOTBEER", "",
    "STREET FIGHTER II: CAPCOM", "DOS GAME: U.S. GOLD AND", "CREATIVE MATERIALS", "",
    "SDL2: SAM LANTINGA", "TINYSOUNDFONT: B. SCHELLING", "GENERALUSER GS: S. C. COLLINS", "MUNT: BEELER, FISHER, MIKAYEV", "STB_VORBIS: SEAN BARRETT", "DR_MP3: DAVID REID", "",
    "UNOFFICIAL FAN PROJECT",
};
#define ABOUT_LINES ((int)(sizeof about / sizeof *about))
enum { WEBSITE, ABOUT_BACK, ABOUT_ROWS };

static void about_pick(int row)
{
    if (row == ABOUT_BACK) { open_page(MAIN); return; }
    if (SDL_OpenURL("https://github.com/wootbeer")) menu_say("GITHUB.COM/WOOTBEER");
}

static const char *about_text(int row, char *v, size_t most) { (void)v; (void)most; return row == WEBSITE ? "OPEN GITHUB PAGE" : "BACK"; }

static Page pages[PAGES] = {
    [MAIN] = { "EXTRAS", ROWS, ITEMS, change_item, main_pick, main_text, 0, 0 },
    [PICTURE] = { "PICTURE", LOOKS + 1, LOOKS, change_item, go_to_main, item_text, ITEMS, 0 },
    [SOUND] = { "SOUND", SOUNDS + 1, SOUNDS, change_item, go_to_main, item_text, ITEMS + LOOKS, 0 },
    [CHEATING] = { "CHEATS", CHEATS + 1, CHEATS, change_item, go_to_main, item_text, ITEMS + LOOKS + SOUNDS, 0 },
    [SAVED] = { "SAVED FIGHTS", FIGHT_ROWS, 1, change_slot, fight_pick, fight_text, 0, 0 },
    [PADS] = { "GAMEPAD BUTTONS", PAD_ROWS, USUAL_BUTTONS, change_pad, pad_pick, pad_text, 0, 0 },
    [ONLINE] = { "ONLINE", NET_ROWS, 0, NULL, net_pick, net_page_text, 0, 0 },
    [ABOUT] = { "ABOUT", ABOUT_ROWS, 0, NULL, about_pick, about_text, 0, 0 },
};

/* ---- what the player does in it ---- */
static void end_typing(void) { if (typing >= 0) save(); typing = -1; }

int menu_type(const SDL_Event *e)
{
    int ends;
    if (!menu_typing()) return 0;
    const int size = typing == MY_NAME ? NET_NAME : NET_ADDRESS;
    char *const text = typing == MY_NAME ? my_name : join_address;
    if (!type_event(e, text, size, &ends)) return 0;
    if (ends) end_typing();
    return 1;
}

/* by: 1 or -1 for a value */
static void use_row(int by)
{
    const Page *const p = &pages[page];
    if (p->at < p->values) p->change(p->at, by); else p->pick(p->at);
}

void menu_key(int what)
{
    Page *const p = &pages[page];
    const int has_value = p->at < p->values;
    end_typing();
    switch (what) {
    case MENU_UP: p->at = (p->at + p->rows - 1) % p->rows; break;
    case MENU_DOWN: p->at = (p->at + 1) % p->rows; break;
    case MENU_LEFT: if (has_value) use_row(-1); break;
    case MENU_RIGHT: if (has_value) use_row(1); break;
    case MENU_OK: use_row(1); break;
    case MENU_BACK: if (page == MAIN) menu_open = 0; else open_page(MAIN); break;
    }
}

static SDL_Rect box; static int box_row;         /* where it was drawn */

/* the right quarter of a row makes its value more, the rest less */
void menu_touch(int x, int y)
{
    if (!box_row || x < box.x || x >= box.x + box.w || y < box.y || y >= box.y + box.h) return;
    const int down = y - box.y - box_row * 5 / 4, row = down / box_row;
    if (down < 0 || row >= pages[page].rows) return;
    end_typing();
    pages[page].at = row;
    use_row(x < box.x + box.w * 3 / 4 ? -1 : 1);
}

/* ---- drawing ---- */
/* letters 5 wide and 7 high: a byte a row, the leftmost in bit 4 */
static const uint8_t *glyph(char c)
{
    static const char known[] = "YVZACEFGHILMNOPSTUWXDRBK0123456789.<>JQ-:/?!'\",()[]+=*&%#@;$_";
    static const uint8_t bits[][7] = {
        {17,17,10,4,4,4,4},{17,17,17,17,17,10,4},{31,1,2,4,8,16,31},
        {14,17,17,31,17,17,17},{14,17,16,16,16,17,14},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
        {16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
        {17,17,17,17,17,17,14},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},{30,17,17,17,17,17,30},{30,17,17,30,20,18,17},{30,17,17,30,17,17,30},{17,18,20,24,20,18,17},
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,6,8,16,31},{31,2,4,2,1,17,14},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12},
        {0,0,0,0,0,12,12},{2,4,8,16,8,4,2},{8,4,2,1,2,4,8},
        {7,2,2,2,2,18,12},{14,17,17,17,21,18,13},{0,0,0,31,0,0,0},{0,12,12,0,12,12,0},{1,1,2,4,8,16,16},{14,17,1,2,4,0,4},{4,4,4,4,4,0,4},{4,4,8,0,0,0,0},{10,10,10,0,0,0,0},
        {0,0,0,0,12,4,8},{2,4,8,8,8,4,2},{8,4,2,2,2,4,8},{14,8,8,8,8,8,14},{14,2,2,2,2,2,14},{0,4,4,31,4,4,0},{0,0,31,0,31,0,0},{0,4,21,14,21,4,0},{12,18,20,8,21,18,13},
        {24,25,2,4,8,19,3},{10,10,31,10,31,10,10},{14,17,23,21,23,16,14},{0,12,12,0,12,4,8},{4,15,20,14,5,30,4},{0,0,0,0,0,0,31},
    };
    if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    const char *p = c ? strchr(known, c) : NULL;
    return p ? bits[p - known] : NULL;
}

void menu_text(SDL_Renderer *r, const char *s, int x, int y, int size)
{
    for (; *s; s++, x += 6 * size) {
        const uint8_t *g = glyph(*s);
        for (int row = 0; g && row < 7; row++) for (int col = 0; col < 5; col++)
            if (g[row] >> (4 - col) & 1) SDL_RenderFillRect(r, &(SDL_Rect){ x + col * size, y + row * size, size, size });
    }
}

static void draw_said(SDL_Renderer *r, SDL_Rect p, int size)
{
    const int w = ((int)strlen(said_text) * 6 + 11) * size, x = p.x + (p.w - w) / 2, y = p.y + p.h - 24 * size;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 215);
    SDL_RenderFillRect(r, &(SDL_Rect){ x, y, w, 15 * size });
    SDL_SetRenderDrawColor(r, 255, 220, 40, 255);
    menu_text(r, said_text, x + 6 * size, y + 4 * size, size);
}

void menu_draw_over(SDL_Renderer *r, SDL_Rect p)
{
    const int size = p.h / 200 > 0 ? p.h / 200 : 1;
    if (!menu_open) { if (said_for) draw_said(r, p, size); return; }
    const Page *const now = &pages[page];
    const char *const title = now->title;
    const int rows = now->rows, on = now->at;
    const int lines = page == ONLINE ? NET_LINES : page == ABOUT ? ABOUT_LINES : 0, high = 200 / (rows + 2 + lines);
    const int w = 190 * size, row = (high < 13 ? high : 13) * size, h = row * (rows + 2 + lines);
    const int x = p.x + (p.w - w) / 2, y = p.y + (p.h - h) / 2;
    box = (SDL_Rect){ x, y, w, h }; box_row = row;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 215);
    SDL_RenderFillRect(r, &(SDL_Rect){ x, y, w, h });
    SDL_SetRenderDrawColor(r, 230, 60, 20, 255);
    menu_text(r, title, x + (w - (int)strlen(title) * 6 * size) / 2, y + 4 * size, size);
    for (int i = 0; i < rows; i++) {
        char v[24] = "";
        const int ry = y + row * (i + 1) + 6 * size;
        const char *const label = now->text(i, v, sizeof v);
        if (i == on) SDL_SetRenderDrawColor(r, 255, 220, 40, 255); else SDL_SetRenderDrawColor(r, 200, 200, 200, 255);
        if (i == on) menu_text(r, ">", x + 6 * size, ry, size);
        menu_text(r, label, x + 16 * size, ry, size);
        menu_text(r, v, x + w - (int)(strlen(v) * 6 + 8) * size, ry, size);
    }
    SDL_SetRenderDrawColor(r, 110, 190, 255, 255);
    for (int i = 0; i < lines; i++) menu_text(r, page == ABOUT ? about[i] : net_lines[i], x + 6 * size, y + row * (rows + 1 + i) + 9 * size, size);
}
