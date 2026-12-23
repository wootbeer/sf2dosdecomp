/* touch.c - controls on a touch screen (touch.h). Fingers can slide from one button to the next */
#include "touch.h"
#include "extras.h"
#include <math.h>
#include <string.h>

int touch_shown, touch_changed, touch_chat;
static struct { SDL_FingerID id; int down, on_pad; float x, y; } finger[10];
static int w, h;                        /* the screen */

typedef struct { const char *label; float x, y, r; int what, six; } Button;    /* in screen heights, x from the right (or the left if negative) */
static const Button two[] = { { "1", .42f, .79f, .105f, TOUCH_BUTTON_1, 0 }, { "2", .17f, .64f, .105f, TOUCH_BUTTON_2, 0 } };
static const Button six[] = {
    { "LP", .48f, .67f, .076f, 0, 1 }, { "MP", .30f, .59f, .076f, 0, 2 }, { "HP", .12f, .54f, .076f, 0, 4 },
    { "LK", .45f, .87f, .076f, 0, 8 }, { "MK", .27f, .79f, .076f, 0, 16 }, { "HK", .09f, .74f, .076f, 0, 32 } };
static const Button top[] = { { "START", .13f, .09f, .06f, TOUCH_START, 0 }, { "BACK", .30f, .09f, .06f, TOUCH_BACK, 0 } };
static const Button menu = { "EXTRAS", -.13f, .09f, .06f, 0, 0 };
static const Button chat_button = { "CHAT", -.30f, .09f, .06f, 0, 0 };
static const Button rewind_button = { "REWIND", -.30f, .09f, .06f, TOUCH_REWIND, 0 };
#define PAD_X .26f
#define PAD_Y .70f
#define PAD_R .22f

static float at_x(const Button *b) { return b->x < 0 ? -b->x * h : w - b->x * h; }
static int inside(float x, float y, float cx, float cy, float r) { return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r; }
static int on(const Button *b, float x, float y) { return inside(x, y, at_x(b), b->y * h, b->r * h * 1.25f); }

static int pad_ways(float x, float y)
{
    const float dx = x - PAD_X * h, dy = y - PAD_Y * h;
    if (dx * dx + dy * dy < PAD_R * h * PAD_R * h * .06f) return 0;
    const int way = (int)floorf(atan2f(dy, dx) / 0.785398f + 8.5f) & 7;         /* 0 is right, then clockwise */
    static const uint8_t ways[] = { TOUCH_RIGHT, TOUCH_RIGHT | TOUCH_DOWN, TOUCH_DOWN, TOUCH_DOWN | TOUCH_LEFT, TOUCH_LEFT, TOUCH_LEFT | TOUCH_UP, TOUCH_UP, TOUCH_UP | TOUCH_RIGHT };
    return ways[way];
}

void touch_none(void) { memset(finger, 0, sizeof finger); }

int touch_event(const SDL_Event *e)
{
    if (e->type != SDL_FINGERDOWN && e->type != SDL_FINGERUP && e->type != SDL_FINGERMOTION) return 0;
    const SDL_TouchDeviceType kind = SDL_GetTouchDeviceType(e->tfinger.touchId);
    if (kind == SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE || kind == SDL_TOUCH_DEVICE_INDIRECT_RELATIVE) return 0;       /* a touch pad */
    if (e->type == SDL_FINGERDOWN && !touch_shown) touch_shown = touch_changed = 1;
    const float x = e->tfinger.x * w, y = e->tfinger.y * h;
    int f = -1;
    for (int i = 0; i < 10; i++) if (finger[i].down && finger[i].id == e->tfinger.fingerId) f = i;
    if (e->type == SDL_FINGERDOWN) {
        for (int i = 0; f < 0 && i < 10; i++) if (!finger[i].down) f = i;
        if (f < 0) return 0;
        if (on(&menu, x, y)) return 1;
        if (touch_chat && !menu_open && on(&chat_button, x, y)) return 2;
        if (menu_open) { menu_touch((int)x, (int)y); touch_changed = 1; return 0; }
        finger[f].id = e->tfinger.fingerId; finger[f].down = 1;
        finger[f].on_pad = inside(x, y, PAD_X * h, PAD_Y * h, PAD_R * h * 1.5f);
    }
    if (f < 0) return 0;
    finger[f].x = x; finger[f].y = y;
    if (e->type == SDL_FINGERUP) finger[f].down = 0;
    return 0;
}

Touch touch_now(void)
{
    static Touch last;
    Touch t = { 0, 0 };
    const Button *const b = six_buttons() ? six : two;
    for (int i = 0; i < 10; i++) if (finger[i].down) {
        const float x = finger[i].x, y = finger[i].y;
        if (finger[i].on_pad) { t.what |= pad_ways(x, y); continue; }
        for (int k = 0; k < 2; k++) if (on(&top[k], x, y)) t.what |= top[k].what;
        if (extras.rewind && on(&rewind_button, x, y)) t.what |= TOUCH_REWIND;
        /* the nearest, as they are close together */
        const Button *best = NULL; float near = 0;
        for (int k = 0; k < (six_buttons() ? 6 : 2); k++) {
            const float dx = x - at_x(&b[k]), dy = y - b[k].y * h, d = dx * dx + dy * dy;
            if (on(&b[k], x, y) && (!best || d < near)) { best = &b[k]; near = d; }
        }
        if (best) { t.what |= best->what; t.six |= best->six; }
    }
    if (t.what != last.what || t.six != last.six) touch_changed = 1;
    last = t;
    return t;
}

static void disc(SDL_Renderer *r, float cx, float cy, float radius)
{
    for (int y = (int)-radius; y <= (int)radius; y++) {
        const int half = (int)sqrtf(radius * radius - (float)(y * y));
        SDL_RenderFillRect(r, &(SDL_Rect){ (int)cx - half, (int)cy + y, half * 2, 1 });
    }
}

static void button(SDL_Renderer *r, const Button *b, int pressed)
{
    const float x = at_x(b), y = b->y * h, radius = b->r * h;
    const int n = (int)strlen(b->label), size = h / (n > 3 ? 360 : 180) > 0 ? h / (n > 3 ? 360 : 180) : 1;
    SDL_SetRenderDrawColor(r, 200, 200, 200, pressed ? 150 : 60);
    disc(r, x, y, radius);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 200);
    menu_text(r, b->label, (int)x - (n * 6 - 1) * size / 2, (int)y - 7 * size / 2, size);
}

void touch_draw(SDL_Renderer *r)
{
    SDL_GetRendererOutputSize(r, &w, &h);
    touch_changed = 0;
    if (!touch_shown) return;
    const Touch t = touch_now();
    touch_changed = 0;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    button(r, &menu, menu_open);
    if (menu_open) return;
    SDL_SetRenderDrawColor(r, 200, 200, 200, 45);
    disc(r, PAD_X * h, PAD_Y * h, PAD_R * h);
    static const struct { int way; float x, y; } ways[] = { { TOUCH_UP, 0, -1 }, { TOUCH_DOWN, 0, 1 }, { TOUCH_LEFT, -1, 0 }, { TOUCH_RIGHT, 1, 0 } };
    for (int i = 0; i < 4; i++) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, t.what & ways[i].way ? 190 : 70);
        disc(r, (PAD_X + ways[i].x * PAD_R * .65f) * h, (PAD_Y + ways[i].y * PAD_R * .65f) * h, PAD_R * .22f * h);
    }
    if (touch_chat) button(r, &chat_button, 0);
    else if (extras.rewind) button(r, &rewind_button, t.what & TOUCH_REWIND);
    for (int k = 0; k < 2; k++) button(r, &top[k], t.what & top[k].what);
    if (six_buttons()) for (int k = 0; k < 6; k++) button(r, &six[k], t.six & six[k].six);
    else for (int k = 0; k < 2; k++) button(r, &two[k], t.what & two[k].what);
}
