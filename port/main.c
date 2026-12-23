/* main.c - the port: the game in a window, with sound, keyboard and gamepads, through SDL. The game is the C in
 * game/ on the engine's virtual PC, and calls on_frame here at each frame the PC would show. */
#include <SDL.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "audio.h"
#include "chat.h"
#include "extras.h"
#include "midi.h"
#include "moment.h"
#include "net.h"
#include "pictures.h"
#include "router.h"
#include "smooth.h"
#include "stack.h"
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
#include "../game/controls.h"
#include "../game/six.h"
#include "../game/train.h"
#include "../game/boss.h"
#include "../game/cheat.h"
#include "../game/stop.h"
#include "../game/resume.h"
#include "version.h"

#define TITLE "Street Fighter II"
#define FRAME_RATE (INS_PER_US * 1e6 / FRAME_INS)       /* 70.09 */

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_AudioDeviceID audio;
static char *save_dir;
static jmp_buf done;
enum { RUN, QUIT, EXITED, GO_ON, SESSION, ALONE };      /* why it was jumped to */
static const char *game;                         /* the folder with its files */
static int online;                              /* this is a game that two PCs play */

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

/* the player's own music and pictures, and the ROMs of an MT-32: folders called music, pictures and mt32 in the same places */
static void find_own(void)
{
    char path[1024];
    char *base = SDL_GetBasePath();
    const char *const in[] = { base, "", save_dir };
    for (int i = 0; i < 3; i++) if (in[i]) {
        snprintf(path, sizeof path, "%smusic/", in[i]); tracks_folder(path);
        snprintf(path, sizeof path, "%spictures/", in[i]); pictures_folder(path);
        snprintf(path, sizeof path, "%smt32/", in[i]); midi_roms(path);
    }
    SDL_free(base);
}

/* The game saves its options only when it is left by its menu. When the window is closed, save them here */
#define CONFIG_SIZE 0x2F
static int set_up;
static void save_options(void)
{
    char path[1024];
    if (!save_dir || !set_up || online) return;
    snprintf(path, sizeof path, "%sCONFIG.SF2", save_dir);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    for (int i = 0; i < CONFIG_SIZE; i++) fputc(V8(CONFIG + i), f);
    fclose(f);
}
static void save(void) { if (save_dir && !online) eng_dos_save_written(save_dir); }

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
    int n = extras.pictures ? pictures_times() : 0;
    if (n > (oh + 199) / 200) n = (oh + 199) / 200;     /* no more than the window shows */
    uint32_t key = 0;
    const uint8_t *const big = n > 0 ? smooth_large(extras.smooth && !rewinding, &wide, n, &key) : NULL;
    const uint8_t *p = big ? NULL : smooth_picture(extras.smooth && !rewinding, &wide);
    if (holds && most > 320 && wide == 320 && !smooth_is_narrow()) { holds--; return; }
    holds = 0;
    int light = 0;
    const uint8_t *const lit = p ? flash_picture(&light) : NULL;
    const uint32_t hash = (big ? key : p ? hash_of(p, wide * 200) : eng_vga_hash()) + (uint32_t)light;
    if (hash == pic.hash && !pic.again && !touch_changed && !shakes) return;
    pic.hash = hash; pic.again = shakes > 0;       /* once more when it is over */
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_Rect to = { 0, 0, ow, oh };
    if (eng_vga_size(&w, &h) && ow > 0 && oh > 0) {
        if (p || big) w = wide;
        const int times = ow / w < oh / h ? ow / w : oh / h, across = p || big ? wide : 320;
        if (extras.whole && times) { to.w = w * times; to.h = h * times; }
        else if (ow * 240 > oh * across) to.w = oh * across / 240;
        else to.h = ow * 240 / across;
        to.x = (ow - to.w) / 2; to.y = (oh - to.h) / 2;
        if (shakes && !menu_open) {             /* less and less, up to 3 of the game's pixels */
            const int far = (shakes * to.h / 200 + 3) / 4;
            to.x += shakes & 2 ? far : -far;
            to.y += shakes & 1 ? far / 2 : -far / 2;
        }
        const int part = big ? n : extras.edges && h == 200 ? 3 : 1, pw = w * part, ph = h * part;       /* the texture's size */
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
        static uint8_t rgb[1024 * 768 * 3], large[WIDE_MOST * PICTURES_MOST * 200 * PICTURES_MOST * 3];
        if (big) { memcpy(large, big, (size_t)pw * ph * 3); screen_colours(extras.colours, large, pw * ph); }
        else {
            for (int y = 0; y < h; y++) row(p, w, lit, light, y, rgb + y * w * 3);
            screen_colours(extras.colours, rgb, w * h);
            if (part == 3) screen_round(rgb, w, h, large);
        }
        void *q; int pitch;
        if (!SDL_LockTexture(pic.pc, NULL, &q, &pitch)) {
            for (int y = 0; y < ph; y++) memcpy((uint8_t *)q + y * pitch, (big || part == 3 ? large : rgb) + y * pw * 3, (size_t)pw * 3);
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
    if (online) chat_draw(renderer, to);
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
static const SDL_Scancode sixes[2][6] = {
    { SDL_SCANCODE_U, SDL_SCANCODE_I, SDL_SCANCODE_O, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L },
    { SDL_SCANCODE_R, SDL_SCANCODE_T, SDL_SCANCODE_Y, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H } };
static void six_key(SDL_Scancode k, int down)
{
    for (int i = 0; i < 6; i++) if (down && (V8(KEYS_1 + i * 2) == pc_key(k) || V8(KEYS_2 + i * 2) == pc_key(k))) return;
    for (int n = 0; n < 2; n++) for (int i = 0; i < 6; i++) if (sixes[n][i] == k) {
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

typedef struct { int what, six, start, back; } Pressed;

static void source_up(int n) { all_up(2 << n); memset(source[n].now, 0, sizeof source[n].now); source[n].six = 0; }

/* source n does this for the player */
static void play(int n, int player, Pressed p)
{
    const int what = p.what, six_now = p.six, start = p.start, back = p.back;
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

/* what is held on gamepad n. 0: there is none */
static int pad_now(int n, Pressed *p)
{
    SDL_GameController *c = pad[n].c;
    if (!c) return 0;
#define B(b) SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_##b)
    const int x = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX), y = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY), far = 14000;
    int what = (B(DPAD_UP) || y < -far ? UP : 0) | (B(DPAD_DOWN) || y > far ? DOWN : 0) | (B(DPAD_LEFT) || x < -far ? LEFT : 0) | (B(DPAD_RIGHT) || x > far ? RIGHT : 0);
    int six_now = 0;
    const uint8_t down[PAD_BUTTONS] = { [PAD_BX] = B(X), [PAD_BY] = B(Y), [PAD_BA] = B(A), [PAD_BB] = B(B), [PAD_LB] = B(LEFTSHOULDER), [PAD_RB] = B(RIGHTSHOULDER),
        [PAD_LT] = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > far, [PAD_RT] = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > far };
    for (int i = 0; i < PAD_BUTTONS; i++) {
        const int does = pad_does[n][!!six_buttons()][i];
        if (!down[i] || !does) continue;
        if (six_buttons()) six_now |= 1 << (does - 1); else what |= does == 1 ? BUTTON_1 : BUTTON_2;
    }
    *p = (Pressed){ what, six_now, B(START), B(BACK) };
#undef B
    return 1;
}

static Pressed screen_now(void)
{
    const Touch t = touch_now();
    return (Pressed){ t.what & 0xFF, t.six, t.what & TOUCH_START, t.what & TOUCH_BACK };
}

static void pads_gone(void)
{
    for (int n = 0; n < 2; n++) if (pad[n].c && !SDL_GameControllerGetAttached(pad[n].c)) {
        SDL_GameControllerClose(pad[n].c);
        pad[n].c = NULL;
        if (!online) source_up(n);
    }
}

static void pads_read(void)
{
    Pressed p;
    pads_gone();
    for (int n = 0; n < 2; n++) if (pad_now(n, &p)) play(n, n, p);
    if (touch_shown) play(TOUCH_SCREEN, 0, screen_now());
}

/* a hit: the one hit feels it, the one who did it a little, and a hard one shakes the picture */
#define SHAKE_FRAMES 12
#define HARD 17                                 /* health: a light one takes 8, a heavy one 17, and more at the higher levels */
static void feel(int player, int points, int left)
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

/* Online, a hit waits until its frame is over. If the game went back and it happens again, it was felt already */
static struct { int player, points, left; } hits[4];
static int hits_n;
static uint32_t felt[2];                        /* at which frame, from 1 */
static void hit(int player, int points, int left)
{
    if (!online) { feel(player, points, left); return; }
    if (hits_n == 4) return;
    hits[hits_n].player = player; hits[hits_n].points = points; hits[hits_n++].left = left;
}
static void hits_felt(uint32_t frame, int again)
{
    for (int i = 0; i < hits_n; i++) {
        uint32_t *const at = &felt[hits[i].player & 1];
        const int far = (int)(frame + 1 - *at);
        if (again && *at && far > -8 && far < 8) continue;
        *at = frame + 1;
        feel(hits[i].player, hits[i].points, hits[i].left);
    }
    hits_n = 0;
}

/* ---- the extras' menu ---- */
static void menu_switch(void)
{
    menu_open = !menu_open;
    touch_none();
    pic.again = 1;
    if (online) return;                         /* the game goes on, and what is held is in online_input */
    all_up(1);
    for (int n = 0; n < 3; n++) { source_up(n); source[n].let_go = 1; }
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
    if (asked != ASK_SAVE && asked != ASK_LOAD) return;
    menu_asks = 0;
    pic.again = 1;
    if (online) { menu_say("NOT ONLINE"); return; }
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
    longjmp(done, GO_ON);                       /* out of whatever the game was doing */
}

/* ---- each frame ---- */
static int wants_rewind(void)
{
    int held_now = SDL_GetKeyboardState(NULL)[SDL_SCANCODE_BACKSPACE] || (touch_shown && touch_now().what & TOUCH_REWIND);
    for (int n = 0; n < 2; n++) if (pad[n].c) held_now |= SDL_GameControllerGetButton(pad[n].c, SDL_CONTROLLER_BUTTON_LEFTSTICK);
    return held_now && extras.rewind && !online && !menu_open && !game_typing && rewind_can();
}

static int own_key(uint8_t pc);
static void quit(void) { net_leave(); longjmp(done, QUIT); }

/* a keyboard on the screen, where there is one */
static void text_input(void)
{
    const int wanted = menu_typing() || chat_open || (game_typing && touch_shown);
    if (wanted && !SDL_IsTextInputActive()) SDL_StartTextInput();
    else if (!wanted && SDL_IsTextInputActive()) SDL_StopTextInput();
}

static void take_events(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (menu_type(&e)) { pic.again = 1; continue; }
        if (chat_open && !menu_open && (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP || e.type == SDL_TEXTINPUT)) { chat_event(&e); continue; }
        if ((e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_F12) ||
            (e.type == SDL_CONTROLLERBUTTONDOWN && e.cbutton.button == SDL_CONTROLLER_BUTTON_RIGHTSTICK)) { menu_switch(); continue; }
        const int button = touch_event(&e);
        if (button == 1) { menu_switch(); continue; }
        if (button == 2) { chat_begin(); continue; }
        if (touch_shown && !game_typing && !online && ((e.type == SDL_KEYDOWN && e.key.keysym.scancode != SDL_SCANCODE_AC_BACK) || e.type == SDL_CONTROLLERBUTTONDOWN)) { touch_shown = 0; touch_none(); source_up(TOUCH_SCREEN); pic.again = 1; }
        if (menu_open && menu_event(&e)) continue;
        if (e.type == SDL_KEYDOWN && (e.key.keysym.scancode == SDL_SCANCODE_F7 || e.key.keysym.scancode == SDL_SCANCODE_F8)) {
            if (!e.key.repeat && !menu_open) menu_asks = e.key.keysym.scancode == SDL_SCANCODE_F7 ? ASK_SAVE : ASK_LOAD;
            continue;
        }
        switch (e.type) {
        case SDL_QUIT: quit(); break;
        case SDL_APP_WILLENTERBACKGROUND: save(); save_options(); break;    /* Android may end it there */
        case SDL_WINDOWEVENT:
            pic.again = 1;
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && !online) all_up(1);
            break;
        case SDL_RENDER_TARGETS_RESET: case SDL_RENDER_DEVICE_RESET: pic.again = 1; pic.w = 0; break;
        case SDL_CONTROLLERDEVICEADDED: case SDL_CONTROLLERDEVICEREMOVED: pads_gone(); pads_find(); break;
        case SDL_KEYDOWN:
            if (e.key.repeat) break;
            if (e.key.keysym.scancode == SDL_SCANCODE_F11 || (e.key.keysym.scancode == SDL_SCANCODE_RETURN && e.key.keysym.mod & KMOD_ALT)) { full_screen(); break; }
            if (e.key.keysym.scancode == SDL_SCANCODE_DELETE && e.key.keysym.mod & KMOD_CTRL && e.key.keysym.mod & KMOD_ALT) break;       /* it would restart the PC */
            if (e.key.keysym.scancode == SDL_SCANCODE_BACKSPACE && wants_rewind()) break;
            if (online) { if (e.key.keysym.scancode == SDL_SCANCODE_T && !menu_open && !own_key(pc_key(SDL_SCANCODE_T))) chat_begin(); break; }
            if (!menu_open) { key(pc_key(e.key.keysym.scancode), 1, 1); six_key(e.key.keysym.scancode, 1); }
            break;
        case SDL_KEYUP: if (online) break; key(pc_key(e.key.keysym.scancode), 1, 0); six_key(e.key.keysym.scancode, 0); break;
        }
    }
    text_input();
}

/* the extras that change how the game plays */
static void rules(void)
{
    static int own;
    static int seen = -1;
    const int wanted = extras.pictures;
    if (wanted != own) {
        own = wanted;
        if (set_up && !wanted) smooth_stage_again(0);
        const int n = pictures_on(wanted, game);
        if (set_up && wanted) smooth_stage_again(1);
        smooth_art_again();
        static char s[32];
        if (n) snprintf(s, sizeof s, "%d PICTURE%s OF YOURS", n, n == 1 ? "" : "S"); else snprintf(s, sizeof s, "NO PICTURES FOUND");
        if (wanted) { menu_say(s); pic.again = 1; }
    }
    if (seen != !online) {              /* the PC's memory is compared online, so there they are only shown */
        seen = !online;
        pictures_in_game(seen);
        smooth_art_again();
    }
    if (online) {
        const NetRules r = net_rules();
        six.on = r.six;
        training = 0;
        boss.wanted = r.bosses;
        rewind_on = 0;
        hit_stop = r.stop;
        cheats = (Cheats){ .same = r.same };
        return;
    }
    six.on = extras.six;
    training = (uint8_t)extras.training;
    boss.wanted = (uint8_t)extras.bosses;
    rewind_on = extras.rewind;
    hit_stop = (uint8_t)extras.stop;
    cheats = (Cheats){ extras.never_hurt, extras.one_hit, extras.opponent, extras.credits, extras.same, extras.health_keys };
}

static void events(void)
{
    take_events();
    if (menu_open) return;
    pads_read();
    key_repeat();
    rules();
    for (int n = 0; n < 2; n++) six.now[n] = six_keys[n] | source[n].six | (n ? 0 : source[TOUCH_SCREEN].six);
}

static double slower = 1;                       /* online: the other PC is behind */
static int speed(void) { return online ? 100 : extras.speed; }
static int late;                                /* by more than a frame: a screen of 60 Hz can hold each picture back */

/* wait until the next frame is due */
static void pace(void)
{
    static uint64_t due;
    const uint64_t second = SDL_GetPerformanceFrequency();
    uint64_t now = SDL_GetPerformanceCounter();
    const uint64_t frame = (uint64_t)(second / FRAME_RATE * 100 / speed() * slower);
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
    const int n = audio_take(b, AUDIO_MOST, (1 + off * 0.005) * 100 / speed());      /* the notes keep their pitch */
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
            if (e.type == SDL_QUIT) quit();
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
    longjmp(done, GO_ON);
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

/* ---- online ---- */
/* Both PCs begin the game anew, hurry through its title to where the fighters are chosen, and from then on do the same
 * at each frame (net.h). The host is player 1, and his keyboard also works the menus.
 * What the other player does comes late, so the game goes on as if he still held what he held last. When something else
 * comes, it goes back to that frame (moment.h) and does the ones since then again, before the next picture. For that it
 * has a stack of its own (stack.h), and rests at each frame while this does the rest */
static int hurry;                               /* 1 and the frames so far */
static uint32_t net_frame;
static uint8_t own_keys[KEYS_SIZE];             /* the player's own, as KEYS_1 */
static uint8_t raw_held[2];
static int let_go;

static int own_key(uint8_t pc)
{
    for (int i = 0; i < KEYS_SIZE; i += 2) if (own_keys[i] == pc) return own_keys[i + 1];
    return 0;
}

/* the same start for both */
static void online_begin(void)
{
    const NetRules r = net_rules();
    uint8_t config[CONFIG_SIZE], was[CONFIG_SIZE];
    for (int i = 0; i < CONFIG_SIZE; i++) was[i] = V8(CONFIG + i);
    controls_1 = KIND_KEYS_1;
    controls_2 = KIND_KEYS_2;
    for (int n = 0; n < 2; n++) {
        controls_of(n)->kind_before = n ? KIND_KEYS_2 : KIND_KEYS_1;
        controls_of(n)->state = r.two[n] ? CTL_IS_TWO_BUTTONS : 0;
    }
    for (int i = 0; i < KEYS_SIZE; i++) { V8(KEYS_1 + i) = V8(KEYS_1_FIRST + i); V8(KEYS_2 + i) = V8(KEYS_2_FIRST + i); }
    sound_card = r.card > 10 || r.card & 1 ? 6 : r.card;
    for (int i = 0; i < CONFIG_SIZE; i++) { config[i] = V8(CONFIG + i); V8(CONFIG + i) = was[i]; }
    eng_dos_give("CONFIG.SF2", config, sizeof config);
    eng_dos_give("HIGHSCOR.SF2", "", 0);
    time_limit = r.limit;
    for (int i = 0; i < 4; i++) eng_m.mem[0x46C + i] = (uint8_t)(r.seed >> i * 8);     /* the clock, which its random numbers begin with */
    six_ruled = r.six;
    hurry = 1;
    net_frame = 0;
    let_go = 1;
    raw_held[0] = raw_held[1] = 0;
}

static void online_hurry(void)
{
    static const struct { int at; uint8_t key; } taps[] = { { 620, 0x1C }, { 760, 0x1C }, { 900, 0x50 }, { 950, 0x1C } };      /* on, on, down to V.S., and it */
    static int16_t unheard[AUDIO_MOST * 2];
    const int n = hurry++;
    audio_take(unheard, AUDIO_MOST, 1);
    question_answered = 0xFF;
    for (int i = 0; i < 4; i++) {
        if (n == taps[i].at) key(taps[i].key, 1, 1);
        if (n == taps[i].at + 5) key(taps[i].key, 1, 0);
    }
    if (n % 32 == 0) net_poll();
    if (n > taps[3].at + 5 && (for_two == 0xFF || n > 4000)) {
        hurry = 0;
        set_up = 1;
        repeats = 0;
        pic.again = 1;
        char s[40];
        snprintf(s, sizeof s, "%.10s JOINED YOU", net_other());
        menu_say(net_is_host() ? s : net_text());
    }
}

/* what this player does now, from all he has */
static NetInput online_input(void)
{
    const Uint8 *const k = SDL_GetKeyboardState(NULL);
    Pressed all = { 0, 0, 0, 0 }, p;
    NetInput in = { 0 };
    int raws = 0, any = 0;
    if (menu_open || chat_open || !(SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS)) { let_go = 1; return in; }
    for (int n = 0; n < 2; n++) if (pad_now(n, &p)) { all.what |= p.what; all.six |= p.six; all.start |= p.start; all.back |= p.back; }
    if (touch_shown) { p = screen_now(); all.what |= p.what; all.six |= p.six; all.start |= p.start; all.back |= p.back; }
    for (int c = 0; c < SDL_NUM_SCANCODES; c++) if (k[c]) {
        const uint8_t pc = pc_key(c);
        int is_six = 0;
        if (!pc) continue;
        any = 1;
        if (own_key(pc)) { all.what |= own_key(pc); continue; }
        if (six_buttons()) for (int i = 0; i < 6; i++) if (sixes[0][i] == (SDL_Scancode)c) { all.six |= 1 << i; is_six = 1; }
        if (pc == 0x01) all.back = 1;
        else if (pc == 0x1C) all.start = 1;
        else if (!is_six && raws < 2) in.raw[raws++] = pc;
    }
    if (let_go) {
        if (any || all.what || all.six || all.start || all.back) return (NetInput){ 0 };
        let_go = 0;
    }
    in.what = (uint8_t)all.what;
    in.six = (uint8_t)all.six;
    in.more = (uint8_t)(!!all.start | !!all.back << 1);
    return in;
}

/* and what a player did, on both PCs. The other keys are the host's, but not those that the players fight with */
static void online_play(int n, NetInput in)
{
    source[n].let_go = 0;
    play(n, n, (Pressed){ in.what, in.six, !n && in.more & 1, !n && in.more & 2 });
    six.now[n] = source[n].six;
    if (n) return;
    for (int i = 0; i < 2; i++) {
        uint8_t pc = in.raw[i] & 0x7F;
        if (pc == 0x53) pc = 0;                 /* with Ctrl and Alt it restarts the PC */
        for (int k = 0; k < KEYS_SIZE; k += 2) if (!game_typing && (V8(KEYS_1 + k) == pc || V8(KEYS_2 + k) == pc)) pc = 0;
        in.raw[i] = pc;
    }
    for (int i = 0; i < 2; i++) if (raw_held[i] && raw_held[i] != in.raw[0] && raw_held[i] != in.raw[1]) key(raw_held[i], 1, 0);
    for (int i = 0; i < 2; i++) if (in.raw[i] && in.raw[i] != raw_held[0] && in.raw[i] != raw_held[1]) key(in.raw[i], 1, 1);
    memcpy(raw_held, in.raw, sizeof raw_held);
}

#define HASH_EACH 64                            /* frames */
static void network(void);
static void online_over(const char *why)
{
    menu_say(why);
    longjmp(done, ALONE);
}

static void whole_game(void) { while (eng_clock_run_frame()) {} for (;;) stack_rest(); }

/* the game's next frame. again: it did it before, and what is heard and felt of it is put right after the last one */
static void online_go(uint32_t frame, int again)
{
    if (!eng_m.exited) stack_go();
    audio_frame(again);
    hits_felt(frame, again);
}

#define SENT 64
static NetInput sent[SENT], guess[SENT];        /* what this player does, and what the other was taken to do, by frame */
static uint32_t checked;                        /* the first frame of which it is not known if the guess was right */

static NetInput theirs_at(uint32_t frame)
{
    NetInput in = { 0 };
    if (!net_get(frame, &in) && net_has()) net_get(net_has() - 1, &in);
    return in;
}

static void online_play_both(uint32_t frame)
{
    const NetInput mine = sent[frame % SENT], theirs = guess[frame % SENT] = theirs_at(frame);
    online_play(0, net_is_host() ? mine : theirs);
    online_play(1, net_is_host() ? theirs : mine);
    key_repeat();
}

static void online_again(uint32_t from)
{
    int ow = 0, oh = 0;
    if (extras.wide) SDL_GetRendererOutputSize(renderer, &ow, &oh);
    audio_back();
    moment_back(from);
    while (from < net_frame) {
        online_play_both(from);
        online_go(from++, 1);
        int wide = columns(ow, oh);
        if (extras.wide) smooth_picture(extras.smooth, &wide);     /* a wide screen may still need it for the next one */
        moment_keep(from);
    }
    audio_forward();
    smooth_large_again();
}

/* what has come of the other's input: was it as guessed? */
static void online_check(void)
{
    while (checked < net_has() && checked < net_frame) {
        const NetInput theirs = theirs_at(checked);
        if (memcmp(&theirs, &guess[checked % SENT], sizeof theirs)) online_again(checked);
        if (++checked % HASH_EACH == 0 && !net_same(checked, moment_hash(checked))) { net_leave(); online_over(NET_DIFFERS); }
    }
}

static void online_frame(void)
{
    const int later = net_delay();
    take_events();
    pads_gone();
    if (menu_said()) pic.again = 1;
    fights();
    char s[NET_TEXT];
    while (net_heard(s, sizeof s)) chat_line(net_other(), s);
    if (chat_changed()) pic.again = 1;
    if (!net_frame) { memset(sent, 0, sizeof sent); memset(felt, 0, sizeof felt); checked = 0; }
    moment_keep(net_frame);
    sent[(net_frame + later) % SENT] = online_input();
    net_put(net_frame + later, sent[(net_frame + later) % SENT]);
    online_check();
    const uint32_t from = SDL_GetTicks();
    int told = 0;
    while (net_frame - checked >= NET_GUESS) {
        network();
        online_check();
        if (SDL_GetTicks() - from > 300) {
            if (!told) menu_say("WAITING FOR THE OTHER PLAYER");
            told = 1;
            take_events();
            pic.again = 1;
            show();
            SDL_Delay(10);
        } else SDL_Delay(1);
    }
    if (told) menu_say("");
    if (eng_m.exited && checked == net_frame) longjmp(done, EXITED);        /* and it is no guess */
    online_play_both(net_frame);
    rules();
    net_frame++;
    const double ahead = net_ahead(net_frame) - 0.5;
    slower = ahead <= 0 ? 1 : ahead > 5 ? 1.05 : 1 + ahead * 0.01;
}

static uint64_t game_version(void)
{
    static const char *const names[] = { "INDEX.SF2", "SPRITE1.SF2", "SPRITE2.SF2", "GENERAL.SF2", "BACKDROP.SF2", "EXTRAS.SF2", "SBDRIVER.DRV" };
    uint64_t h = SOURCE_HASH;
    for (int i = 0; i < 7; i++) h = (h ^ eng_dos_file_hash(names[i])) * 1099511628211ull;
    return h;
}

/* at each frame, also while the menu is open */
static void network(void)
{
    static int was, router;
    const int asked = menu_asks;
    if (asked >= ASK_HOST) {
        menu_asks = 0;
        const int two = !!(controls_of(0)->state & CTL_IS_TWO_BUTTONS);
        if (asked == ASK_LEAVE) net_leave();
        else if (asked == ASK_CHAT) { if (online) { menu_open = 0; chat_begin(); } }
        else if (online) return;
        else if (!set_up) menu_asks = asked;    /* its options are not loaded yet */
        else if (!stack_there) menu_say("NOT ON THIS PROCESSOR");
        else if (asked == ASK_HOST)
            net_host(game_version(), my_name, (NetRules){ sound_card, !!extras.six, !!extras.bosses, !!extras.stop, !!extras.same, time_limit, { (uint8_t)two, 0 }, 0 });
        else net_join(game_version(), my_name, join_address, two);
        if (!online) for (int i = 0; i < KEYS_SIZE; i++) own_keys[i] = V8(KEYS_1 + i);
    }
    const int state = net_poll();
    if (state == NET_HOSTS && !router) { router = 1; router_open(NET_PORT, net_own_address()); }
    if (state == NET_OFF && router) { router = 0; router_close(); }
    char s[NET_LINES][40] = { "", "", "" }, outside[16];
    const int opened = router_state(outside, sizeof outside);
    if (state == NET_PLAYS) snprintf(s[1], 40, "PING %d MS, DELAY %d FRAMES", net_ping(), net_delay());
    if (state == NET_HOSTS) {
        if (net_own_address()[0]) snprintf(s[1], 40, "HERE: %.20s", net_own_address());
        if (!opened) snprintf(s[2], 40, "ASKING THE ROUTER");
        else if (opened == 1 && outside[0]) snprintf(s[2], 40, "INTERNET: %s", outside);
        else snprintf(s[2], 40, opened == 1 ? "THE ROUTER IS OPEN" : "INTERNET: OPEN UDP PORT %d", NET_PORT);
    }
    snprintf(s[0], 40, "%.31s", net_text());
    if (memcmp(s, net_lines, sizeof s)) { memcpy(net_lines, s, sizeof s); pic.again = 1; }
    const int before = was;
    was = state;
    if (state == NET_PLAYS && !online) longjmp(done, SESSION);
    if (state == NET_OFF && online) online_over(net_text());
    if (state == NET_OFF && before != NET_OFF && !menu_open) menu_say(net_text());
}

static void on_frame(void)
{
    if (hurry) { online_hurry(); return; }
    if (in_attract == 0xFF) set_up = 1;
    static int left_out;
    widen();
    if (shakes) shakes--;
    if (late && left_out < 6) left_out++; else { show(); left_out = 0; }
    sound();
    static int exact;
    if (!exact && midi_machine()) { exact = 1; menu_say("EXACT MT-32"); }
    pace();
    flash_on = extras.flash;
    network();
    if (online) { online_frame(); return; }
    press_again();
    events();
    while (menu_open) { widen(); show(); pace(); network(); events(); }     /* the game stands still */
    if (menu_said()) pic.again = 1;
    fights();
    go_back();
}

/* online, on_frame is called by online_run */
static void game_frame(void) { if (online) stack_rest(); else on_frame(); }
static void game_ended(void) { while (online) stack_rest(); longjmp(done, EXITED); }

static void online_run(void)
{
    stack_begin(whole_game);
    for (;;) {
        online_go(net_frame - 1, 0);
        if (eng_m.exited && hurry) longjmp(done, EXITED);
        on_frame();
    }
}

/* ---- the start ---- */

/* the PC, from the beginning. For two PCs, both are the same: with nothing of what a player has saved */
static void power_on(void)
{
    eng_dos_files_again();
    eng_machine_init(game);
    eng_m.no_ems = 1;
    eng_dos_saves(online ? "" : save_dir);
    eng_dos_on_written = save;
    if (eng_dos_load(NULL, NULL)) stop("SF2.EXE cannot be read.");
    lift_init(LIFT_C);
    set_up = 0;
    said[0] = 0;
    memset(&six, 0, sizeof six);
    memset(boss_results, 0, sizeof boss_results);
    boss_again();
    all_still = 0;
    resume.now = 0;
    if (save_dir) state_begin(save_dir);
    if (online) online_begin();
    rules();
}

static void run(void)
{
    const int why = setjmp(done);
    if (why == QUIT || (why == EXITED && !online)) return;
    if (why == GO_ON) state_go_on(same_song);           /* it leaves by the others */
    if (why) {
        if (why == EXITED) net_leave();
        else if (why == SESSION) { save(); save_options(); }
        online = why == SESSION;
        hurry = 0;
        six_ruled = -1;
        touch_chat = online;
        slower = 1;
        memset(held, 0, sizeof held);
        memset(source, 0, sizeof source);
        memset(six_keys, 0, sizeof six_keys);
        repeats = 0;
        shakes = holds = 0;
        menu_open = 0;
        touch_none();
        chat_clear();
        rewind_forget();
        moment_forget();
        audio_waits = online;
        hits_n = 0;
        smooth_put_back(NULL);
        game_typing = 0;
        pic.again = 1;
        power_on();
        audio_again(0);
    }
    if (online) online_run();
    while (eng_clock_run_frame()) {}
}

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
    const char *asked = NULL, *to_join = NULL;
    int ask = 0;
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
        else if (!strcmp(argv[i], "--host")) ask = ASK_HOST;
        else if (!strcmp(argv[i], "--join") && i + 1 < argc) { ask = ASK_JOIN; to_join = argv[++i]; }
        else if (argv[i][0] != '-' && !asked) asked = argv[i];
        else { fprintf(stderr, "usage: sf2 [FOLDER] [--full] [--host | --join ADDRESS]\n"); return 2; }
    }
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER)) {
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)) stop(SDL_GetError());       /* with no sound, then */
    }
    game = find_game(asked);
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
    menu_asks = ask;
    if (to_join) snprintf(join_address, NET_ADDRESS, "%s", to_join);
    eng_dos_print = print;
    find_own();
    power_on();
    find_soundfont();
    audio_begin();
    smooth_begin();
    rewind_picture = keep_picture;
    rewind_show = smooth_put_back;
    on_hit = hit;
    pads_find();
    eng_clock_on_frame(game_frame);
    lift_ended = game_ended;
    void *sounds; size_t sounds_size;
    audio_state(&sounds, &sounds_size);
    moment_part(sounds, sounds_size, NULL);
    moment_part(held, sizeof held, NULL); moment_part(source, sizeof source, NULL); moment_part(raw_held, sizeof raw_held, NULL);
    moment_part(&repeats, sizeof repeats, NULL); moment_part(&repeat_in, sizeof repeat_in, NULL);
    smooth_parts();
    state_saved = saved;
    run();
    router_close();
    save();
    if (!eng_m.exited) save_options();
    else if (!strstr(said, "Thank you for playing")) stop(said);
    SDL_Quit();
    return 0;
}
