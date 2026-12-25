/* input.c - the keyboard, the gamepads and the touch screen (input.h) */
#include "port.h"
#include "input.h"
#include "extras.h"
#include "moment.h"
#include "net.h"
#include "show.h"
#include "touch.h"
#include "../engine/ports.h"
#include "../game/x86.h"
#include "../game/controls.h"
#include "../game/six.h"
#include <string.h>

/* ---- the keyboard ---- */
/* the arrows have the codes of the number pad */
uint8_t pc_key(SDL_Scancode k)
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

/* the six buttons on the keyboard. A key that is chosen in the game's Option Mode keeps that use */
static uint8_t six_keys[2];
int six_key_of(int player, SDL_Scancode k)
{
    static const SDL_Scancode keys[2][6] = {
        { SDL_SCANCODE_U, SDL_SCANCODE_I, SDL_SCANCODE_O, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L },
        { SDL_SCANCODE_R, SDL_SCANCODE_T, SDL_SCANCODE_Y, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H } };
    for (int i = 0; i < 6; i++) if (keys[player][i] == k) return i;
    return -1;
}

static void six_key(SDL_Scancode k, int down)
{
    const uint8_t pc = pc_key(k);
    for (int i = 0; i < KEYS_SIZE && down; i += 2) if (V8(KEYS_1 + i) == pc || V8(KEYS_2 + i) == pc) return;
    for (int n = 0; n < 2; n++) {
        const int i = six_key_of(n, k);
        if (i >= 0 && down) six_keys[n] |= 1 << i;
        if (i >= 0 && !down) six_keys[n] &= ~(1 << i);
    }
}

/* who holds each key: the bits of `who` in input.h */
static uint8_t held[128];
static uint8_t repeats; static int repeat_in;
#define REPEAT_FIRST 35                         /* frames: a PC's half a second, then 11 a second */
#define REPEAT_NEXT 6

/* Ctrl, Alt and Del together would restart the PC: the last of them does not count */
static int restarts(uint8_t pc)
{
    static const uint8_t all[3] = { 0x1D, 0x38, 0x53 };
    int is = 0, n = 0;
    for (int i = 0; i < 3; i++) { is |= all[i] == pc; n += all[i] == pc || held[all[i]]; }
    return is && n == 3;
}

void key(uint8_t pc, int who, int down)
{
    if (!pc || (down && restarts(pc))) return;
    const uint8_t was = held[pc];
    held[pc] = down ? was | who : was & ~who;
    if (!was == !held[pc]) return;
    eng_input_key(down ? pc : pc | 0x80);
    if (down) { repeats = pc; repeat_in = REPEAT_FIRST; }
    else if (repeats == pc) repeats = 0;
}

void key_event(SDL_Scancode k, int down) { key(pc_key(k), KEYBOARD, down); six_key(k, down); }

void key_repeat(void)
{
    if (!repeats || --repeat_in) return;
    eng_input_key(repeats);
    repeat_in = REPEAT_NEXT;
}

static void all_up(int who) { for (int i = 1; i < 128; i++) if (held[i] & who) key(i, who, 0); }
void keyboard_up(void) { six_keys[0] = six_keys[1] = 0; all_up(KEYBOARD); }

/* ---- gamepads ---- */
/* The first plays as player 1's keys, whatever they are set to in the game, and the second as player 2's */
enum { UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8, BUTTON_1 = 0x20, BUTTON_2 = 0x40 };

static SDL_GameController *pad[2];
/* the gamepads and the touch screen. let_go: what is held does not count until it was let go */
static struct { uint8_t now[128], six; int let_go; } source[3];
#define TOUCH_SCREEN 2

static void source_up(int n) { all_up(2 << n); memset(source[n].now, 0, sizeof source[n].now); source[n].six = 0; }
void touch_away(void) { source_up(TOUCH_SCREEN); }
void input_wait(void) { for (int n = 0; n < 3; n++) source[n].let_go = 1; }

void play(int n, int player, Pressed p)
{
    uint8_t now[128] = { 0 };
    for (int i = 0; i < 6; i++) {
        const uint16_t k = (player ? KEYS_2 : KEYS_1) + i * 2;
        if (p.what & V8(k + 1)) now[V8(k) & 0x7F] = 1;
    }
    if (source[n].let_go) { if (p.what || p.six || p.start || p.back) return; source[n].let_go = 0; }
    source[n].six = (uint8_t)p.six;
    if (p.start) now[0x1C] = 1;                   /* Enter */
    if (p.back) now[0x01] = 1;                    /* Esc */
    for (int i = 1; i < 128; i++) if (now[i] != source[n].now[i]) key(i, 2 << n, now[i]);
    memcpy(source[n].now, now, sizeof now);
    question_answered = 0xFF;                   /* the game asks for a word, which these cannot type */
}

void pads_find(void)
{
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (!SDL_IsGameController(i) || SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i))) continue;
        for (int n = 0; n < 2; n++) if (!pad[n]) { pad[n] = SDL_GameControllerOpen(i); break; }
    }
}

int pad_now(int n, Pressed *p)
{
    SDL_GameController *c = pad[n];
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
    *p = (Pressed){ what, six_now, B(START), 0 };       /* Back is for the extras */
#undef B
    return 1;
}

Pressed screen_now(void)
{
    const Touch t = touch_now();
    return (Pressed){ t.what & 0xFF, t.six, t.what & TOUCH_START, t.what & TOUCH_BACK };
}

void pads_gone(void)
{
    for (int n = 0; n < 2; n++) if (pad[n] && !SDL_GameControllerGetAttached(pad[n])) {
        SDL_GameControllerClose(pad[n]);
        pad[n] = NULL;
        if (!online) source_up(n);
    }
}

int pads_direction(void)
{
    Pressed p;
    int what = 0;
    for (int n = 0; n < 2; n++) if (pad_now(n, &p)) what |= p.what;
    return what & UP ? MENU_UP : what & DOWN ? MENU_DOWN : what & LEFT ? MENU_LEFT : what & RIGHT ? MENU_RIGHT : 0;
}

int pads_rewind(void)
{
    int is = 0;
    for (int n = 0; n < 2; n++) if (pad[n]) is |= SDL_GameControllerGetButton(pad[n], SDL_CONTROLLER_BUTTON_LEFTSTICK);
    return is;
}

/* online, six_keys and the touch screen's are never set here */
void input_six(void)
{
    six.now[0] = six_keys[0] | source[0].six | source[TOUCH_SCREEN].six;
    six.now[1] = six_keys[1] | source[1].six;
}

static int esc_left;                            /* frames */
void input_esc(void) { esc_left = 6; }
int esc_now(void) { return esc_left && esc_left--; }

void input_read(void)
{
    Pressed p;
    if (esc_left) key(0x01, KEYBOARD, --esc_left > 0);
    pads_gone();
    for (int n = 0; n < 2; n++) if (pad_now(n, &p)) play(n, n, p);
    if (touch_shown) play(TOUCH_SCREEN, 0, screen_now());
    key_repeat();
    input_six();
}

/* ---- hits ---- */
#define SHAKE_FRAMES 12
#ifdef __ANDROID__
static SDL_Haptic *phone;                       /* its own motor */
void phone_find(void)
{
    if (SDL_InitSubSystem(SDL_INIT_HAPTIC)) return;
    for (int i = 0; i < SDL_NumHaptics() && !phone; i++) {
        const char *const name = SDL_HapticName(i);
        if (name && !strcmp(name, "VIBRATOR_SERVICE")) phone = SDL_HapticOpen(i);       /* so SDL calls it */
    }
    if (phone && SDL_HapticRumbleInit(phone)) { SDL_HapticClose(phone); phone = NULL; }
}
/* only while it is played on its screen */
static void phone_shake(int force, int ms) { if (phone && touch_shown) SDL_HapticRumblePlay(phone, force / 65535.0f, (Uint32)ms); }
#else
void phone_find(void) {}
static void phone_shake(int force, int ms) { (void)force; (void)ms; }
#endif

#define HARD 17                                 /* a light hit takes 8 of the health, a heavy one 17, and more at the higher levels */
static void feel(int player, int points, int left)
{
    if (extras.shake && (points >= HARD || !left)) shakes = SHAKE_FRAMES;
    if (extras.rumble && in_attract != 0xFF) for (int n = 0; n < 2; n++) {
        const int who = !online ? n : net_is_host() ? 0 : 1;    /* online, both gamepads are this player's */
        int force = left ? 0x3000 + points * 0x0900 : 0xFFFF;
        if (who != player) force /= 3;
        if (force > 0xFFFF) force = 0xFFFF;
        const int ms = left ? 100 + points * 10 : 500;
        if (pad[n]) SDL_GameControllerRumble(pad[n], (Uint16)force, (Uint16)(force / 2), (Uint32)ms);
        if (!n) phone_shake(force, ms);
    }
}

/* Online, a hit waits until its frame is over. When the game goes back and it happens again, it is not felt twice */
typedef struct { int player, points, left; } Hit;
static Hit hits[4];
static int hits_n;
static uint32_t felt[2];                        /* at which frame, from 1 */
void hit(int player, int points, int left)
{
    if (!online) feel(player, points, left);
    else if (hits_n < 4) hits[hits_n++] = (Hit){ player, points, left };
}

void hits_felt(uint32_t frame, int again)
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

/* ---- when the game stops, or goes back ---- */
void input_up(void)
{
    keyboard_up();
    for (int n = 0; n < 3; n++) source_up(n);
    repeats = 0;
}

void input_forget(void)
{
    memset(held, 0, sizeof held);
    memset(source, 0, sizeof source);
    memset(six_keys, 0, sizeof six_keys);
    memset(felt, 0, sizeof felt);
    esc_left = 0;
    repeats = 0;
    hits_n = 0;
}

void input_again(void)
{
    const Uint8 *const now = SDL_GetKeyboardState(NULL);
    for (int k = 0; k < SDL_NUM_SCANCODES; k++) if (now[k] && k != SDL_SCANCODE_BACKSPACE) key_event(k, 1);
}

void input_parts(void)
{
    moment_part(held, sizeof held, NULL);
    moment_part(source, sizeof source, NULL);
    moment_part(&repeats, sizeof repeats, NULL);
    moment_part(&repeat_in, sizeof repeat_in, NULL);
}
