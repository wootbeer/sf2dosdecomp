/* folders.c - where the game's files, the player's own and the saves are (folders.h) */
#include "folders.h"
#include "file.h"
#include "midi.h"
#include "pictures.h"
#include "tracks.h"
#include "../engine/dos.h"
#include <SDL.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define make_folder(p) _mkdir(p)
#define remove_folder(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define make_folder(p) mkdir(p, 0755)
#define remove_folder(p) rmdir(p)
#endif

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
const char *game_files_wrong(void)
{
    static const struct { const char *name; uint32_t size; } files[] = { { "INDEX.SF2", 63861 }, { "SPRITE1.SF2", 1297466 },
        { "SPRITE2.SF2", 1302349 }, { "GENERAL.SF2", 643620 }, { "BACKDROP.SF2", 774204 },
        { "EXTRAS.SF2", 182 } };
    static char text[100];
    for (int i = 0; i < 6; i++) {
        const uint32_t size = eng_dos_file_length(files[i].name);
        if (size >= files[i].size) continue;
        snprintf(text, sizeof text, "%s %s", files[i].name, size ? "is not whole. Copy it again." : "was not found next to SF2.EXE.");
        return text;
    }
    return NULL;
}

const char *game_folder(const char *asked)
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
void find_soundfont(const char *saves)
{
    char path[1024];
    char *base = SDL_GetBasePath();
    const char *const in[] = { base, "", saves };
    for (int i = 0; i < 3; i++) {
        if (!in[i]) continue;
        snprintf(path, sizeof path, "%ssoundfont.sf2", in[i]);
        SDL_RWops *f = SDL_RWFromFile(path, "rb");
        if (f) { SDL_RWclose(f); midi_font(path); break; }
    }
    SDL_free(base);
}

/* the player's own music and pictures, and the ROMs of an MT-32: folders called music, pictures and mt32 in the same places */
void find_own(const char *saves)
{
    char path[1024];
    char *base = SDL_GetBasePath();
    const char *const in[] = { base, "", saves };
    for (int i = 0; i < 3; i++) if (in[i]) {
        snprintf(path, sizeof path, "%smusic/", in[i]); tracks_folder(path);
        snprintf(path, sizeof path, "%spictures/", in[i]); pictures_folder(path);
        snprintf(path, sizeof path, "%smt32/", in[i]); midi_roms(path);
    }
    SDL_free(base);
}

/* ---- the saves ---- */
static int can_write(const char *dir)
{
    char path[1100];
    snprintf(path, sizeof path, "%stry", dir);
    FILE *f = file_begin(path);
    if (!f) return 0;
    file_end(f, path, 0);
    return 1;
}

static void copy_file(const char *from, const char *to)
{
    static char b[1 << 16];
    FILE *in = fopen(from, "rb"), *out = in ? file_begin(to) : NULL;
    if (out) {
        for (size_t n; (n = fread(b, 1, sizeof b, in)) > 0;) fwrite(b, 1, n, out);
        file_end(out, to, !ferror(in));
    }
    if (in) fclose(in);
}

/* what the user's own folder has, from before the game was portable */
static void copy_old(const char *dir)
{
    static const char *const names[] = { "extras.txt", "CONFIG.SF2", "HIGHSCOR.SF2",
        "fight1.sav", "fight2.sav", "fight3.sav", "fight4.sav", "fight5.sav" };
    char from[1024], to[1024];
    char *old = SDL_GetPrefPath("", "sf2dosdecomp");
    if (!old) return;
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        snprintf(from, sizeof from, "%s%s", old, names[i]);
        snprintf(to, sizeof to, "%s%s", dir, names[i]);
        copy_file(from, to);
    }
    remove_folder(old);                         /* SDL has made it. If there is something in it, it stays */
    SDL_free(old);
}

const char *saves_folder(const char *asked)
{
    static char dir[1024];
    if (asked) {
        const size_t n = strlen(asked);
        snprintf(dir, sizeof dir, "%s%s", asked, n && strchr("/\\", asked[n - 1]) ? "" : "/");
        make_folder(dir);
        return can_write(dir) ? dir : NULL;
    }
#ifndef __ANDROID__
    char *base = SDL_GetBasePath();
    snprintf(dir, sizeof dir, "%sportable.txt", base ? base : "");
    FILE *f = fopen(dir, "rb");
    if (f) {
        fclose(f);
        snprintf(dir, sizeof dir, "%ssaves/", base ? base : "");
        const int new = !make_folder(dir);
        if (can_write(dir)) {
            if (new) copy_old(dir);
            SDL_free(base);
            return dir;
        }
    }
    SDL_free(base);
#endif
    char *own = SDL_GetPrefPath("", "sf2dosdecomp");
    if (!own) return NULL;
    snprintf(dir, sizeof dir, "%s", own);
    SDL_free(own);
    return dir;
}
