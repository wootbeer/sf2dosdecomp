/* main.c - the port: the game in a window, through SDL. The game is the C in game/ on the engine's virtual PC, and
 * calls on_frame here at each frame the PC would show. The picture is in show.c, the keys in input.c, and online play in
 * online.c */
#include "port.h"
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "audio.h"
#include "chat.h"
#include "extras.h"
#include "file.h"
#include "input.h"
#include "midi.h"
#include "moment.h"
#include "net.h"
#include "online.h"
#include "pictures.h"
#include "rewind.h"
#include "router.h"
#include "saves.h"
#include "show.h"
#include "smooth.h"
#include "stack.h"
#include "state.h"
#include "touch.h"
#include "tracks.h"
#include "../engine/clock.h"
#include "../engine/dos.h"
#include "../engine/lift.h"
#include "../engine/machine.h"
#include "../game/x86.h"
#include "../game/six.h"
#include "../game/train.h"
#include "../game/boss.h"
#include "../game/cheat.h"
#include "../game/stop.h"
#include "../game/resume.h"

#define TITLE "Street Fighter II"
#define FRAME_RATE (INS_PER_US * 1e6 / FRAME_INS)       /* 70.09 */

SDL_Window *window;
SDL_Renderer *renderer;
int online, set_up;
static SDL_AudioDeviceID audio;
static const char *save_dir;
static const char *game;                        /* the folder with its files */

static jmp_buf done;
void leave(int why) { longjmp(done, why); }

void stop(const char *text)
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

/* a file that was copied in part can make the game wait forever */
static void check_files(void)
{
    static const struct { const char *name; uint32_t size; } files[] = { { "INDEX.SF2", 63861 }, { "SPRITE1.SF2", 1297466 },
        { "SPRITE2.SF2", 1302349 }, { "GENERAL.SF2", 643620 }, { "BACKDROP.SF2", 774204 } };
    char text[100];
    for (int i = 0; i < 5; i++) {
        const uint32_t size = eng_dos_file_length(files[i].name);
        if (size >= files[i].size) continue;
        snprintf(text, sizeof text, "%s %s", files[i].name, size ? "is not whole. Copy it again." : "was not found next to SF2.EXE.");
        stop(text);
    }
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
static void save_options(void)
{
    char path[1024];
    if (!save_dir || !set_up || online) return;
    snprintf(path, sizeof path, "%sCONFIG.SF2", save_dir);
    FILE *f = file_begin(path);
    if (!f) return;
    for (int i = 0; i < CONFIG_SIZE; i++) fputc(V8(CONFIG + i), f);
    file_end(f, path, 1);
}
static void save(void) { if (save_dir && !online) eng_dos_save_written(save_dir); }

/* what the game prints as it ends */
static char said[512];
static void print(char c) { const size_t n = strlen(said); if (n + 1 < sizeof said && c != '\r') said[n] = c; }

/* ---- the extras' menu ---- */
static void menu_switch(void)
{
    menu_open = !menu_open;
    touch_none();
    show_again = 1;
    if (online) return;                         /* the game goes on, and what is held is in online_input */
    input_up();
    input_wait();
}

static int menu_event(const SDL_Event *e)
{
    int what = 0;
    if (e->type == SDL_KEYDOWN) switch (e->key.keysym.scancode) {
        case SDL_SCANCODE_UP: what = MENU_UP; break;
        case SDL_SCANCODE_DOWN: what = MENU_DOWN; break;
        case SDL_SCANCODE_LEFT: what = MENU_LEFT; break;
        case SDL_SCANCODE_RIGHT: what = MENU_RIGHT; break;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: what = MENU_OK; break;
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: what = MENU_BACK; break;
        default: break;
    }
    if (e->type == SDL_CONTROLLERBUTTONDOWN) switch (e->cbutton.button) {
        case SDL_CONTROLLER_BUTTON_A: what = MENU_OK; break;
        case SDL_CONTROLLER_BUTTON_B: what = MENU_BACK; break;
        case SDL_CONTROLLER_BUTTON_START: menu_switch(); return 1;
        default: break;
    }
    /* a key that is held only moves */
    if (what && !(e->type == SDL_KEYDOWN && e->key.repeat && (what == MENU_OK || what == MENU_BACK))) { menu_key(what); show_again = 1; }
    return what;
}

/* a gamepad's directions in the menu: the D-pad or the stick, again and again while it is held */
static void menu_direction(void)
{
    static int was;
    static Uint32 again;
    const int is = pads_direction(), first = is != was;
    const Uint32 at = SDL_GetTicks();
    was = is;
    if (!is || !menu_open || (!first && (Sint32)(at - again) < 0)) return;
    again = at + (first ? 400 : 100);
    menu_key(is);
    show_again = 1;
}

/* these open the menu, and close it */
static int is_menu_button(const SDL_Event *e)
{
    if (e->type == SDL_KEYDOWN) return !e->key.repeat && e->key.keysym.scancode == SDL_SCANCODE_F12;
    return e->type == SDL_CONTROLLERBUTTONDOWN &&
        (e->cbutton.button == SDL_CONTROLLER_BUTTON_BACK || e->cbutton.button == SDL_CONTROLLER_BUTTON_RIGHTSTICK);
}

/* ---- saved fights ---- */
static int same_song;                           /* when going on */
static void saved(int good) { menu_say(good ? "SAVED" : "COULD NOT SAVE"); show_again = 1; }

static int load_at_start;                       /* 1 to STATES: that fight, from the command line */

void fights(void)
{
    if (load_at_start && set_up && !online) { fight_slot = load_at_start - 1; load_at_start = 0; menu_asks = ASK_LOAD; }
    const int asked = menu_asks;
    if (asked == ASK_ESC) { menu_asks = 0; input_esc(); }
    if (asked != ASK_SAVE && asked != ASK_LOAD) return;
    menu_asks = 0;
    show_again = 1;
    if (online) { menu_say("NOT ONLINE"); return; }
    if (asked == ASK_SAVE) {
        if (state_can_save()) state_save(fight_slot); else menu_say("ONLY IN A FIGHT");
        return;
    }
    input_up();
    if (!set_up || !state_load(fight_slot)) { menu_say(set_up ? "NOTHING TO LOAD" : "NOT YET"); return; }
    smooth_put_back(NULL);
    holds = 30;
    rewind_skip = extras.wide;                  /* there is no wide picture yet */
    audio_again(0);
    shakes = 0;
    menu_say("LOADED");
    same_song = 0;
    leave(GO_ON);
}

/* ---- each frame ---- */
static int wants_rewind(void)
{
    if (!extras.rewind || online || menu_open || game_typing || !rewind_can()) return 0;
    return SDL_GetKeyboardState(NULL)[SDL_SCANCODE_BACKSPACE] || pads_rewind() || (touch_shown && touch_now().what & TOUCH_REWIND);
}

static void quit(void) { net_leave(); leave(QUIT); }

/* a keyboard on the screen, where there is one */
static void text_input(void)
{
    const int wanted = menu_typing() || chat_open || (game_typing && touch_shown);
    if (wanted && !SDL_IsTextInputActive()) SDL_StartTextInput();
    else if (!wanted && SDL_IsTextInputActive()) SDL_StopTextInput();
}

static void key_pressed(SDL_Scancode k, int mod)
{
    if (k == SDL_SCANCODE_F11 || (k == SDL_SCANCODE_RETURN && mod & KMOD_ALT)) full_screen();
    else if (k == SDL_SCANCODE_BACKSPACE && wants_rewind()) {}
    else if (menu_open) {}
    else if (k == SDL_SCANCODE_F7) menu_asks = ASK_SAVE;
    else if (k == SDL_SCANCODE_F8) menu_asks = ASK_LOAD;
    else if (!online) key_event(k, 1);          /* or see online_input */
    else if (k == SDL_SCANCODE_T && !is_own_key(k)) chat_begin();
}

/* the touch controls hide when something else is used. While a name is typed, the keys are those on the screen */
static void hide_touch(const SDL_Event *e)
{
    if (!touch_shown || game_typing || online) return;
    if (e->type != SDL_CONTROLLERBUTTONDOWN && (e->type != SDL_KEYDOWN || e->key.keysym.scancode == SDL_SCANCODE_AC_BACK)) return;
    touch_shown = 0;
    touch_none();
    touch_away();
    show_again = 1;
}

void take_events(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        const int is_key = e.type == SDL_KEYDOWN || e.type == SDL_KEYUP;
        const SDL_Scancode k = is_key ? e.key.keysym.scancode : SDL_SCANCODE_UNKNOWN;
        if (menu_type(&e)) { show_again = 1; continue; }
        if (chat_open && !menu_open && (is_key || e.type == SDL_TEXTINPUT)) { chat_event(&e); continue; }
        if (is_menu_button(&e)) { menu_switch(); continue; }
        const int button = touch_event(&e);
        if (button == 1) { menu_switch(); continue; }
        if (button == 2) { chat_begin(); continue; }
        hide_touch(&e);
        if (menu_open && menu_event(&e)) continue;
        switch (e.type) {
        case SDL_QUIT: quit(); break;
        case SDL_APP_WILLENTERBACKGROUND: save(); save_options(); break;    /* Android may end it there */
        case SDL_WINDOWEVENT:
            show_again = 1;
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && !online) keyboard_up();
            break;
        case SDL_RENDER_TARGETS_RESET: case SDL_RENDER_DEVICE_RESET: show_lost(); break;
        case SDL_CONTROLLERDEVICEADDED: case SDL_CONTROLLERDEVICEREMOVED: pads_gone(); pads_find(); break;
        case SDL_KEYDOWN: if (!e.key.repeat) key_pressed(k, e.key.keysym.mod); break;
        case SDL_KEYUP: if (!online) key_event(k, 0); break;
        }
    }
    menu_direction();
    text_input();
}

/* the player's own pictures, when they are turned on or off */
static void own_pictures(void)
{
    static int own, in_game = -1;
    if (extras.pictures != own) {
        char s[32] = "NO PICTURES FOUND";
        own = extras.pictures;
        if (set_up && !own) smooth_stage_again(0);
        const int n = pictures_on(own, game);
        if (set_up && own) smooth_stage_again(1);
        smooth_art_again();
        if (n) snprintf(s, sizeof s, "%d PICTURE%s OF YOURS", n, n == 1 ? "" : "S");
        if (own) { menu_say(s); show_again = 1; }
    }
    if (in_game != !online) {           /* online the PC's memory is compared, so there they are only shown */
        in_game = !online;
        pictures_in_game(in_game);
        smooth_art_again();
    }
}

void rules(void)
{
    own_pictures();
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
    input_read();
    rules();
}

static int speed(void) { return online ? 100 : extras.speed; }
static int late;                                /* by more than a frame, as when the monitor has 60 Hz and each picture waits for it */

static uint64_t due;                            /* when the PC's next frame begins */
static int quick;                               /* how often a picture did not wait for the monitor, one after another */

static uint64_t wait_until(uint64_t at)
{
    const uint64_t second = SDL_GetPerformanceFrequency();
    uint64_t now;
    while ((now = SDL_GetPerformanceCounter()) < at) {
        const uint64_t ms = (at - now) * 1000 / second;
        SDL_Delay(ms > 1 ? (Uint32)ms - 1 : 0);
    }
    return now;
}

/* returns how long a frame is */
static uint64_t next_frame(void)
{
    const uint64_t second = SDL_GetPerformanceFrequency(), now = SDL_GetPerformanceCounter();
    const uint64_t frame = (uint64_t)(second / FRAME_RATE * 100 / speed() * slower);
    due += frame;
    late = now > due + frame;
    if (now > due + second / 10) due = now;     /* it was held up: do not catch up */
    return frame;
}

static void pace(void) { next_frame(); wait_until(due); }

/* With smooth motion the monitor says when there is a picture, not the PC: its 70 a second do not fit into 60 or 144. In
 * each frame of the PC's this shows a picture for each of the monitor's that begins in it, as things are at that moment */
static void pace_smooth(void)
{
    static uint64_t shown;                      /* the monitor's last picture */
    const uint64_t second = SDL_GetPerformanceFrequency(), frame = next_frame(), begins = due - frame;
    SDL_DisplayMode mode;
    const int known = !SDL_GetCurrentDisplayMode(SDL_GetWindowDisplayIndex(window), &mode) && mode.refresh_rate >= 24;
    const uint64_t each = second / (uint64_t)(known ? mode.refresh_rate : 60);
    for (;;) {
        const uint64_t now = SDL_GetPerformanceCounter(), waits = quick < 8;
        uint64_t at = shown + each;
        if (at <= now) at += (now - at) / each * each + each;
        if (at >= due) break;
        wait_until(waits ? at - each : at);
        smooth_phase = at > begins ? (double)(at - begins) / (double)frame : 0;
        const uint64_t before = SDL_GetPerformanceCounter();
        const int new = show();
        const uint64_t after = SDL_GetPerformanceCounter();
        if (new) quick = after - shown < each / 2 && after - before < each / 4 ? quick + 1 : waits ? 0 : quick;
        shown = new && waits && after > at - each / 2 && after < at + each / 2 ? after : at;
    }
    smooth_phase = 0;
    wait_until(begins);                         /* the PC may be a frame early, but not more */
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

#define REWIND_EACH 3                           /* display frames for each of the game's: about twice as fast */
static int keys_again;                          /* the game has forgotten what is held */
static void go_back(void)
{
    if (!wants_rewind()) return;
    const uint8_t song = music_now;
    input_up();
    if (audio) SDL_ClearQueuedAudio(audio);
    rewinding = 1;
    shakes = 0;
    rewind_to(0);
    for (int n = 1; wants_rewind(); n++) {
        if (n % REWIND_EACH == 0) rewind_to(1);
        menu_say("<< REWIND");
        show_again = 1;
        show();
        pace();
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) quit();
            if (e.type == SDL_RENDER_TARGETS_RESET || e.type == SDL_RENDER_DEVICE_RESET) show_lost();
            if (e.type == SDL_CONTROLLERDEVICEADDED) pads_find();
            touch_event(&e);
        }
    }
    menu_say("");
    rewinding = 0;
    same_song = music_now == song;
    audio_again(same_song);
    keys_again = 1;
    leave(GO_ON);
}

void on_frame(void)
{
    static int left_out, exact;
    if (hurry) { online_hurry(); return; }
    if (in_attract == 0xFF) set_up = 1;
    widen();
    if (shakes) shakes--;
    static int waits;
    if (waits != !!extras.smooth) { waits = !waits; SDL_RenderSetVSync(renderer, waits); quick = 0; show_lost(); }
    if (!waits) { if (late && left_out < 6) left_out++; else { show(); left_out = 0; } }
    sound();
    if (!exact && midi_machine()) { exact = 1; menu_say("EXACT MT-32"); }
    if (waits) pace_smooth(); else pace();
    flash_on = extras.flash;
    network();
    if (online) { online_frame(); return; }
    if (keys_again) { keys_again = 0; input_again(); }
    events();
    while (menu_open) { widen(); show(); pace(); network(); events(); }     /* the game stands still */
    if (menu_said()) show_again = 1;
    fights();
    go_back();
}

/* online, on_frame is called by online_run */
static void game_frame(void) { if (online) stack_rest(); else on_frame(); }
static void game_ended(void) { while (online) stack_rest(); leave(EXITED); }

/* ---- the start ---- */
/* the PC, from the beginning. Online it has nothing of what a player saved, so that both are the same */
static void power_on(void)
{
    eng_dos_files_again();
    eng_machine_init(game);
    eng_m.no_ems = 1;
    eng_dos_saves(online ? "" : save_dir);
    eng_dos_on_written = save;
    if (eng_dos_load(NULL, NULL)) stop("SF2.EXE cannot be read.");
    check_files();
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
        if (why == SESSION) { save(); save_options(); }
        online = why == SESSION;
        online_forget();
        input_forget();
        six_ruled = -1;
        touch_chat = online;
        shakes = holds = 0;
        menu_open = 0;
        touch_none();
        chat_clear();
        rewind_forget();
        moment_forget();
        audio_waits = online;
        smooth_put_back(NULL);
        game_typing = 0;
        show_again = 1;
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

static void open_window(int full)
{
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
}

static void open_sound(void)
{
    const SDL_AudioSpec want = { .freq = AUDIO_RATE, .format = AUDIO_S16SYS, .channels = 2, .samples = 512 };
    audio = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (audio) SDL_PauseAudioDevice(audio, 0);
    else fprintf(stderr, "no sound: %s\n", SDL_GetError());
}

/* what can be written after the program's name. On Windows it has no console, so it is shown in a box */
static int usage(const char *wrong)
{
    static char s[4096];
    int n = wrong ? snprintf(s, sizeof s, "This is not known: %.100s\n\n", wrong) : 0;
    n += snprintf(s + n, sizeof s - n, "sf2dosdecomp [FOLDER OF THE GAME] [OPTIONS]\n\n"
        "  --full, --window\n  --host\n  --join=ADDRESS\n  --name=NAME\n  --load=1 to %d\n  --saves=FOLDER\n\n"
        "The extras, for this time only. With =off they are off:\n\n", STATES);
    extras_usage(s + n, sizeof s - n);
#ifdef _WIN32
    SDL_ShowSimpleMessageBox(wrong ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION, TITLE, s, NULL);
#endif
    fputs(s, wrong ? stderr : stdout);
    return wrong ? 2 : 0;
}

/* the value of --name=value */
static const char *value_of(const char *arg, const char *name)
{
    const size_t n = strlen(name);
    return !strncmp(arg, name, n) && arg[n] == '=' && arg[n + 1] ? arg + n + 1 : NULL;
}

int main(int argc, char **argv)
{
    const char *asked = NULL, *to_join = NULL, *name = NULL, *saves = NULL, *v;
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
        else if (!strcmp(argv[i], "--window")) full = 0;
        else if (!strcmp(argv[i], "--host")) ask = ASK_HOST;
        else if (!strcmp(argv[i], "--join") && i + 1 < argc) { ask = ASK_JOIN; to_join = argv[++i]; }
        else if ((v = value_of(argv[i], "--join"))) { ask = ASK_JOIN; to_join = v; }
        else if ((v = value_of(argv[i], "--name"))) name = v;
        else if ((v = value_of(argv[i], "--saves"))) saves = v;
        else if ((v = value_of(argv[i], "--load")) && *v > '0' && *v <= '0' + STATES && !v[1]) load_at_start = *v - '0';
        else if (!strcmp(argv[i], "--help")) return usage(NULL);
        else if (argv[i][0] != '-' && !asked) asked = argv[i];
        else if (strncmp(argv[i], "--", 2) || !extras_argument(argv[i] + 2)) return usage(argv[i]);
    }
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER)) {
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)) stop(SDL_GetError());       /* with no sound, then */
    }
    game = find_game(asked);
    if (!game) stop("The game's files were not found.\n\nPut SF2.EXE and the .SF2 files of your copy of the game in a folder called gamefiles, next to this program.");
    open_window(full);
    open_sound();
    save_dir = saves_folder(saves);
    if (saves && !save_dir) stop("The folder for the saves cannot be written.");
    extras_load(save_dir);
    menu_asks = ask;
    if (to_join) snprintf(join_address, NET_ADDRESS, "%s", to_join);
    if (name) snprintf(my_name, NET_NAME, "%s", name);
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
    phone_find();
    eng_clock_on_frame(game_frame);
    lift_ended = game_ended;
    void *sounds; size_t sounds_size;
    audio_state(&sounds, &sounds_size);
    moment_part(sounds, sounds_size, NULL);
    input_parts();
    online_parts();
    smooth_parts();
    state_saved = saved;
    run();
    router_close();
    save();
    if (!eng_m.exited) save_options();
    else if (strpbrk(said, "abcdefghijklmnopqrstuvwxyz") && !strstr(said, "Thank you for playing")) stop(said);     /* an error */
    SDL_Quit();
    return 0;
}
