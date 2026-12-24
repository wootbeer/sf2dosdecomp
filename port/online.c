/* online.c - two PCs that play one game (online.h).
 *
 * Both start the game anew, skip its title, and then do the same at each frame. The host is player 1, and also works the menus.
 * The other player's keys come late, so the game goes on as if they still held the last ones. If that was wrong, it goes back
 * to that frame (moment.h) and plays the ones since again, before the next picture. For that it runs on a stack of its
 * own (stack.h), and rests after each frame */
#include "port.h"
#include "online.h"
#include "audio.h"
#include "chat.h"
#include "extras.h"
#include "input.h"
#include "moment.h"
#include "net.h"
#include "router.h"
#include "show.h"
#include "smooth.h"
#include "stack.h"
#include "touch.h"
#include "../engine/clock.h"
#include "../engine/dos.h"
#include "../engine/machine.h"
#include "../game/x86.h"
#include "../game/controls.h"
#include "../game/six.h"
#include "version.h"
#include <stdio.h>
#include <string.h>

int hurry;
double slower = 1;
static uint32_t net_frame;
static uint8_t own_keys[KEYS_SIZE];             /* what this player chose in Option Mode, as KEYS_1 */
static uint8_t raw_held[2];                     /* the host's keys that work the menus */
static int let_go;                              /* what is held does not count until it was let go */

static int own_key(uint8_t pc)
{
    for (int i = 0; i < KEYS_SIZE; i += 2) if (own_keys[i] == pc) return own_keys[i + 1];
    return 0;
}
int is_own_key(SDL_Scancode k) { return own_key(pc_key(k)) != 0; }

void online_forget(void) { hurry = 0; slower = 1; }

void online_begin(void)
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
    for (int i = 0; i < 4; i++) eng_m.mem[0x46C + i] = (uint8_t)(r.seed >> i * 8);     /* the clock: its random numbers begin with it */
    six_ruled = r.six;
    hurry = 1;
    net_frame = 0;
    let_go = 1;
    raw_held[0] = raw_held[1] = 0;
}

void online_hurry(void)
{
    static const struct { int at; uint8_t key; } taps[] = { { 620, 0x1C }, { 760, 0x1C }, { 900, 0x50 }, { 950, 0x1C } };      /* past the title, down to V.S. */
    static int16_t unheard[AUDIO_MOST * 2];
    const int n = hurry++;
    audio_take(unheard, AUDIO_MOST, 1);
    question_answered = 0xFF;
    for (int i = 0; i < 4; i++) {
        if (n == taps[i].at) key(taps[i].key, KEYBOARD, 1);
        if (n == taps[i].at + 5) key(taps[i].key, KEYBOARD, 0);
    }
    if (n % 32 == 0) net_poll();
    if (n > taps[3].at + 5 && (for_two == 0xFF || n > 4000)) {
        hurry = 0;
        set_up = 1;
        show_again = 1;
        char s[40];
        snprintf(s, sizeof s, "%.10s JOINED YOU", net_other());
        menu_say(net_is_host() ? s : net_text());
    }
}

static void add(Pressed *all, Pressed p) { all->what |= p.what; all->six |= p.six; all->start |= p.start; all->back |= p.back; }

/* what this player does now, on anything */
static NetInput online_input(void)
{
    const Uint8 *const k = SDL_GetKeyboardState(NULL);
    Pressed all = { 0, 0, 0, 0 }, p;
    NetInput in = { 0 };
    int raws = 0, any = 0;
    if (menu_open || chat_open || !(SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS)) { let_go = 1; return in; }
    for (int n = 0; n < 2; n++) if (pad_now(n, &p)) add(&all, p);
    if (touch_shown) add(&all, screen_now());
    for (int c = 0; c < SDL_NUM_SCANCODES; c++) if (k[c]) {
        const uint8_t pc = pc_key(c);
        const int button = six_buttons() ? six_key_of(0, c) : -1;
        if (!pc) continue;
        any = 1;
        if (own_key(pc)) all.what |= own_key(pc);
        else if (button >= 0) all.six |= 1 << button;
        else if (pc == 0x01) all.back = 1;
        else if (pc == 0x1C) all.start = 1;
        else if (raws < 2) in.raw[raws++] = pc;
    }
    if (let_go) {
        if (any || all.what || all.six || all.start || all.back) return (NetInput){ 0 };
        let_go = 0;
    }
    in.what = (uint8_t)all.what;
    in.six = (uint8_t)all.six;
    in.more = (uint8_t)((!!all.start) | (all.back || esc_now()) << 1);
    return in;
}

/* the host's other keys work the menus, but not those that the players fight with */
static void menu_keys(NetInput in)
{
    for (int i = 0; i < 2; i++) {
        uint8_t pc = in.raw[i] & 0x7F;
        if (pc == 0x53) pc = 0;                 /* with Ctrl and Alt it restarts the PC */
        for (int k = 0; k < KEYS_SIZE; k += 2) if (!game_typing && (V8(KEYS_1 + k) == pc || V8(KEYS_2 + k) == pc)) pc = 0;
        in.raw[i] = pc;
    }
    for (int i = 0; i < 2; i++) if (raw_held[i] && raw_held[i] != in.raw[0] && raw_held[i] != in.raw[1]) key(raw_held[i], KEYBOARD, 0);
    for (int i = 0; i < 2; i++) if (in.raw[i] && in.raw[i] != raw_held[0] && in.raw[i] != raw_held[1]) key(in.raw[i], KEYBOARD, 1);
    memcpy(raw_held, in.raw, sizeof raw_held);
}

/* on both PCs, what both players did. Only the host's Start and Back count */
static void play_both(NetInput host, NetInput other)
{
    play(0, 0, (Pressed){ host.what, host.six, host.more & 1, host.more & 2 });
    menu_keys(host);
    play(1, 1, (Pressed){ other.what, other.six, 0, 0 });
    input_six();
    key_repeat();
}

#define HASH_EACH 64                            /* frames */
static void online_over(const char *why)
{
    menu_say(why);
    leave(ALONE);
}

static void whole_game(void) { while (eng_clock_run_frame()) {} for (;;) stack_rest(); }

/* the game's next frame. again: it did it before, so what is heard and felt of it waits until all are done */
static void online_go(uint32_t frame, int again)
{
    if (!eng_m.exited) stack_go();
    audio_frame(again);
    hits_felt(frame, again);
}

#define SENT 64
static NetInput sent[SENT], guess[SENT];        /* what this player does, and what the other was guessed to do, by frame */
static uint32_t checked;                        /* the first frame whose guess is not checked yet */

static NetInput theirs_at(uint32_t frame)
{
    NetInput in = { 0 };
    if (!net_get(frame, &in) && net_has()) net_get(net_has() - 1, &in);
    return in;
}

static void online_play_both(uint32_t frame)
{
    const NetInput mine = sent[frame % SENT], theirs = guess[frame % SENT] = theirs_at(frame);
    if (net_is_host()) play_both(mine, theirs); else play_both(theirs, mine);
}

static void online_again(uint32_t from)
{
    const int most = columns();
    audio_back();
    moment_back(from);
    while (from < net_frame) {
        online_play_both(from);
        online_go(from++, 1);
        int wide = most;
        if (extras.wide) smooth_picture(extras.smooth, &wide);     /* the next one may still show it */
        moment_keep(from);
    }
    audio_forward();
    smooth_large_again();
}

/* what came of the other's keys: was it as guessed? */
static void online_check(void)
{
    while (checked < net_has() && checked < net_frame) {
        const NetInput theirs = theirs_at(checked);
        if (memcmp(&theirs, &guess[checked % SENT], sizeof theirs)) online_again(checked);
        if (++checked % HASH_EACH == 0 && !net_same(checked, moment_hash(checked))) { net_leave(); online_over(NET_DIFFERS); }
    }
}

/* the other's keys are too late: wait, or it would be too many frames to do again */
static void wait_for_other(void)
{
    const uint32_t from = SDL_GetTicks();
    int told = 0;
    while (net_frame - checked >= NET_GUESS) {
        network();
        online_check();
        if (SDL_GetTicks() - from <= 300) { SDL_Delay(1); continue; }
        if (!told) menu_say("WAITING FOR THE OTHER PLAYER");
        told = 1;
        take_events();
        show_again = 1;
        show();
        SDL_Delay(10);
    }
    if (told) menu_say("");
}

void online_frame(void)
{
    const int later = net_delay();
    take_events();
    pads_gone();
    if (menu_said()) show_again = 1;
    fights();
    char s[NET_TEXT];
    while (net_heard(s, sizeof s)) chat_line(net_other(), s);
    if (chat_changed()) show_again = 1;
    if (!net_frame) { memset(sent, 0, sizeof sent); checked = 0; }
    moment_keep(net_frame);
    sent[(net_frame + later) % SENT] = online_input();
    net_put(net_frame + later, sent[(net_frame + later) % SENT]);
    online_check();
    wait_for_other();
    if (eng_m.exited && checked == net_frame) leave(EXITED);      /* and that is no guess */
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

/* what was chosen on the menu's Online page */
static void asked_online(void)
{
    const int asked = menu_asks, two = !!(controls_of(0)->state & CTL_IS_TWO_BUTTONS);
    if (asked < ASK_HOST) return;
    menu_asks = 0;
    if (asked == ASK_LEAVE) net_leave();
    else if (asked == ASK_CHAT) { if (online) { menu_open = 0; chat_begin(); } }
    else if (online) return;
    else if (!set_up) menu_asks = asked;        /* its options are not loaded yet */
    else if (!stack_there) menu_say("NOT ON THIS PROCESSOR");
    else if (asked == ASK_HOST)
        net_host(game_version(), my_name, (NetRules){ .card = sound_card, .six = !!extras.six, .bosses = !!extras.bosses, .stop = !!extras.stop,
            .same = !!extras.same, .limit = time_limit, .two = { (uint8_t)two } });
    else net_join(game_version(), my_name, join_address, two);
    if (!online) for (int i = 0; i < KEYS_SIZE; i++) own_keys[i] = V8(KEYS_1 + i);
}

/* how it goes, for that page */
static void tell_menu(int state)
{
    char s[NET_LINES][40] = { "", "", "" }, outside[16];
    const int opened = router_state(outside, sizeof outside);
    snprintf(s[0], 40, "%.31s", net_text());
    if (state == NET_PLAYS) snprintf(s[1], 40, "PING %d MS, DELAY %d FRAMES", net_ping(), net_delay());
    if (state == NET_HOSTS) {
        if (net_own_address()[0]) snprintf(s[1], 40, "HERE: %.20s", net_own_address());
        if (!opened) snprintf(s[2], 40, "ASKING THE ROUTER");
        else if (opened == 1 && outside[0]) snprintf(s[2], 40, "INTERNET: %s", outside);
        else snprintf(s[2], 40, opened == 1 ? "THE ROUTER IS OPEN" : "INTERNET: OPEN UDP PORT %d", NET_PORT);
    }
    if (!memcmp(s, net_lines, sizeof s)) return;
    memcpy(net_lines, s, sizeof s);
    show_again = 1;
}

void network(void)
{
    static int before, router;
    asked_online();
    const int state = net_poll(), was = before;
    before = state;
    if (state == NET_HOSTS && !router) { router = 1; router_open(NET_PORT, net_own_address()); }
    if (state == NET_OFF && router) { router = 0; router_close(); }
    tell_menu(state);
    if (state == NET_PLAYS && !online) leave(SESSION);
    if (state == NET_OFF && online) online_over(net_text());
    if (state == NET_OFF && was != NET_OFF && !menu_open) menu_say(net_text());
}

void online_parts(void) { moment_part(raw_held, sizeof raw_held, NULL); }

void online_run(void)
{
    stack_begin(whole_game);
    for (;;) {
        online_go(net_frame - 1, 0);
        if (eng_m.exited && hurry) leave(EXITED);
        on_frame();
    }
}
