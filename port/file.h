/* file.h - files that are written whole or not at all (file.c) */
#ifndef PORT_FILE_H
#define PORT_FILE_H
#include <stdio.h>

/* a file is written next to the old one, which stays until the new one is whole */
FILE *file_begin(const char *path);
int file_end(FILE *f, const char *path, int good);      /* returns 1 if it is in place */
#endif
