/* extras.c - the extras' settings and their menu (extras.h) */
#include "extras.h"
#include "chat.h"
#include "net.h"
#include "state.h"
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
    { "SMOOTH MOTION", "smooth", &extras.smooth, 1, 0, 1 },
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
enum { NET_PAGE = ITEMS, LOOK_PAGE, SOUND_PAGE, CHEAT_PAGE, FIGHTS, GAMEPADS, AS_ORIGINAL, CLOSE, ROWS };
static int at;

/* the second page: the gamepads' buttons */
#define USUAL { { 1, 1, 2, 2 }, { 1, 2, 4, 5, 0, 3, 0, 6 } }
static const uint8_t usual[2][PAD_BUTTONS] = USUAL;
uint8_t pad_does[2][2][PAD_BUTTONS] = { USUAL, USUAL };
static const char *const pad_names[PAD_BUTTONS] = { "X", "Y", "A", "B", "LEFT SHOULDER", "RIGHT SHOULDER", "LEFT TRIGGER", "RIGHT TRIGGER" };
static const char *const does_two[] = { "NOTHING", "BUTTON 1", "BUTTON 2" };
static const char *const does_six[] = { "NOTHING", "LIGHT PUNCH", "MEDIUM PUNCH", "HEAVY PUNCH", "LIGHT KICK", "MEDIUM KICK", "HEAVY KICK" };
enum { WHICH_PAD, FIRST_BUTTON, USUAL_BUTTONS = FIRST_BUTTON + PAD_BUTTONS, BACK, PAD_ROWS };
static int pad_at, which_pad;

/* the third: saved fights */
enum { SLOT, SAVE, LOAD, FIGHTS_BACK, FIGHT_ROWS };
static int fight_at;
int fight_slot, menu_asks;

/* online */
enum { MY_NAME, HOST, ADDRESS, JOIN, LEAVE, CHAT, NET_BACK, NET_ROWS };
static int net_at;
static int typing = -1;                 /* in this row */
char my_name[NET_NAME], join_address[NET_ADDRESS], net_lines[NET_LINES][40];
int menu_typing(void) { return menu_open && typing >= 0; }

static enum { MAIN, PADS, SAVED, ONLINE, PICTURE, SOUND, CHEATING } page;

/* the last three are only lists of items, then BACK */
#define list_first (page == PICTURE ? ITEMS : page == SOUND ? ITEMS + LOOKS : ITEMS + LOOKS + SOUNDS)
#define list_items (page == PICTURE ? LOOKS : page == SOUND ? SOUNDS : CHEATS)
static int list_at;

/* a word to the player, over the game */
static char said_text[48]; static int said_for;
void menu_say(const char *text) { snprintf(said_text, sizeof said_text, "%s", text); said_for = *text ? 80 + (int)strlen(text) * 5 : 1; }
int menu_said(void) { return said_for && !--said_for; }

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
    FILE *f = path[0] ? fopen(path, "w") : NULL;
    if (!f) return;
    for (int i = 0; i < ALL_ITEMS; i++) fprintf(f, "%s=%d\n", items[i].name, *items[i].v);
    fprintf(f, "myname=%s\naddress=%s\n", my_name, join_address);
    for (int i = 0; i < 4; i++) {
        fprintf(f, "pad %d %d", i / 2 + 1, i % 2 ? 6 : 2);
        for (int b = 0; b < PAD_BUTTONS; b++) fprintf(f, " %d", pad_does[i / 2][i % 2][b]);
        fputc('\n', f);
    }
    fclose(f);
}

void extras_load(const char *dir)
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

/* ---- the menu ---- */
static void change_item(int i, int by)
{
    int *v = items[i].v;
    const int most = items[i].most, least = items[i].least;
    if (most == 1) *v = !*v;
    else if (items[i].names) *v = (*v + most + 1 + by) % (most + 1);
    else { *v += by * items[i].step; if (*v < least) *v = least; if (*v > most) *v = most; }
    save();
}

static void change(int by) { if (at < ITEMS) change_item(at, by); }

static void list_key(int what)
{
    const int rows = list_items + 1, back = list_at == list_items;
    switch (what) {
    case MENU_UP: list_at = (list_at + rows - 1) % rows; break;
    case MENU_DOWN: list_at = (list_at + 1) % rows; break;
    case MENU_LEFT: if (!back) change_item(list_first + list_at, -1); break;
    case MENU_RIGHT: if (!back) change_item(list_first + list_at, 1); break;
    case MENU_BACK: page = MAIN; break;
    case MENU_OK: if (back) page = MAIN; else change_item(list_first + list_at, 1); break;
    }
}

static void change_pad(int by)
{
    if (pad_at == WHICH_PAD) which_pad = !which_pad;
    if (pad_at < FIRST_BUTTON || pad_at >= USUAL_BUTTONS) return;
    const int n = six_buttons() ? 7 : 3;
    uint8_t *d = &pad_does[which_pad][!!six_buttons()][pad_at - FIRST_BUTTON];
    *d = (uint8_t)((*d + n + by) % n);
    save();
}

static void pad_key(int what)
{
    switch (what) {
    case MENU_UP: pad_at = (pad_at + PAD_ROWS - 1) % PAD_ROWS; break;
    case MENU_DOWN: pad_at = (pad_at + 1) % PAD_ROWS; break;
    case MENU_LEFT: change_pad(-1); break;
    case MENU_RIGHT: change_pad(1); break;
    case MENU_BACK: page = MAIN; break;
    case MENU_OK:
        if (pad_at == BACK) page = MAIN;
        else if (pad_at == USUAL_BUTTONS) { memcpy(pad_does[which_pad][!!six_buttons()], usual[!!six_buttons()], PAD_BUTTONS); save(); }
        else change_pad(1);
        break;
    }
}

static void fight_key(int what)
{
    switch (what) {
    case MENU_UP: fight_at = (fight_at + FIGHT_ROWS - 1) % FIGHT_ROWS; break;
    case MENU_DOWN: fight_at = (fight_at + 1) % FIGHT_ROWS; break;
    case MENU_LEFT: if (fight_at == SLOT) fight_slot = (fight_slot + STATES - 1) % STATES; break;
    case MENU_RIGHT: if (fight_at == SLOT) fight_slot = (fight_slot + 1) % STATES; break;
    case MENU_BACK: page = MAIN; break;
    case MENU_OK:
        if (fight_at == SLOT) fight_slot = (fight_slot + 1) % STATES;
        else if (fight_at == FIGHTS_BACK) page = MAIN;
        else { menu_asks = fight_at == SAVE ? ASK_SAVE : ASK_LOAD; menu_open = 0; }
        break;
    }
}

static void net_key(int what)
{
    switch (what) {
    case MENU_UP: net_at = (net_at + NET_ROWS - 1) % NET_ROWS; break;
    case MENU_DOWN: net_at = (net_at + 1) % NET_ROWS; break;
    case MENU_BACK: page = MAIN; break;
    case MENU_OK:
        if (net_at == NET_BACK) page = MAIN;
        else if (net_at == MY_NAME || net_at == ADDRESS) typing = net_at;
        else menu_asks = net_at == HOST ? ASK_HOST : net_at == JOIN ? ASK_JOIN : net_at == LEAVE ? ASK_LEAVE : ASK_CHAT;
        break;
    }
}

int menu_type(const SDL_Event *e)
{
    int ends;
    if (!menu_typing()) return 0;
    const int size = typing == MY_NAME ? NET_NAME : NET_ADDRESS;
    char *const text = typing == MY_NAME ? my_name : join_address;
    if (!type_event(e, text, size, &ends)) return 0;
    if (ends) { typing = -1; save(); }
    return 1;
}

void menu_key(int what)
{
    typing = -1;
    if (page == ONLINE) { net_key(what); return; }
    if (page == PADS) { pad_key(what); return; }
    if (page == SAVED) { fight_key(what); return; }
    if (page >= PICTURE) { list_key(what); return; }
    switch (what) {
    case MENU_UP: at = (at + ROWS - 1) % ROWS; break;
    case MENU_DOWN: at = (at + 1) % ROWS; break;
    case MENU_LEFT: change(-1); break;
    case MENU_RIGHT: change(1); break;
    case MENU_BACK: menu_open = 0; break;
    case MENU_OK:
        if (at == CLOSE) menu_open = 0;
        else if (at == GAMEPADS) { page = PADS; pad_at = 0; }
        else if (at == NET_PAGE) { page = ONLINE; net_at = 0; }
        else if (at >= LOOK_PAGE && at <= CHEAT_PAGE) { page = PICTURE + at - LOOK_PAGE; list_at = 0; }
        else if (at == FIGHTS) { page = SAVED; fight_at = 0; }
        else if (at == AS_ORIGINAL) { extras = as_original; save(); }
        else if (items[at].most == 1) change(1);
        break;
    }
}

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

static int page_rows(void) { return page == PADS ? PAD_ROWS : page == SAVED ? FIGHT_ROWS : page == ONLINE ? NET_ROWS : page == MAIN ? ROWS : list_items + 1; }

static SDL_Rect box; static int box_row;         /* where it was drawn */

void menu_touch(int x, int y)
{
    if (!box_row || x < box.x || x >= box.x + box.w || y < box.y || y >= box.y + box.h) return;
    const int down = y - box.y - box_row * 5 / 4, i = down / box_row;
    const int by = x < box.x + box.w * 3 / 4 ? -1 : 1;
    if (down < 0 || i >= page_rows()) return;
    if (page == SAVED) { fight_at = i; fight_key(MENU_OK); return; }
    if (page == ONLINE) { typing = -1; net_at = i; net_key(MENU_OK); return; }
    if (page == PADS) {
        pad_at = i;
        if (i < USUAL_BUTTONS) change_pad(1); else pad_key(MENU_OK);
        return;
    }
    if (page != MAIN) {
        list_at = i;
        list_key(i == list_items ? MENU_OK : by < 0 ? MENU_LEFT : MENU_RIGHT);
        return;
    }
    at = i;
    if (at < ITEMS) change(by); else menu_key(MENU_OK);
}

/* a row's two texts */
static const char *row_text(int i, char *v, size_t most)
{
    v[0] = 0;
    if (page == SAVED) {
        if (i == SLOT) { snprintf(v, most, "%d", fight_slot + 1); return "SLOT"; }
        if (i == SAVE) return "SAVE THIS FIGHT";
        if (i == FIGHTS_BACK) return "BACK";
        if (!state_text(fight_slot, v, most)) snprintf(v, most, "EMPTY");
        return "LOAD";
    }
    if (page == ONLINE) {
        static const char *const labels[] = { "NAME", "HOST A GAME", "ADDRESS", "JOIN THAT ADDRESS", "LEAVE", "CHAT", "BACK" };
        const char *const s = i == MY_NAME ? my_name : i == ADDRESS ? join_address : "";
        const int n = (int)strlen(s), some = (int)most - 2;
        if (*s || i == typing) snprintf(v, most, "%s%s", s + (n > some ? n - some : 0), i == typing ? "_" : "");
        return labels[i];
    }
    if (page == PADS) {
        if (i == WHICH_PAD) { snprintf(v, most, "%d", which_pad + 1); return "GAMEPAD"; }
        if (i == USUAL_BUTTONS) return "AS THEY WERE";
        if (i == BACK) return "BACK";
        const int d = pad_does[which_pad][!!six_buttons()][i - FIRST_BUTTON];
        snprintf(v, most, "%s", six_buttons() ? does_six[d] : does_two[d]);
        return pad_names[i - FIRST_BUTTON];
    }
    if (page != MAIN) {
        if (i == list_items) return "BACK";
        i += list_first;
    }
    else if (i == NET_PAGE) return "ONLINE";
    else if (i == LOOK_PAGE) return "PICTURE";
    else if (i == SOUND_PAGE) return "SOUND";
    else if (i == CHEAT_PAGE) return "CHEATS";
    if (page == MAIN && i == FIGHTS) return "SAVED FIGHTS";
    if (page == MAIN && i == GAMEPADS) return "GAMEPAD BUTTONS";
    if (page == MAIN && i == AS_ORIGINAL) return "ALL AS THE ORIGINAL";
    if (page == MAIN && i == CLOSE) return "CLOSE";
    if (items[i].names) snprintf(v, most, "%s", items[i].names[*items[i].v]);
    else if (items[i].most == 1) snprintf(v, most, "%s", *items[i].v ? "ON" : "OFF");
    else snprintf(v, most, "%d", *items[i].v);
    return items[i].label;
}

void menu_draw_over(SDL_Renderer *r, SDL_Rect p)
{
    const int size = p.h / 200 > 0 ? p.h / 200 : 1;
    if (!menu_open) {
        if (!said_for) return;
        const int sw = ((int)strlen(said_text) * 6 + 11) * size, sx = p.x + (p.w - sw) / 2, sy = p.y + p.h - 24 * size;
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 215);
        SDL_RenderFillRect(r, &(SDL_Rect){ sx, sy, sw, 15 * size });
        SDL_SetRenderDrawColor(r, 255, 220, 40, 255);
        menu_text(r, said_text, sx + 6 * size, sy + 4 * size, size);
        return;
    }
    const int rows = page_rows(), on = page == PADS ? pad_at : page == SAVED ? fight_at : page == ONLINE ? net_at : page == MAIN ? at : list_at;
    const char *const title = page == PADS ? "GAMEPAD BUTTONS" : page == SAVED ? "SAVED FIGHTS" : page == ONLINE ? "ONLINE" : page == PICTURE ? "PICTURE" : page == SOUND ? "SOUND" : page == CHEATING ? "CHEATS" : "EXTRAS";
    const int w = 190 * size, row = (200 / (rows + 2) < 13 ? 200 / (rows + 2) : 13) * size, h = row * (rows + 2 + (page == ONLINE ? NET_LINES : 0));
    const int x = p.x + (p.w - w) / 2, y = p.y + (p.h - h) / 2;
    box = (SDL_Rect){ x, y, w, h }; box_row = row;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 215);
    SDL_RenderFillRect(r, &(SDL_Rect){ x, y, w, h });
    SDL_SetRenderDrawColor(r, 230, 60, 20, 255);
    menu_text(r, title, x + (w - (int)strlen(title) * 6 * size) / 2, y + 4 * size, size);
    for (int i = 0; i < rows; i++) {
        char v[24];
        const int ry = y + row * (i + 1) + 6 * size;
        const char *const label = row_text(i, v, sizeof v);
        if (i == on) SDL_SetRenderDrawColor(r, 255, 220, 40, 255); else SDL_SetRenderDrawColor(r, 200, 200, 200, 255);
        if (i == on) menu_text(r, ">", x + 6 * size, ry, size);
        menu_text(r, label, x + 16 * size, ry, size);
        menu_text(r, v, x + w - (int)(strlen(v) * 6 + 8) * size, ry, size);
    }
    SDL_SetRenderDrawColor(r, 110, 190, 255, 255);
    if (page == ONLINE) for (int i = 0; i < NET_LINES; i++) menu_text(r, net_lines[i], x + 6 * size, y + row * (rows + 1 + i) + 9 * size, size);
}
