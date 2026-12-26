/* saves.c - the folder for the options, high scores and saved fights (saves.h) */
#include "saves.h"
#include "file.h"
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
