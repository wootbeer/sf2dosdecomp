/* extras.c - the extras' settings and their menu (extras.h) */
#include "extras.h"
#include <stdio.h>
#include <string.h>

#define AS_ORIGINALLY { .speed = 100, .music = 10, .effects = 10 }
static const Extras as_original = AS_ORIGINALLY;
Extras extras = AS_ORIGINALLY;
int menu_open;

static const struct { const char *label, *name; int *v, most, least, step; } items[] = {
    { "SMOOTH MOTION", "smooth", &extras.smooth, 1, 0, 1 },
    { "WHOLE PIXELS", "whole", &extras.whole, 1, 0, 1 },
    { "SCANLINES", "lines", &extras.lines, 1, 0, 1 },
    { "SIX BUTTONS", "six", &extras.six, 1, 0, 1 },
    { "PLAY AS BOSSES", "bosses", &extras.bosses, 1, 0, 1 },
    { "TRAINING", "training", &extras.training, 1, 0, 1 },
    { "GAME SPEED", "speed", &extras.speed, 150, 50, 10 },
    { "RUMBLE", "rumble", &extras.rumble, 1, 0, 1 },
    { "SHAKE", "shake", &extras.shake, 1, 0, 1 },
    { "MUSIC", "music", &extras.music, 10, 0, 1 },
    { "EFFECTS", "effects", &extras.effects, 10, 0, 1 },
};
#define ITEMS ((int)(sizeof items / sizeof *items))
enum { GAMEPADS = ITEMS, AS_ORIGINAL, CLOSE, ROWS };
static int at;

/* the second page: the gamepads' buttons */
#define USUAL { { 1, 1, 2, 2 }, { 1, 2, 4, 5, 0, 3, 0, 6 } }
static const uint8_t usual[2][PAD_BUTTONS] = USUAL;
uint8_t pad_does[2][2][PAD_BUTTONS] = { USUAL, USUAL };
static const char *const pad_names[PAD_BUTTONS] = { "X", "Y", "A", "B", "LEFT SHOULDER", "RIGHT SHOULDER", "LEFT TRIGGER", "RIGHT TRIGGER" };
static const char *const does_two[] = { "NOTHING", "BUTTON 1", "BUTTON 2" };
static const char *const does_six[] = { "NOTHING", "LIGHT PUNCH", "MEDIUM PUNCH", "HEAVY PUNCH", "LIGHT KICK", "MEDIUM KICK", "HEAVY KICK" };
enum { WHICH_PAD, FIRST_BUTTON, USUAL_BUTTONS = FIRST_BUTTON + PAD_BUTTONS, BACK, PAD_ROWS };
static int pad_page, pad_at, which_pad;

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
    for (int i = 0; i < ITEMS; i++) fprintf(f, "%s=%d\n", items[i].name, *items[i].v);
    for (int i = 0; i < 4; i++) {
        fprintf(f, "pad %d %d", i / 2 + 1, i % 2 ? 6 : 2);
        for (int b = 0; b < PAD_BUTTONS; b++) fprintf(f, " %d", pad_does[i / 2][i % 2][b]);
        fputc('\n', f);
    }
    fclose(f);
}

void extras_load(const char *dir)
{
    char line[64], name[32];
    int v;
    if (!dir) return;
    snprintf(path, sizeof path, "%sextras.txt", dir);
    FILE *f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        load_pad(line);
        if (sscanf(line, "%31[a-z]=%d", name, &v) != 2) continue;
        for (int i = 0; i < ITEMS; i++) if (!strcmp(items[i].name, name) && v >= items[i].least && v <= items[i].most) *items[i].v = v;
    }
    fclose(f);
}

/* ---- the menu ---- */
static void change(int by)
{
    if (at >= ITEMS) return;
    int *v = items[at].v;
    if (items[at].most == 1) *v = !*v;
    else { *v += by * items[at].step; if (*v < items[at].least) *v = items[at].least; if (*v > items[at].most) *v = items[at].most; }
    save();
}

static void change_pad(int by)
{
    if (pad_at == WHICH_PAD) which_pad = !which_pad;
    if (pad_at < FIRST_BUTTON || pad_at >= USUAL_BUTTONS) return;
    const int n = extras.six ? 7 : 3;
    uint8_t *d = &pad_does[which_pad][!!extras.six][pad_at - FIRST_BUTTON];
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
    case MENU_BACK: pad_page = 0; break;
    case MENU_OK:
        if (pad_at == BACK) pad_page = 0;
        else if (pad_at == USUAL_BUTTONS) { memcpy(pad_does[which_pad][!!extras.six], usual[!!extras.six], PAD_BUTTONS); save(); }
        else change_pad(1);
        break;
    }
}

void menu_key(int what)
{
    if (pad_page) { pad_key(what); return; }
    switch (what) {
    case MENU_UP: at = (at + ROWS - 1) % ROWS; break;
    case MENU_DOWN: at = (at + 1) % ROWS; break;
    case MENU_LEFT: change(-1); break;
    case MENU_RIGHT: change(1); break;
    case MENU_BACK: menu_open = 0; break;
    case MENU_OK:
        if (at == CLOSE) menu_open = 0;
        else if (at == GAMEPADS) { pad_page = 1; pad_at = 0; }
        else if (at == AS_ORIGINAL) { extras = as_original; save(); }
        else if (items[at].most == 1) change(1);
        break;
    }
}

/* letters 5 wide and 7 high: a byte a row, the leftmost in bit 4 */
static const uint8_t *glyph(char c)
{
    static const char known[] = "YVACEFGHILMNOPSTUWXDRBK0123456789.<>";
    static const uint8_t bits[][7] = {
        {17,17,10,4,4,4,4},{17,17,17,17,17,10,4},
        {14,17,17,31,17,17,17},{14,17,16,16,16,17,14},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
        {16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
        {17,17,17,17,17,17,14},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},{30,17,17,17,17,17,30},{30,17,17,30,20,18,17},{30,17,17,30,17,17,30},{17,18,20,24,20,18,17},
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,6,8,16,31},{31,2,4,2,1,17,14},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12},
        {0,0,0,0,0,12,12},{2,4,8,16,8,4,2},{8,4,2,1,2,4,8},
    };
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

static SDL_Rect box; static int box_row;         /* where it was drawn */

void menu_touch(int x, int y)
{
    if (!box_row || x < box.x || x >= box.x + box.w || y < box.y || y >= box.y + box.h) return;
    const int down = y - box.y - box_row * 5 / 4, i = down / box_row;
    const int by = x < box.x + box.w * 3 / 4 ? -1 : 1;
    if (down < 0 || i >= (pad_page ? PAD_ROWS : ROWS)) return;
    if (pad_page) {
        pad_at = i;
        if (i < USUAL_BUTTONS) change_pad(1); else pad_key(MENU_OK);
        return;
    }
    at = i;
    if (at < ITEMS) change(by); else menu_key(MENU_OK);
}

/* a row's two texts */
static const char *row_text(int i, char *v, size_t most)
{
    v[0] = 0;
    if (pad_page) {
        if (i == WHICH_PAD) { snprintf(v, most, "%d", which_pad + 1); return "GAMEPAD"; }
        if (i == USUAL_BUTTONS) return "AS THEY WERE";
        if (i == BACK) return "BACK";
        const int d = pad_does[which_pad][!!extras.six][i - FIRST_BUTTON];
        snprintf(v, most, "%s", extras.six ? does_six[d] : does_two[d]);
        return pad_names[i - FIRST_BUTTON];
    }
    if (i == GAMEPADS) return "GAMEPAD BUTTONS";
    if (i == AS_ORIGINAL) return "ALL AS THE ORIGINAL";
    if (i == CLOSE) return "CLOSE";
    if (items[i].most == 1) snprintf(v, most, "%s", *items[i].v ? "ON" : "OFF");
    else snprintf(v, most, "%d", *items[i].v);
    return items[i].label;
}

void menu_draw_over(SDL_Renderer *r, SDL_Rect p)
{
    if (!menu_open) return;
    const int rows = pad_page ? PAD_ROWS : ROWS, on = pad_page ? pad_at : at;
    const char *const title = pad_page ? "GAMEPAD BUTTONS" : "EXTRAS";
    const int size = p.h / 200 > 0 ? p.h / 200 : 1, w = 190 * size, row = (200 / (rows + 2) < 13 ? 200 / (rows + 2) : 13) * size, h = row * (rows + 2);
    const int x = p.x + (p.w - w) / 2, y = p.y + (p.h - h) / 2;
    box = (SDL_Rect){ x, y, w, h }; box_row = row;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 215);
    SDL_RenderFillRect(r, &(SDL_Rect){ x, y, w, h });
    SDL_SetRenderDrawColor(r, 230, 60, 20, 255);
    menu_text(r, title, x + (w - (int)strlen(title) * 6 * size) / 2, y + 4 * size, size);
    for (int i = 0; i < rows; i++) {
        char v[16];
        const int ry = y + row * (i + 1) + 6 * size;
        const char *const label = row_text(i, v, sizeof v);
        if (i == on) SDL_SetRenderDrawColor(r, 255, 220, 40, 255); else SDL_SetRenderDrawColor(r, 200, 200, 200, 255);
        if (i == on) menu_text(r, ">", x + 6 * size, ry, size);
        menu_text(r, label, x + 16 * size, ry, size);
        menu_text(r, v, x + w - (int)(strlen(v) * 6 + 8) * size, ry, size);
    }
}
