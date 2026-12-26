/* file.c - files that are written whole or not at all (file.h) */
#include "file.h"

FILE *file_begin(const char *path)
{
    char part[1200];
    snprintf(part, sizeof part, "%s.new", path);
    return fopen(part, "wb");
}

int file_end(FILE *f, const char *path, int good)
{
    char part[1200];
    snprintf(part, sizeof part, "%s.new", path);
    if (ferror(f)) good = 0;
    if (fclose(f)) good = 0;
#ifdef _WIN32
    if (good) remove(path);                     /* rename does not replace there */
#endif
    if (!good || rename(part, path)) { remove(part); good = 0; }
    return good;
}
