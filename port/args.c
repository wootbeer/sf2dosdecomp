/* args.c - the command line (args.h) */
#include "args.h"
#include "extras.h"
#include "port.h"
#include "state.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>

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

int args_read(int argc, char **argv, Args *a)
{
    const char *v;
    for (int i = 1; i < argc; i++) {
        const char *const s = argv[i];
        if (!strcmp(s, "--full")) a->full = 1;
        else if (!strcmp(s, "--window")) a->full = 0;
        else if (!strcmp(s, "--host")) a->host = 1;
        else if (!strcmp(s, "--join") && i + 1 < argc) a->join = argv[++i];
        else if ((v = value_of(s, "--join"))) a->join = v;
        else if ((v = value_of(s, "--name"))) a->name = v;
        else if ((v = value_of(s, "--saves"))) a->saves = v;
        else if ((v = value_of(s, "--load")) && *v > '0' && *v <= '0' + STATES && !v[1]) a->load = *v - '0';
        else if (!strcmp(s, "--help")) { a->result = usage(NULL); return 0; }
        else if (*s != '-' && !a->game) a->game = s;
        else if (strncmp(s, "--", 2) || !extras_argument(s + 2)) { a->result = usage(s); return 0; }
    }
    return 1;
}
