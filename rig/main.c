/* main.c - the test rig: runs the original game on the engine's virtual PC, with no window, from an
 * input script. Options: rig/README.md. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/clock.h"
#include "../engine/dos.h"
#include "../engine/lift.h"
#include "../engine/machine.h"
#include "../engine/ports.h"
#include "../engine/sound.h"
#include "../engine/vga.h"
#include "../game/x86.h"
#include "../game/six.h"
#include "../game/train.h"
#include "../game/boss.h"
#include "../game/cheat.h"
#include "../game/stop.h"
#include "../port/moment.h"
#include "../port/stack.h"
#include "../port/state.h"
#include "../port/rewind.h"
#include "rig.h"

/* ---- the script ---- */
static const struct { const char *name; uint8_t sc; } keys[] = {
    {"esc",1},{"minus",12},{"equals",13},{"backspace",14},{"tab",15},{"enter",28},{"ctrl",29},{"lshift",42},
    {"comma",51},{"period",52},{"slash",53},{"rshift",54},{"alt",56},{"space",57},{"capslock",58},
    {"home",71},{"up",72},{"pgup",73},{"left",75},{"centre",76},{"right",77},{"end",79},{"down",80},{"pgdn",81},{"ins",82},{"del",83},
};

#define TAP_FRAMES 4                    /* longer, and the menus move twice */
typedef struct { long frame; enum { KEY, STICK, POKE8, POKE16, SIX, TRAIN, BOSSES, SAVE, LOAD, REWIND, CHEAT, STOP, SHOW } what; int v[5]; } Event;
static Event *ev;
static int nev;

static int scancode(const char *n)
{
    static const char rows[] = "1234567890\0\0\0\0qwertyuiop\0\0\0\0asdfghjkl\0\0\0\0\0zxcvbnm";
    if (n[0] && !n[1]) for (int i = 0; i < (int)sizeof rows - 1; i++) if (rows[i] == n[0]) return i + 2;
    if (n[0] == 'f' && atoi(n + 1) >= 1 && atoi(n + 1) <= 10) return 58 + atoi(n + 1);
    for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) if (!strcmp(keys[i].name, n)) return keys[i].sc;
    return 0;
}

static void add(Event e)
{
    if (nev % 256 == 0 && !(ev = realloc(ev, (nev + 256) * sizeof *ev))) { fprintf(stderr, "out of memory\n"); exit(1); }
    ev[nev++] = e;
}

/* returns the last frame named */
static long load_script(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[256];
    long last = 0, prev = 0;
    if (!f) { perror(path); exit(1); }
    for (int ln = 1; fgets(line, sizeof line, f); ln++) {
        char at[32], act[16], arg[32]; unsigned o, v; int x[5], used = 0;
        line[strcspn(line, "#\r\n")] = 0;
        if (sscanf(line, "%31s %15s%n", at, act, &used) < 2) { if (strspn(line, " \t") == strlen(line)) continue; goto bad; }
        long fr = at[0] == '+' ? prev + atol(at + 1) : atol(at);
        const char *rest = line + used;
        if (!strcmp(act, "poke") && sscanf(rest, "%x %x", &o, &v) == 2) add((Event){ fr, POKE8, { (int)o, (int)v } });
        else if (!strcmp(act, "pokew") && sscanf(rest, "%x %x", &o, &v) == 2) add((Event){ fr, POKE16, { (int)o, (int)v } });
        else if (!strcmp(act, "six") && sscanf(rest, "%d %x", x, &v) == 2 && (x[0] == 1 || x[0] == 2)) add((Event){ fr, SIX, { x[0] - 1, (int)v } });
        else if (!strcmp(act, "train") && sscanf(rest, "%d", x) == 1) add((Event){ fr, TRAIN, { x[0] } });
        else if (!strcmp(act, "bosses") && sscanf(rest, "%d", x) == 1) add((Event){ fr, BOSSES, { x[0] } });
        else if (!strcmp(act, "save") && sscanf(rest, "%d", x) == 1) add((Event){ fr, SAVE, { x[0] - 1 } });
        else if (!strcmp(act, "load") && sscanf(rest, "%d", x) == 1) add((Event){ fr, LOAD, { x[0] - 1 } });
        else if (!strcmp(act, "rewind") && sscanf(rest, "%d", x) == 1) { rewind_on = 1; add((Event){ fr, REWIND, { x[0] } }); }
        else if (!strcmp(act, "cheat") && sscanf(rest, "%d %d", x, x + 1) == 2 && x[0] >= 1 && x[0] <= (int)sizeof cheats)
            add((Event){ fr, CHEAT, { x[0] - 1, x[1] } });
        else if (!strcmp(act, "stop") && sscanf(rest, "%d", x) == 1) add((Event){ fr, STOP, { x[0] } });
        else if (!strcmp(act, "show") && sscanf(rest, "%x", &o) == 1) add((Event){ fr, SHOW, { (int)o } });
        else if (!strcmp(act, "stick") && sscanf(rest, "%d %d %d %d %d", x, x + 1, x + 2, x + 3, x + 4) == 5) add((Event){ fr, STICK, { x[0], x[1], x[2], x[3], x[4] } });
        else if (sscanf(rest, "%31s", arg) == 1 && scancode(arg)) {
            int sc = scancode(arg);
            if (!strcmp(act, "tap")) { add((Event){ fr, KEY, { sc } }); add((Event){ fr + TAP_FRAMES, KEY, { sc | 0x80 } }); }
            else if (!strcmp(act, "down")) add((Event){ fr, KEY, { sc } });
            else if (!strcmp(act, "up")) add((Event){ fr, KEY, { sc | 0x80 } });
            else goto bad;
        } else goto bad;
        prev = fr;
        if (fr > last) last = fr;
        continue;
bad:    fprintf(stderr, "%s:%d: cannot read: %s\n", path, ln, line);
        exit(1);
    }
    fclose(f);
    return last;
}

static long before;                     /* frames, before the last saved fight was put back */
static jmp_buf done;

static void saved(int good) { printf("%ld %s\n", (long)eng_m.frame_no + before, good ? "saved" : "could not save"); }

static int same_song;
static void apply_events(long fr)
{
    for (int i = 0; i < nev; i++) if (ev[i].frame == fr) {
        const int *v = ev[i].v;
        switch (ev[i].what) {
        case KEY: eng_input_key(v[0]); break;
        case STICK: eng_input_stick(v[0], v[1], v[2], v[3], v[4]); break;
        case POKE8: V8(v[0]) = v[1]; break;
        case POKE16: V16(v[0]) = v[1]; break;
        case SIX: six.on = 1; six.now[v[0]] = v[1]; break;
        case TRAIN: training = (uint8_t)v[0]; break;
        case BOSSES: boss.wanted = (uint8_t)v[0]; break;
        case SAVE: printf(state_can_save() ? "" : "%ld no fight to save\n", fr); state_save(v[0]); break;
        case LOAD: {
            const long now = (long)eng_m.frame_no;
            if (!state_load(v[0])) { printf("%ld no fight %d\n", fr, v[0] + 1); break; }
            before += now - (long)eng_m.frame_no;
            same_song = 0;
            longjmp(done, 3); }
        case REWIND: {
            const long now = (long)eng_m.frame_no;
            const uint8_t song = music_now;
            if (!rewind_can()) { printf("%ld nothing to go back to\n", fr); break; }
            rewind_to(v[0]);
            same_song = music_now == song;
            before += now - (long)eng_m.frame_no;
            printf("%ld went back %ld\n", fr, now - (long)eng_m.frame_no);
            longjmp(done, 3); }
        case CHEAT: ((uint8_t *)&cheats)[v[0]] = (uint8_t)v[1]; break;
        case STOP: hit_stop = (uint8_t)v[0]; break;
        case SHOW: printf("%ld %04X %02X\n", fr, v[0], V8(v[0])); break;
        }
    }
}

/* ---- what comes out ---- */
static struct { long frames, every; const char *shots, *save, *dump; int list; FILE *hash, *sound; } run;

static void le32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = v >> i * 8; }

static void shot(long fr)
{
    int w, h;
    char path[1024];
    if (!eng_vga_size(&w, &h)) return;
    snprintf(path, sizeof path, "%s/f%06ld.bmp", run.shots, fr);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    static uint8_t row[1024 * 3];
    uint8_t hd[54] = { 'B', 'M' };
    le32(hd + 2, 54 + w * h * 3); le32(hd + 10, 54); le32(hd + 14, 40); le32(hd + 18, w); le32(hd + 22, h); hd[26] = 1; hd[28] = 24;
    fwrite(hd, 1, sizeof hd, f);
    for (int y = h - 1; y >= 0; y--) {          /* both widths make rows of a multiple of 4 bytes */
        eng_vga_row(y, row);
        for (int x = 0; x < w * 3; x += 3) { uint8_t t = row[x]; row[x] = row[x + 2]; row[x + 2] = t; }
        fwrite(row, 1, w * 3, f);
    }
    fclose(f);
}

static void sound(int kind, uint32_t a, uint32_t b, uint32_t c)
{
    fprintf(run.sound, "%.3f %c %X %X %u\n", eng_icount / INS_PER_US / 1000, kind, (unsigned)a, (unsigned)b, (unsigned)c);
}

static void on_frame(void)
{
    long fr = (long)eng_m.frame_no + before;
    if (run.hash) fprintf(run.hash, "%ld %08X\n", fr, (unsigned)eng_vga_hash());
    if (run.shots && fr % run.every == 0) shot(fr);
    if (fr >= run.frames) longjmp(done, 1);
    apply_events(fr);
}

/* ---- going back at every frame (port/moment.h), as online play does when input comes late ---- */
static void whole_game(void) { while (eng_clock_run_frame()) {} for (;;) stack_rest(); }
static void rest_for_good(void) { for (;;) stack_rest(); }

static void no_print(char c) {}

/* From every frame, or every few if n is more, go on for n frames with keys that nobody pressed. Then go back, and play one frame as it should be.
   All must be as if the rest had never happened */
static void go_back_always(int n)
{
    static const uint8_t some[] = { 0x48, 0x50, 0x4B, 0x4D, 0x1C, 0x39, 0x1E, 0x2C, 0x10, 0x01 };
    uint32_t r = 1;
    eng_clock_on_frame(stack_rest);
    lift_ended = rest_for_good;
    stack_begin(whole_game);
    stack_go();
    while (!eng_m.exited) {
        void (*const log)(int, uint32_t, uint32_t, uint32_t) = eng_sound_log;
        const uint32_t at = (uint32_t)eng_m.frame_no;
        moment_keep(at);
        eng_sound_log = NULL;
        eng_dos_print = no_print;
        for (int i = 0; at % ((n + 1) / 2) == 0 && i < n && !eng_m.exited; i++) {
            r = r * 1664525 + 1013904223;
            eng_input_key(some[(r >> 20) % sizeof some] | (r >> 28 & 1 ? 0x80 : 0));
            six.now[0] = r >> 8 & 0x3F;
            stack_go();
        }
        moment_back(at);
        eng_sound_log = log;
        eng_dos_print = NULL;
        on_frame();
        stack_go();
    }
}

static FILE *out(const char *path)
{
    FILE *f = !strcmp(path, "-") ? stdout : fopen(path, "w");
    if (!f) { perror(path); exit(1); }
    return f;
}

static void ended(void) { longjmp(done, 2); }

static int usage(void)
{
    fprintf(stderr, "usage: rig GAMEDIR [-i SCRIPT] [-f FRAMES] [-c | -p | -v | -vf] [options: rig/README.md]\n");
    return 2;
}

int main(int argc, char **argv)
{
    const char *exe = NULL, *args = NULL, *cov = NULL, *mem = NULL;
    int mode = LIFT_OFF, only_c = 0, strict = 0, limit = 100, trace = 0, back = 0;
    long last = 0;
    FILE *volatile calls = NULL;
    if (argc < 2 || argv[1][0] == '-') return usage();
    run.every = 70;
    for (int i = 2; i < argc; i++) {
        const char *o = argv[i];
        if (!strcmp(o, "-c")) mode = LIFT_C;
        else if (!strcmp(o, "-p")) { mode = LIFT_C; only_c = 1; }
        else if (!strcmp(o, "-j")) mode = LIFT_JUNK;
        else if (!strcmp(o, "-v")) mode = LIFT_VERIFY;
        else if (!strcmp(o, "-vf")) { mode = LIFT_VERIFY; strict = 1; }
        else if (!strcmp(o, "-l")) run.list = 1;
        else if (!strcmp(o, "-t")) trace = 1;
        else if (i + 1 >= argc) return usage();
        else if (!strcmp(o, "-i")) last = load_script(argv[++i]);
        else if (!strcmp(o, "-f")) run.frames = atol(argv[++i]);
        else if (!strcmp(o, "-s")) run.shots = argv[++i];
        else if (!strcmp(o, "-e")) run.every = atol(argv[++i]);
        else if (!strcmp(o, "-H")) run.hash = out(argv[++i]);
        else if (!strcmp(o, "-A")) run.sound = out(argv[++i]);
        else if (!strcmp(o, "-C")) calls = out(argv[++i]);
        else if (!strcmp(o, "-n")) limit = atoi(argv[++i]);
        else if (!strcmp(o, "-b")) back = atoi(argv[++i]);
        else if (!strcmp(o, "-S")) state_begin(argv[++i]);
        else if (!strcmp(o, "-w")) run.save = argv[++i];
        else if (!strcmp(o, "-d")) run.dump = argv[++i];
        else if (!strcmp(o, "-m")) mem = argv[++i];
        else if (!strcmp(o, "-x")) exe = argv[++i];
        else if (!strcmp(o, "-a")) args = argv[++i];
        else if (!strcmp(o, "-cov")) cov = argv[++i];
        else return usage();
    }
    if (run.every < 1) run.every = 1;
    if (!run.frames) run.frames = last + 280;
    char path[1024];
    if (!exe) { snprintf(path, sizeof path, "%s/SF2.EXE", argv[1]); exe = path; }
    if (!only_c) eng_interpreter = cpu_step;
    eng_machine_init(argv[1]);
    if (mem) {
        if (strcmp(mem, "ems") && strcmp(mem, "xms") && strcmp(mem, "none")) return usage();
        eng_m.no_xms = strcmp(mem, "xms") != 0;
        eng_m.no_ems = strcmp(mem, "ems") != 0;
    }
    if (!eng_m.no_ems) { ww(0x67 * 4, 0); ww(0x67 * 4 + 2, 0xE000); }
    if (eng_dos_load(exe, args)) { fprintf(stderr, "cannot load %s\n", exe); return 1; }
    if (trace) eng_dos_trace = stderr;
    if (run.sound) eng_sound_log = sound;
    lift_init(mode);
    verify_init(strict, limit, cov);
    if (calls) calls_init(calls);
    apply_events(0);
    eng_clock_on_frame(on_frame);
    lift_ended = ended;
    state_saved = saved;
    switch (setjmp(done)) {
    case 0: if (back) go_back_always(back); else while (eng_clock_run_frame()) {} break;
    case 3: state_go_on(same_song); break;
    }
    if (run.hash) fflush(run.hash);
    if (run.sound) fflush(run.sound);
    if (calls) fflush(calls);
    if (run.save) printf("%d files written to %s\n", eng_dos_save_written(run.save), run.save);
    if (run.dump) {
        FILE *f = fopen(run.dump, "wb");
        if (!f) { perror(run.dump); return 1; }
        for (long a = 0; a < 0x10000; a++) fputc(M8(game_dseg, (uint16_t)a), f);
        fclose(f);
    }
    int bad = verify_report(run.list);
    if (eng_m.exited) printf("back to DOS, exit code %d\n", eng_m.exited - 1);
    printf("%ld frames, %llu instructions, digest %08X\n", (long)eng_m.frame_no, (unsigned long long)eng_icount, (unsigned)eng_machine_digest());
    return bad ? 1 : 0;
}
