/* chat.c - what two players online say to each other (chat.h): the last lines at the top left, for a while */
#include "chat.h"
#include "extras.h"
#include "net.h"
#include <stdio.h>
#include <string.h>

#define LINES 5
#define LASTS 700                       /* frames: 10 seconds */
static struct { char who[NET_NAME], text[NET_TEXT]; int left; } line[LINES];
static char typed[NET_TEXT];
static int changed, skip;               /* skip: the T that opened it is no text */
int chat_open;

static void add(char *text, int size, const char *more)
{
    int n = (int)strlen(text);
    for (; *more && n + 1 < size; more++) if (*more >= ' ' && *more < 127) text[n++] = *more;
    text[n] = 0;
}

int type_event(const SDL_Event *e, char *text, int size, int *ends)
{
    *ends = 0;
    if (e->type == SDL_TEXTINPUT) { add(text, size, e->text.text); return 1; }
    if (e->type == SDL_KEYUP) return 1;
    if (e->type != SDL_KEYDOWN) return 0;
    switch (e->key.keysym.scancode) {
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: if (!e->key.repeat) *ends = 1; break;
    case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: *ends = -1; break;
    case SDL_SCANCODE_BACKSPACE: if (*text) text[strlen(text) - 1] = 0; break;
    case SDL_SCANCODE_V: case SDL_SCANCODE_INSERT:
        if (e->key.keysym.mod & (e->key.keysym.scancode == SDL_SCANCODE_V ? KMOD_CTRL | KMOD_GUI : KMOD_SHIFT)) {
            char *s = SDL_GetClipboardText();
            if (s) add(text, size, s);
            SDL_free(s);
        }
        break;
    default: break;
    }
    return 1;
}

void chat_begin(void)
{
    chat_open = changed = 1;
    skip = 2;
    typed[0] = 0;
}

void chat_event(const SDL_Event *e)
{
    int ends;
    if (skip && e->type == SDL_TEXTINPUT && (!strcmp(e->text.text, "t") || !strcmp(e->text.text, "T"))) { skip = 0; return; }
    if (!type_event(e, typed, sizeof typed, &ends)) return;
    changed = 1;
    if (!ends) return;
    chat_open = 0;
    if (ends < 0 || !typed[strspn(typed, " ")]) return;
    net_say(typed);
    chat_line("ME", typed);
}

void chat_line(const char *who, const char *text)
{
    memmove(line, line + 1, (LINES - 1) * sizeof *line);
    snprintf(line[LINES - 1].who, sizeof line->who, "%s", who);
    snprintf(line[LINES - 1].text, sizeof line->text, "%s", text);
    line[LINES - 1].left = LASTS;
    changed = 1;
}

void chat_clear(void) { memset(line, 0, sizeof line); chat_open = 0; changed = 1; }

int chat_changed(void)
{
    const int was = changed;
    changed = 0;
    if (skip) skip--;
    for (int i = 0; i < LINES; i++) if (line[i].left && !--line[i].left) changed = 1;
    return was;
}

static void draw_line(SDL_Renderer *r, int x, int y, int size, const char *who, const char *text)
{
    const int first = (int)strlen(who) * 6 + 9, w = first + (int)strlen(text) * 6 + 2;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 190);
    SDL_RenderFillRect(r, &(SDL_Rect){ x, y, w * size, 11 * size });
    SDL_SetRenderDrawColor(r, 255, 220, 40, 255);
    menu_text(r, who, x + 3 * size, y + 2 * size, size);
    SDL_SetRenderDrawColor(r, 230, 230, 230, 255);
    menu_text(r, text, x + first * size, y + 2 * size, size);
}

/* under the names in a fight */
void chat_draw(SDL_Renderer *r, SDL_Rect p)
{
    const int size = p.h / 200 > 0 ? p.h / 200 : 1, x = p.x + 4 * size;
    int y = p.y + 42 * size;
    for (int i = 0; i < LINES; i++) if (line[i].left || (chat_open && line[i].who[0])) {
        draw_line(r, x, y, size, line[i].who, line[i].text);
        y += 11 * size;
    }
    if (!chat_open) return;
    char s[NET_TEXT + 1];
    snprintf(s, sizeof s, "%s_", typed);
    draw_line(r, x, y + 2 * size, size, "SAY", s);
}
