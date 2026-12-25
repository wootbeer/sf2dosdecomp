/* show.c - the picture in the window (show.h) */
#include "port.h"
#include "show.h"
#include "between.h"
#include "chat.h"
#include "extras.h"
#include "pictures.h"
#include "screen.h"
#include "smooth.h"
#include "touch.h"
#include "../engine/machine.h"
#include "../engine/vga.h"
#include <stdlib.h>
#include <string.h>

int show_again, shakes, rewinding, holds;

/* the game's picture, and the same made larger by a whole number (zoom) */
static struct { SDL_Texture *pc, *sharp; int w, h, zoom; uint32_t hash; } pic;

void show_lost(void) { pic.w = 0; show_again = 1; }

int columns(void)
{
    int ow = 0, oh = 0;
    if (!extras.wide) return 320;
    SDL_GetRendererOutputSize(renderer, &ow, &oh);
    if (ow <= 0 || oh <= 0) return 320;
    const int times = oh / 200, wide = (extras.whole && times ? ow / times : ow * 240 / oh) & ~1;
    return wide < 320 ? 320 : wide > WIDE_MOST ? WIDE_MOST : wide;
}

uint8_t *keep_picture(void) { return smooth_keep(columns()); }

void widen(void)
{
    static int was;
    if (extras.wide == was) return;
    was = extras.wide;
    show_again = 1;
    int w, h;
    SDL_GetWindowSize(window, &w, &h);
    if (SDL_GetWindowFlags(window) & (SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_MAXIMIZED)) return;
    if (was ? w * 3 > h * 4 + 4 : abs(w * 9 - h * 16) > 16) return;     /* the player gave it another shape */
    const int to = was ? h * 16 / 9 : h * 4 / 3;
    int x, y;
    SDL_GetWindowPosition(window, &x, &y);
    x -= (to - w) / 2;
    SDL_SetWindowSize(window, to, h);
    SDL_SetWindowPosition(window, x < 0 ? 0 : x, y);
}

void full_screen(void)
{
    const int full = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP;
    SDL_SetWindowFullscreen(window, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_ShowCursor(full ? SDL_ENABLE : SDL_DISABLE);
}

static uint32_t hash_of(const uint8_t *p, int n)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < 768; i++) h = (h ^ eng_m.dac[i]) * 16777619u;
    for (int i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

/* n pixels of the game's colours. lit: those to make lighter, by `light` of 256 */
static void paint(const uint8_t *p, int n, const uint8_t *lit, int light, uint8_t *rgb)
{
    uint8_t colours[512][3];
    for (int i = 0; i < 512; i++) for (int k = 0; k < 3; k++) {
        const int c = eng_m.dac[(i & 255) * 3 + k], v = c << 2 | c >> 4;
        colours[i][k] = (uint8_t)(i < 256 ? v : v + ((255 - v) * light >> 8));
    }
    screen_colours(extras.colours, colours[0], 512);
    for (int i = 0; i < n; i++, rgb += 3) {
        const uint8_t *const c = colours[p[i] + (lit && lit[i] ? 256 : 0)];
        rgb[0] = c[0]; rgb[1] = c[1]; rgb[2] = c[2];
    }
}

/* how many times as large as the game's a fight is drawn, to move by less than its pixels. 1: not at all */
static int fineness(int ow, int oh, int wide)
{
    const int times = ow / wide < oh / 200 ? ow / wide : oh / 200;
#ifdef __ANDROID__
    const int most = 2;                         /* phones are slower */
#else
    const int most = LARGEST;
#endif
    int n = extras.edges ? 3 : (oh + 199) / 200 < most ? (oh + 199) / 200 : most;
    if (extras.whole && times) while (n > 1 && times % n) n--;          /* or its pixels would not all be the same */
    return extras.edges && n != 3 ? 1 : n;
}

/* where it goes in the window. The PC's 320 x 200 filled a 4:3 screen, so its pixels are a little tall */
static SDL_Rect place(int ow, int oh, int w, int h, int across)
{
    SDL_Rect to = { 0, 0, ow, oh };
    const int times = ow / w < oh / h ? ow / w : oh / h;
    if (extras.whole && times) { to.w = w * times; to.h = h * times; }
    else if (ow * 240 > oh * across) to.w = oh * across / 240;
    else to.h = ow * 240 / across;
    to.x = (ow - to.w) / 2; to.y = (oh - to.h) / 2;
    if (shakes && !menu_open) {                 /* less and less, up to 3 of the game's pixels */
        const int far = (shakes * to.h / 200 + 3) / 4;
        to.x += shakes & 2 ? far : -far;
        to.y += shakes & 1 ? far / 2 : -far / 2;
    }
    return to;
}

/* pw x ph is the picture's size. It is made larger by a whole number first and then smoothly to its size in the
 * window, high rows, which keeps the pixels' edges sharp */
static void make_textures(int pw, int ph, int high)
{
    int zoom = (high + ph - 1) / ph;
    if (zoom < 1) zoom = 1;
    if (zoom * pw > 4096) zoom = 4096 / pw;
    if (pic.pc && pic.w == pw && pic.h == ph && pic.zoom == zoom) return;
    if (pic.pc) SDL_DestroyTexture(pic.pc);
    if (pic.sharp) SDL_DestroyTexture(pic.sharp);
    screen_forget();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    pic.pc = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING, pw, ph);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    pic.sharp = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, pw * zoom, ph * zoom);
    pic.w = pw; pic.h = ph; pic.zoom = zoom;
    if (!pic.pc) stop(SDL_GetError());
}

static void fill_texture(const uint8_t *rgb)
{
    void *q; int pitch;
    if (SDL_LockTexture(pic.pc, NULL, &q, &pitch)) return;
    for (int y = 0; y < pic.h; y++) memcpy((uint8_t *)q + y * pitch, rgb + y * pic.w * 3, (size_t)pic.w * 3);
    SDL_UnlockTexture(pic.pc);
}

int show(void)
{
    static uint8_t rgb[1024 * 768 * 3];
    static uint8_t large[WIDE_MOST * PICTURES_MOST * 200 * PICTURES_MOST * 3];
    int w, h, ow, oh, light = 0;
    SDL_GetRendererOutputSize(renderer, &ow, &oh);
    const int most = columns(), glide = extras.smooth && !rewinding;
    int wide = most, n = extras.pictures ? pictures_times() : 0;
    if (n > (oh + 199) / 200) n = (oh + 199) / 200;     /* no more than the window shows */
    /* big: with the player's larger pictures, fine: larger than the game's, p: with an extra that draws the fight. Neither: what the PC shows */
    uint32_t key = 0;
    const uint8_t *const big = n > 0 ? smooth_large(glide, &wide, n, &key) : NULL;
    const int times = glide && !extras.pictures ? fineness(ow, oh, most) : 1;
    const uint8_t *lit = NULL;
    const uint8_t *const fine = times > 1 ? smooth_fine(glide, &wide, times, extras.edges, &key, &lit, &light) : NULL;
    const uint8_t *const p = big || fine ? NULL : smooth_picture(glide, &wide);
    if (holds && most > 320 && wide == 320 && !smooth_is_narrow()) { holds--; return 0; }
    holds = 0;
    if (p) lit = flash_picture(&light);
    const uint32_t hash = (big || fine ? key : p ? hash_of(p, wide * 200) : eng_vga_hash()) + (uint32_t)light;
    if (hash == pic.hash && !show_again && !touch_changed && !shakes) return 0;
    pic.hash = hash;
    show_again = shakes > 0;                    /* once more when it is over */

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_Rect to = { 0, 0, ow, oh };
    if (eng_vga_size(&w, &h) && ow > 0 && oh > 0) {
        const int fight = p || big || fine;
        if (fight) w = wide;
        to = place(ow, oh, w, h, fight ? wide : 320);
        const int round = !big && !fine && extras.edges && h == 200, by = big ? n : fine ? times : round ? 3 : 1;
        make_textures(w * by, h * by, to.h);
        if (big) {
            memcpy(large, big, (size_t)pic.w * pic.h * 3);
            screen_colours(extras.colours, large, pic.w * pic.h);
        } else if (fine) paint(fine, pic.w * pic.h, lit, light, large);
        else {
            if (p) paint(p, w * h, lit, light, rgb);
            else {
                for (int y = 0; y < h; y++) eng_vga_row(y, rgb + y * w * 3);
                screen_colours(extras.colours, rgb, w * h);
            }
            if (round) screen_round(rgb, w, h, large);
        }
        fill_texture(big || fine || round ? large : rgb);
        SDL_Texture *from = pic.pc;
        if (pic.sharp && !SDL_SetRenderTarget(renderer, pic.sharp)) {
            SDL_RenderCopy(renderer, pic.pc, NULL, NULL);
            SDL_SetRenderTarget(renderer, NULL);
            from = pic.sharp;
        }
        screen_draw(renderer, from, to, h, extras.screen);
    }
    if (online) chat_draw(renderer, to);
    menu_draw_over(renderer, to);
    touch_draw(renderer);
    SDL_RenderPresent(renderer);
    return 1;
}
