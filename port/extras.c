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
enum { AS_ORIGINAL = ITEMS, CLOSE, ROWS };
static int at;

/* ---- the file ---- */
static char path[1024];

static void save(void)
{
    FILE *f = path[0] ? fopen(path, "w") : NULL;
    if (!f) return;
    for (int i = 0; i < ITEMS; i++) fprintf(f, "%s=%d\n", items[i].name, *items[i].v);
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

void menu_key(int what)
{
    switch (what) {
    case MENU_UP: at = (at + ROWS - 1) % ROWS; break;
    case MENU_DOWN: at = (at + 1) % ROWS; break;
    case MENU_LEFT: change(-1); break;
    case MENU_RIGHT: change(1); break;
    case MENU_BACK: menu_open = 0; break;
    case MENU_OK:
        if (at == CLOSE) menu_open = 0;
        else if (at == AS_ORIGINAL) { extras = as_original; save(); }
        else if (items[at].most == 1) change(1);
        break;
    }
}

/* letters 5 wide and 7 high: a byte a row, the leftmost in bit 4 */
static const uint8_t *glyph(char c)
{
    static const char known[] = "YACEFGHILMNOPSTUWXDRBK0123456789.<>";
    static const uint8_t bits[][7] = {
        {17,17,10,4,4,4,4},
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
    if (down < 0 || i >= ROWS) return;
    at = i;
    if (at < ITEMS) change(x < box.x + box.w * 3 / 4 ? -1 : 1);
    else menu_key(MENU_OK);
}

void menu_draw_over(SDL_Renderer *r, SDL_Rect p)
{
    if (!menu_open) return;
    const int size = p.h / 200 > 0 ? p.h / 200 : 1, w = 190 * size, row = 13 * size, h = row * (ROWS + 2);
    const int x = p.x + (p.w - w) / 2, y = p.y + (p.h - h) / 2;
    box = (SDL_Rect){ x, y, w, h }; box_row = row;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 215);
    SDL_RenderFillRect(r, &(SDL_Rect){ x, y, w, h });
    SDL_SetRenderDrawColor(r, 230, 60, 20, 255);
    menu_text(r, "EXTRAS", x + (w - 36 * size) / 2, y + 4 * size, size);
    for (int i = 0; i < ROWS; i++) {
        char v[8] = "";
        const int ry = y + row * (i + 1) + 6 * size;
        if (i == at) SDL_SetRenderDrawColor(r, 255, 220, 40, 255); else SDL_SetRenderDrawColor(r, 200, 200, 200, 255);
        if (i == at) menu_text(r, ">", x + 6 * size, ry, size);
        menu_text(r, i < ITEMS ? items[i].label : i == AS_ORIGINAL ? "ALL AS THE ORIGINAL" : "CLOSE", x + 16 * size, ry, size);
        if (i >= ITEMS) continue;
        if (items[i].most == 1) snprintf(v, sizeof v, "%s", *items[i].v ? "ON" : "OFF");
        else snprintf(v, sizeof v, "%d", *items[i].v);
        menu_text(r, v, x + w - (int)(strlen(v) * 6 + 8) * size, ry, size);
    }
}
