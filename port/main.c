/* main.c - the port: the game in a window, with sound, keyboard and gamepads, through SDL. The game is the C in
 * game/ on the engine's virtual PC, and calls on_frame here at each frame the PC would show. */
#include <SDL.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "audio.h"
#include "extras.h"
#include "midi.h"
#include "smooth.h"
#include "rewind.h"
#include "screen.h"
#include "state.h"
#include "touch.h"
#include "tracks.h"
#include "../engine/clock.h"
#include "../engine/dos.h"
#include "../engine/lift.h"
#include "../engine/machine.h"
#include "../engine/ports.h"
#include "../engine/vga.h"
#include "../game/x86.h"
#include "../game/six.h"
#include "../game/train.h"
#include "../game/boss.h"
#include "../game/cheat.h"
#include "../game/stop.h"

#define TITLE "Street Fighter II"
#define FRAME_RATE (INS_PER_US * 1e6 / FRAME_INS)       /* 70.09 */

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_AudioDeviceID audio;
static char *save_dir;
static jmp_buf done;

static void stop(const char *text)
{
    fprintf(stderr, "%s\n", text);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, text, window);
    exit(1);
}

/* ---- the game's files ---- */
/* the C works on this SF2.EXE only: its tables are the game's, by address */
#define EXE_SIZE 79948
#define EXE_HASH 0x438A6D60C34CB974ull

static int right_exe(const char *dir)
{
    char path[1024];
    static uint8_t b[EXE_SIZE + 1];
    static const char *const names[] = { "SF2.EXE", "sf2.exe", "Sf2.exe" };
    for (int i = 0; i < 3; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        FILE *f = fopen(path, "rb");
        if (!f) continue;
        const size_t n = fread(b, 1, sizeof b, f);
        fclose(f);
        uint64_t h = 14695981039346656037ull;
        for (size_t k = 0; k < n; k++) h = (h ^ b[k]) * 1099511628211ull;
        if (n == EXE_SIZE && h == EXE_HASH) return 1;
        fprintf(stderr, "%s is another version of the game (%016llX)\n", path, (unsigned long long)h);
    }
    return 0;
}

static const char *find_game(const char *asked)
{
    static char dir[1024];
#ifdef __ANDROID__
    snprintf(dir, sizeof dir, "%s/gamefiles", SDL_AndroidGetInternalStoragePath());    /* StartActivity put them there */
    return right_exe(dir) ? dir : NULL;
#endif
    if (asked) return right_exe(asked) ? asked : NULL;
    char *base = SDL_GetBasePath();
    const char *const in[] = { base ? base : ".", "." }, *const sub[] = { "gamefiles", "." };
    for (int i = 0; i < 4; i++) {
        snprintf(dir, sizeof dir, "%s/%s", in[i / 2], sub[i % 2]);
        if (right_exe(dir)) { SDL_free(base); return dir; }
    }
    SDL_free(base);
    return NULL;
}

/* soundfont.sf2, for the MT-32: next to this program, here, or with the saves. On Android it is in the app */
static void find_soundfont(void)
{
    char path[1024];
    char *base = SDL_GetBasePath();
    const char *const in[] = { base, "", save_dir };
    for (int i = 0; i < 3; i++) {
        if (!in[i]) continue;
        snprintf(path, sizeof path, "%ssoundfont.sf2", in[i]);
        SDL_RWops *f = SDL_RWFromFile(path, "rb");
        if (f) { SDL_RWclose(f); midi_font(path); break; }
    }
    SDL_free(base);
}

/* the player's own music: a folder called music in the same places */
static void find_tracks(void)
{
    char path[1024];
    char *base = SDL_GetBasePath();
    const char *const in[] = { base, "", save_dir };
    for (int i = 0; i < 3; i++) if (in[i]) { snprintf(path, sizeof path, "%smusic/", in[i]); tracks_folder(path); }
    SDL_free(base);
}

/* The game saves its options only when it is left by its menu. When the window is closed, save them here */
#define CONFIG_SIZE 0x2F
static int set_up;
static void save_options(void)
{
    char path[1024];
    if (!save_dir || !set_up) return;
    snprintf(path, sizeof path, "%sCONFIG.SF2", save_dir);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    for (int i = 0; i < CONFIG_SIZE; i++) fputc(V8(CONFIG + i), f);
    fclose(f);
}
static void save(void) { if (save_dir) eng_dos_save_written(save_dir); }

/* what the game prints as it ends */
static char said[512];
static void print(char c) { const size_t n = strlen(said); if (n + 1 < sizeof said && c != '\r') said[n] = c; }

/* ---- the picture ---- */
static struct { SDL_Texture *pc, *sharp; int w, h, zoom; uint32_t hash; int again; } pic;

static uint32_t hash_of(const uint8_t *p, int n)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < 768; i++) h = (h ^ eng_m.dac[i]) * 16777619u;
    for (int i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

/* lit: the pixels that are nearer to white, by `light` of 256 */
static void row(const uint8_t *p, int w, const uint8_t *lit, int light, int y, uint8_t *rgb)
{
    if (!p) { eng_vga_row(y, rgb); return; }
    for (int x = 0; x < w; x++) {
        const uint8_t *c = &eng_m.dac[p[y * w + x] * 3];
        const int more = lit && lit[y * w + x] ? light : 0;
        for (int i = 0; i < 3; i++) {
            const int v = c[i] << 2 | c[i] >> 4;
            *rgb++ = (uint8_t)(v + ((255 - v) * more >> 8));
        }
    }
}

/* The PC's 320 x 200 filled a 4:3 screen, so its pixels are a little tall. They are first made larger by a
   whole number, then smoothly to the exact size, which keeps their edges sharp */
static int shakes;                              /* display frames left */
static int rewinding;
static int holds;                               /* a fight was loaded: the last picture stays until there is a wide one */

/* how many columns of the game's pixels fill the window, which is ow x oh. 320: no more than the game's own */
static int columns(int ow, int oh)
{
    if (!extras.wide || ow <= 0 || oh <= 0) return 320;
    const int times = oh / 200, wide = (extras.whole && times ? ow / times : ow * 240 / oh) & ~1;
    return wide < 320 ? 320 : wide > WIDE_MOST ? WIDE_MOST : wide;
}

static uint8_t *keep_picture(void)
{
    int ow = 0, oh = 0;
    SDL_GetRendererOutputSize(renderer, &ow, &oh);
    return smooth_keep(columns(ow, oh));
}

/* when it is turned on, a window gets the shape for it */
static void widen(void)
{
    static int was;
    if (extras.wide == was) return;
    was = extras.wide;
    pic.again = 1;
    int w, h;
    SDL_GetWindowSize(window, &w, &h);
    if (SDL_GetWindowFlags(window) & (SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_MAXIMIZED)) return;
    if (was ? w * 3 > h * 4 + 4 : abs(w * 9 - h * 16) > 16) return;     /* it has a shape of the player's own */
    const int to = was ? h * 16 / 9 : h * 4 / 3;
    int x, y;
    SDL_GetWindowPosition(window, &x, &y);
    x -= (to - w) / 2;
    SDL_SetWindowSize(window, to, h);
    SDL_SetWindowPosition(window, x < 0 ? 0 : x, y);
}

static void show(void)
{
    int w, h, ow, oh;
    SDL_GetRendererOutputSize(renderer, &ow, &oh);
    const int most = columns(ow, oh);
    int wide = most;
    const uint8_t *p = smooth_picture(extras.smooth && !rewinding, &wide);
    if (holds && most > 320 && wide == 320 && !smooth_is_narrow()) { holds--; return; }
    holds = 0;
    int light = 0;
    const uint8_t *const lit = p ? flash_picture(&light) : NULL;
    const uint32_t hash = (p ? hash_of(p, wide * 200) : eng_vga_hash()) + (uint32_t)light;
    if (hash == pic.hash && !pic.again && !touch_changed && !shakes) return;
    pic.hash = hash; pic.again = shakes > 0;       /* once more when it is over */
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_Rect to = { 0, 0, ow, oh };
    if (eng_vga_size(&w, &h) && ow > 0 && oh > 0) {
        if (p) w = wide;
        const int times = ow / w < oh / h ? ow / w : oh / h, across = p ? wide : 320;
        if (extras.whole && times) { to.w = w * times; to.h = h * times; }
        else if (ow * 240 > oh * across) to.w = oh * across / 240;
        else to.h = ow * 240 / across;
        to.x = (ow - to.w) / 2; to.y = (oh - to.h) / 2;
        if (shakes && !menu_open) {             /* less and less, up to 3 of the game's pixels */
            const int far = (shakes * to.h / 200 + 3) / 4;
            to.x += shakes & 2 ? far : -far;
            to.y += shakes & 1 ? far / 2 : -far / 2;
        }
        const int part = extras.edges && h == 200 ? 3 : 1, pw = w * part, ph = h * part;       /* the texture's size */
        int zoom = (to.h + ph - 1) / ph;
        if (zoom < 1) zoom = 1;
        if (zoom * pw > 4096) zoom = 4096 / pw;
        if (!pic.pc || pic.w != pw || pic.h != ph || pic.zoom != zoom) {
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
        static uint8_t rgb[1024 * 768 * 3], large[WIDE_MOST * 200 * 9 * 3];
        for (int y = 0; y < h; y++) row(p, w, lit, light, y, rgb + y * w * 3);
        screen_colours(extras.colours, rgb, w * h);
        if (part == 3) screen_round(rgb, w, h, large);
        void *q; int pitch;
        if (!SDL_LockTexture(pic.pc, NULL, &q, &pitch)) {
            for (int y = 0; y < ph; y++) memcpy((uint8_t *)q + y * pitch, (part == 3 ? large : rgb) + y * pw * 3, (size_t)pw * 3);
            SDL_UnlockTexture(pic.pc);
        }
        SDL_Texture *from = pic.pc;
        if (pic.sharp && !SDL_SetRenderTarget(renderer, pic.sharp)) {
            SDL_RenderCopy(renderer, pic.pc, NULL, NULL);
            SDL_SetRenderTarget(renderer, NULL);
            from = pic.sharp;
        }
        screen_draw(renderer, from, to, h, extras.screen);
    }
    menu_draw_over(renderer, to);
    touch_draw(renderer);
    SDL_RenderPresent(renderer);
}

static void full_screen(void)
{
    const int full = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP;
    SDL_SetWindowFullscreen(window, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_ShowCursor(full ? SDL_ENABLE : SDL_DISABLE);
}

/* ---- the keyboard ---- */
/* a key's code on a PC. The arrows have the number pad's */
static uint8_t pc_key(SDL_Scancode k)
{
    static const struct { uint8_t sdl, n, pc; } runs[] = { { SDL_SCANCODE_1, 10, 2 }, { SDL_SCANCODE_F1, 10, 0x3B } };
    static const struct { SDL_Scancode sdl; uint8_t pc; } keys[] = {
        { SDL_SCANCODE_ESCAPE, 1 }, { SDL_SCANCODE_AC_BACK, 1 }, { SDL_SCANCODE_MINUS, 12 }, { SDL_SCANCODE_EQUALS, 13 }, { SDL_SCANCODE_BACKSPACE, 14 }, { SDL_SCANCODE_TAB, 15 },
        { SDL_SCANCODE_LEFTBRACKET, 26 }, { SDL_SCANCODE_RIGHTBRACKET, 27 }, { SDL_SCANCODE_RETURN, 28 }, { SDL_SCANCODE_KP_ENTER, 28 },
        { SDL_SCANCODE_LCTRL, 29 }, { SDL_SCANCODE_RCTRL, 29 }, { SDL_SCANCODE_SEMICOLON, 39 }, { SDL_SCANCODE_APOSTROPHE, 40 }, { SDL_SCANCODE_GRAVE, 41 },
        { SDL_SCANCODE_LSHIFT, 42 }, { SDL_SCANCODE_BACKSLASH, 43 }, { SDL_SCANCODE_COMMA, 51 }, { SDL_SCANCODE_PERIOD, 52 }, { SDL_SCANCODE_SLASH, 53 },
        { SDL_SCANCODE_KP_DIVIDE, 53 }, { SDL_SCANCODE_RSHIFT, 54 }, { SDL_SCANCODE_KP_MULTIPLY, 55 }, { SDL_SCANCODE_LALT, 56 }, { SDL_SCANCODE_RALT, 56 },
        { SDL_SCANCODE_SPACE, 57 }, { SDL_SCANCODE_CAPSLOCK, 58 }, { SDL_SCANCODE_NUMLOCKCLEAR, 69 }, { SDL_SCANCODE_SCROLLLOCK, 70 },
        { SDL_SCANCODE_HOME, 71 }, { SDL_SCANCODE_KP_7, 71 }, { SDL_SCANCODE_UP, 72 }, { SDL_SCANCODE_KP_8, 72 }, { SDL_SCANCODE_PAGEUP, 73 }, { SDL_SCANCODE_KP_9, 73 },
        { SDL_SCANCODE_KP_MINUS, 74 }, { SDL_SCANCODE_LEFT, 75 }, { SDL_SCANCODE_KP_4, 75 }, { SDL_SCANCODE_KP_5, 76 }, { SDL_SCANCODE_RIGHT, 77 }, { SDL_SCANCODE_KP_6, 77 },
        { SDL_SCANCODE_KP_PLUS, 78 }, { SDL_SCANCODE_END, 79 }, { SDL_SCANCODE_KP_1, 79 }, { SDL_SCANCODE_DOWN, 80 }, { SDL_SCANCODE_KP_2, 80 },
        { SDL_SCANCODE_PAGEDOWN, 81 }, { SDL_SCANCODE_KP_3, 81 }, { SDL_SCANCODE_INSERT, 82 }, { SDL_SCANCODE_KP_0, 82 }, { SDL_SCANCODE_DELETE, 83 }, { SDL_SCANCODE_KP_PERIOD, 83 },
    };
    static const char letters[] = "\x1E\x30\x2E\x20\x12\x21\x22\x23\x17\x24\x25\x26\x32\x31\x18\x19\x10\x13\x1F\x14\x16\x2F\x11\x2D\x15\x2C";       /* A to Z */
    if (k >= SDL_SCANCODE_A && k <= SDL_SCANCODE_Z) return letters[k - SDL_SCANCODE_A];
    for (int i = 0; i < 2; i++) if (k >= runs[i].sdl && k < (unsigned)runs[i].sdl + runs[i].n) return runs[i].pc + (k - runs[i].sdl);
    for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) if (keys[i].sdl == k) return keys[i].pc;
    return 0;
}

/* six buttons on the keyboard, if the key is not one that is chosen in the game: U I O and J K L for player 1,
   R T Y and F G H for player 2 */
static uint8_t six_keys[2];
static void six_key(SDL_Scancode k, int down)
{
    static const SDL_Scancode keys[2][6] = {
        { SDL_SCANCODE_U, SDL_SCANCODE_I, SDL_SCANCODE_O, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L },
        { SDL_SCANCODE_R, SDL_SCANCODE_T, SDL_SCANCODE_Y, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H } };
    for (int i = 0; i < 6; i++) if (down && (V8(KEYS_1 + i * 2) == pc_key(k) || V8(KEYS_2 + i * 2) == pc_key(k))) return;
    for (int n = 0; n < 2; n++) for (int i = 0; i < 6; i++) if (keys[n][i] == k) {
        if (down) six_keys[n] |= 1 << i; else six_keys[n] &= ~(1 << i);
    }
}

/* what holds each key down: a bit for the keyboard, and one for each gamepad */
static uint8_t held[128];
static uint8_t repeats; static int repeat_in;
#define REPEAT_FIRST 35                         /* frames: a PC's half a second, then 11 a second */
#define REPEAT_NEXT 6

static void key(uint8_t pc, int who, int down)
{
    if (!pc) return;
    const uint8_t was = held[pc];
    held[pc] = down ? was | who : was & ~who;
    if (!was == !held[pc]) return;
    eng_input_key(down ? pc : pc | 0x80);
    if (down) { repeats = pc; repeat_in = REPEAT_FIRST; }
    else if (repeats == pc) repeats = 0;
}

static void key_repeat(void)
{
    if (!repeats || --repeat_in) return;
    eng_input_key(repeats);
    repeat_in = REPEAT_NEXT;
}

static void all_up(int who) { if (who & 1) six_keys[0] = six_keys[1] = 0; for (int i = 1; i < 128; i++) if (held[i] & who) key(i, who, 0); }

/* ---- gamepads ---- */
/* The first plays as player 1's keys, whatever they are set to in the game, and the second as player 2's */
enum { UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8, BUTTON_1 = 0x20, BUTTON_2 = 0x40 };

static struct { SDL_GameController *c; } pad[2];
/* what plays with a player's keys: the gamepads and the touch screen. let_go: what closed the menu is not for the
   game */
static struct { uint8_t now[128], six; int let_go; } source[3];
#define TOUCH_SCREEN 2

static void source_up(int n) { all_up(2 << n); memset(source[n].now, 0, sizeof source[n].now); source[n].six = 0; }

/* source n does this for the player */
static void play(int n, int player, int what, int six_now, int start, int back)
{
    uint8_t now[128] = { 0 };
    for (int i = 0; i < 6; i++) {
        const uint16_t k = (player ? KEYS_2 : KEYS_1) + i * 2;
        if (what & V8(k + 1)) now[V8(k) & 0x7F] = 1;
    }
    if (source[n].let_go) { if (what || six_now || start || back) return; source[n].let_go = 0; }
    source[n].six = six_now;
    if (start) now[0x1C] = 1;                   /* Enter */
    if (back) now[0x01] = 1;                    /* Esc */
    for (int i = 1; i < 128; i++) if (now[i] != source[n].now[i]) key(i, 2 << n, now[i]);
    memcpy(source[n].now, now, sizeof now);
    question_answered = 0xFF;                   /* it wants a word typed, which these cannot */
}

static void pads_find(void)
{
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (!SDL_IsGameController(i) || SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i))) continue;
        for (int n = 0; n < 2; n++) if (!pad[n].c) { pad[n].c = SDL_GameControllerOpen(i); break; }
    }
}

static void pads_read(void)
{
    for (int n = 0; n < 2; n++) {
        SDL_GameController *c = pad[n].c;
        if (!c) continue;
        if (!SDL_GameControllerGetAttached(c)) { SDL_GameControllerClose(c); pad[n].c = NULL; source_up(n); continue; }
#define B(b) SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_##b)
        const int x = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX), y = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY), far = 14000;
        int what = (B(DPAD_UP) || y < -far ? UP : 0) | (B(DPAD_DOWN) || y > far ? DOWN : 0) | (B(DPAD_LEFT) || x < -far ? LEFT : 0) | (B(DPAD_RIGHT) || x > far ? RIGHT : 0);
        int six_now = 0;
        const uint8_t down[PAD_BUTTONS] = { [PAD_BX] = B(X), [PAD_BY] = B(Y), [PAD_BA] = B(A), [PAD_BB] = B(B), [PAD_LB] = B(LEFTSHOULDER), [PAD_RB] = B(RIGHTSHOULDER),
            [PAD_LT] = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > far, [PAD_RT] = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > far };
        for (int i = 0; i < PAD_BUTTONS; i++) {
            const int does = pad_does[n][!!extras.six][i];
            if (!down[i] || !does) continue;
            if (extras.six) six_now |= 1 << (does - 1); else what |= does == 1 ? BUTTON_1 : BUTTON_2;
        }
        play(n, n, what, six_now, B(START), B(BACK));
#undef B
    }
    if (touch_shown) {
        const Touch t = touch_now();
        play(TOUCH_SCREEN, 0, t.what & 0xFF, t.six, t.what & TOUCH_START, t.what & TOUCH_BACK);
    }
}

/* a hit: the one hit feels it, the one who did it a little, and a hard one shakes the picture */
#define SHAKE_FRAMES 12
#define HARD 17                                 /* health: a light one takes 8, a heavy one 17, and more at the higher levels */
static void hit(int player, int points, int left)
{
    if (extras.shake && (points >= HARD || !left)) shakes = SHAKE_FRAMES;
    if (extras.rumble) for (int n = 0; n < 2; n++) {
        int force = 0x3000 + points * 0x0900;
        if (!left) force = 0xFFFF;
        if (n != player) force /= 3;
        if (force > 0xFFFF) force = 0xFFFF;
        if (pad[n].c) SDL_GameControllerRumble(pad[n].c, (Uint16)force, (Uint16)(force / 2), left ? 100 + points * 10 : 500);
    }
}

/* ---- the extras' menu ---- */
static void menu_switch(void)
{
    menu_open = !menu_open;
    all_up(1);
    touch_none();
    for (int n = 0; n < 3; n++) { source_up(n); source[n].let_go = 1; }
    pic.again = 1;
}

static int menu_event(const SDL_Event *e)
{
    int what = 0;
    if (e->type == SDL_KEYDOWN) switch (e->key.keysym.scancode) {
        case SDL_SCANCODE_UP: what = MENU_UP; break;
        case SDL_SCANCODE_DOWN: what = MENU_DOWN; break;
        case SDL_SCANCODE_LEFT: what = MENU_LEFT; break;
        case SDL_SCANCODE_RIGHT: what = MENU_RIGHT; break;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_SPACE: what = MENU_OK; break;
        case SDL_SCANCODE_ESCAPE: what = MENU_BACK; break;
        default: break;
    }
    if (e->type == SDL_CONTROLLERBUTTONDOWN) switch (e->cbutton.button) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP: what = MENU_UP; break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: what = MENU_DOWN; break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: what = MENU_LEFT; break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: what = MENU_RIGHT; break;
        case SDL_CONTROLLER_BUTTON_A: what = MENU_OK; break;
        case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_BACK: what = MENU_BACK; break;
        default: break;
    }
    if (what) { menu_key(what); pic.again = 1; }
    return what;
}

/* ---- saved fights ---- */
static int same_song;                           /* when going on */
static void saved(int good) { menu_say(good ? "SAVED" : "COULD NOT SAVE"); pic.again = 1; }

static void fights(void)
{
    const int asked = menu_asks;
    menu_asks = 0;
    if (!asked) return;
    pic.again = 1;
    if (asked == ASK_SAVE) {
        if (state_can_save()) state_save(fight_slot); else menu_say("ONLY IN A FIGHT");
        return;
    }
    all_up(1);
    for (int n = 0; n < 3; n++) source_up(n);
    if (!set_up || !state_load(fight_slot)) { menu_say(set_up ? "NOTHING TO LOAD" : "NOT YET"); return; }
    smooth_put_back(NULL);
    holds = 30;
    rewind_skip = extras.wide;                  /* there is no wide picture yet */
    audio_again(0);
    repeats = 0;
    shakes = 0;
    menu_say("LOADED");
    same_song = 0;
    longjmp(done, 3);                           /* out of whatever the game was doing */
}

/* ---- each frame ---- */
static int wants_rewind(void)
{
    int held_now = SDL_GetKeyboardState(NULL)[SDL_SCANCODE_BACKSPACE] || (touch_shown && touch_now().what & TOUCH_REWIND);
    for (int n = 0; n < 2; n++) if (pad[n].c) held_now |= SDL_GameControllerGetButton(pad[n].c, SDL_CONTROLLER_BUTTON_LEFTSTICK);
    return held_now && extras.rewind && !menu_open && !game_typing && rewind_can();
}

static void events(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if ((e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_F12) ||
            (e.type == SDL_CONTROLLERBUTTONDOWN && e.cbutton.button == SDL_CONTROLLER_BUTTON_RIGHTSTICK)) { menu_switch(); continue; }
        if (touch_event(&e)) { menu_switch(); continue; }
        if (touch_shown && !game_typing && ((e.type == SDL_KEYDOWN && e.key.keysym.scancode != SDL_SCANCODE_AC_BACK) || e.type == SDL_CONTROLLERBUTTONDOWN)) { touch_shown = 0; touch_none(); source_up(TOUCH_SCREEN); pic.again = 1; }
        if (menu_open && menu_event(&e)) continue;
        if (e.type == SDL_KEYDOWN && (e.key.keysym.scancode == SDL_SCANCODE_F7 || e.key.keysym.scancode == SDL_SCANCODE_F8)) {
            if (!e.key.repeat && !menu_open) menu_asks = e.key.keysym.scancode == SDL_SCANCODE_F7 ? ASK_SAVE : ASK_LOAD;
            continue;
        }
        switch (e.type) {
        case SDL_QUIT: longjmp(done, 1);
        case SDL_APP_WILLENTERBACKGROUND: save(); save_options(); break;    /* Android may end it there */
        case SDL_WINDOWEVENT:
            pic.again = 1;
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) all_up(1);
            break;
        case SDL_RENDER_TARGETS_RESET: case SDL_RENDER_DEVICE_RESET: pic.again = 1; pic.w = 0; break;
        case SDL_CONTROLLERDEVICEADDED: case SDL_CONTROLLERDEVICEREMOVED: pads_read(); pads_find(); break;
        case SDL_KEYDOWN:
            if (e.key.repeat) break;
            if (e.key.keysym.scancode == SDL_SCANCODE_F11 || (e.key.keysym.scancode == SDL_SCANCODE_RETURN && e.key.keysym.mod & KMOD_ALT)) { full_screen(); break; }
            if (e.key.keysym.scancode == SDL_SCANCODE_DELETE && e.key.keysym.mod & KMOD_CTRL && e.key.keysym.mod & KMOD_ALT) break;       /* it would restart the PC */
            if (e.key.keysym.scancode == SDL_SCANCODE_BACKSPACE && wants_rewind()) break;
            if (!menu_open) { key(pc_key(e.key.keysym.scancode), 1, 1); six_key(e.key.keysym.scancode, 1); }
            break;
        case SDL_KEYUP: key(pc_key(e.key.keysym.scancode), 1, 0); six_key(e.key.keysym.scancode, 0); break;
        }
    }
    if (menu_open) return;
    pads_read();
    key_repeat();
    if (game_typing && touch_shown && !SDL_IsTextInputActive()) SDL_StartTextInput();       /* the screen's keyboard */
    else if (!game_typing && SDL_IsTextInputActive()) SDL_StopTextInput();
    six.on = extras.six;
    training = (uint8_t)extras.training;
    boss.wanted = (uint8_t)extras.bosses;
    rewind_on = extras.rewind;
    flash_on = extras.flash;
    hit_stop = (uint8_t)extras.stop;
    cheats = (Cheats){ extras.never_hurt, extras.one_hit, extras.opponent, extras.credits, extras.same, extras.health_keys };
    for (int n = 0; n < 2; n++) six.now[n] = six_keys[n] | source[n].six | (n ? 0 : source[TOUCH_SCREEN].six);
}

static int late;                                /* by more than a frame: a screen of 60 Hz can hold each picture back */

/* wait until the next frame is due */
static void pace(void)
{
    static uint64_t due;
    const uint64_t second = SDL_GetPerformanceFrequency();
    uint64_t now = SDL_GetPerformanceCounter();
    const uint64_t frame = (uint64_t)(second / FRAME_RATE * 100 / extras.speed);
    due += frame;
    late = now > due + frame;
    if (now > due + second / 10) due = now;     /* it was held up: do not hurry after it */
    for (; now < due; now = SDL_GetPerformanceCounter()) {
        const uint64_t ms = (due - now) * 1000 / second;
        SDL_Delay(ms > 1 ? (Uint32)ms - 1 : 0);
    }
}

#define AUDIO_AHEAD (AUDIO_RATE / 20)           /* samples waiting to be played */
static void sound(void)
{
    static int16_t b[AUDIO_MOST * 2];
    audio_music = extras.music / 10.0;
    audio_effects = extras.effects / 10.0;
    audio_many = extras.many;
    audio_reverb = extras.reverb;
    tracks_on = extras.tracks;
    const int waiting = (int)(SDL_GetQueuedAudioSize(audio) / 4);
    /* the sound card's clock is not the PC's, so make a very little more or less */
    double off = (double)(AUDIO_AHEAD - waiting) / AUDIO_AHEAD;
    off = off > 1 ? 1 : off < -1 ? -1 : off;
    const int n = audio_take(b, AUDIO_MOST, (1 + off * 0.005) * 100 / extras.speed);      /* the notes keep their pitch */
    if (!audio || waiting > AUDIO_AHEAD * 4) return;
    if (!waiting) { static const int16_t none[AUDIO_AHEAD * 2]; SDL_QueueAudio(audio, none, sizeof none / 2); }
    SDL_QueueAudio(audio, b, n * 4);
}

/* While it is held, the fight goes back, about twice as fast as it went. Then it is played on from there */
#define REWIND_EACH 3                           /* display frames for each of the game's */
static int keys_again;                          /* the game has forgotten what is held */
static void go_back(void)
{
    if (!wants_rewind()) return;
    const uint8_t song = music_now;
    all_up(1);
    for (int n = 0; n < 3; n++) source_up(n);
    if (audio) SDL_ClearQueuedAudio(audio);
    rewinding = 1;
    shakes = 0;
    rewind_to(0);
    for (int n = 1; wants_rewind(); n++) {
        if (n % REWIND_EACH == 0) rewind_to(1);
        menu_say("<< REWIND");
        pic.again = 1;
        show();
        pace();
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) longjmp(done, 1);
            if (e.type == SDL_RENDER_TARGETS_RESET || e.type == SDL_RENDER_DEVICE_RESET) pic.w = 0;
            touch_event(&e);
        }
    }
    menu_say("");
    rewinding = 0;
    same_song = music_now == song;
    audio_again(same_song);
    repeats = 0;
    keys_again = 1;
    longjmp(done, 3);
}

static void press_again(void)
{
    if (!keys_again) return;
    keys_again = 0;
    const Uint8 *const now = SDL_GetKeyboardState(NULL);
    for (int k = 0; k < SDL_NUM_SCANCODES; k++) if (now[k] && k != SDL_SCANCODE_BACKSPACE) {
        key(pc_key(k), 1, 1);
        six_key(k, 1);
    }
}

static void on_frame(void)
{
    if (in_attract == 0xFF) set_up = 1;
    static int left_out;
    widen();
    if (shakes) shakes--;
    if (late && left_out < 6) left_out++; else { show(); left_out = 0; }
    sound();
    pace();
    press_again();
    events();
    while (menu_open) { widen(); show(); pace(); events(); }     /* the game stands still */
    if (menu_said()) pic.again = 1;
    fights();
    go_back();
}

/* ---- the start ---- */
#ifndef _WIN32
#include "icon.h"
static void set_icon(void)
{
    static uint32_t p[64 * 64];
    for (int i = 0; i < 64 * 64; i++) p[i] = icon_colours[icon_pixels[i] - 'a'];
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom(p, 64, 64, 32, 64 * 4, SDL_PIXELFORMAT_ARGB8888);
    if (s) SDL_SetWindowIcon(window, s);
    SDL_FreeSurface(s);
}
#endif

int main(int argc, char **argv)
{
    const char *asked = NULL;
    const char *deck = SDL_getenv("SteamDeck");         /* 1 on one */
    int full = deck && !strcmp(deck, "1");
#ifdef __ANDROID__
    full = 1;
    touch_shown = 1;
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
#endif
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--full")) full = 1;
        else if (argv[i][0] != '-' && !asked) asked = argv[i];
        else { fprintf(stderr, "usage: sf2 [FOLDER] [--full]\n"); return 2; }
    }
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER)) {
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)) stop(SDL_GetError());       /* with no sound, then */
    }
    const char *game = find_game(asked);
    if (!game) stop("The game's files were not found.\n\nPut SF2.EXE and the .SF2 files of your copy of the game in a folder called gamefiles, next to this program.");
    window = SDL_CreateWindow(TITLE, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 960, 720,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if (!window) stop(SDL_GetError());
    SDL_SetWindowMinimumSize(window, 320, 240);
#ifndef _WIN32                                 /* there the program has it */
    set_icon();
#endif
    renderer = SDL_CreateRenderer(window, -1, 0);
    if (!renderer) stop(SDL_GetError());
    if (full) SDL_ShowCursor(SDL_DISABLE);
    const SDL_AudioSpec want = { .freq = AUDIO_RATE, .format = AUDIO_S16SYS, .channels = 2, .samples = 512 };
    audio = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (audio) SDL_PauseAudioDevice(audio, 0);
    else fprintf(stderr, "no sound: %s\n", SDL_GetError());

    save_dir = SDL_GetPrefPath("", "sf2dosdecomp");
    extras_load(save_dir);
    eng_machine_init(game);
    eng_m.no_ems = 1;
    eng_dos_saves(save_dir);
    eng_dos_on_written = save;
    eng_dos_print = print;
    if (eng_dos_load(NULL, NULL)) stop("SF2.EXE cannot be read.");
    lift_init(LIFT_C);
    find_soundfont();
    find_tracks();
    audio_begin();
    smooth_begin();
    rewind_picture = keep_picture;
    rewind_show = smooth_put_back;
    on_hit = hit;
    pads_find();
    eng_clock_on_frame(on_frame);
    lift_on_exit(&done);
    if (save_dir) state_begin(save_dir);
    state_saved = saved;
    switch (setjmp(done)) {
    case 0: while (eng_clock_run_frame()) {} break;
    case 3: state_go_on(same_song); break;               /* it leaves by the others */
    }
    save();
    if (!eng_m.exited) save_options();
    else if (!strstr(said, "Thank you for playing")) stop(said);
    SDL_Quit();
    return 0;
}
