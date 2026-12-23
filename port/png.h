/* png.h - reads a PNG (png.c) */
#ifndef PORT_PNG_H
#define PORT_PNG_H
#include <stddef.h>
#include <stdint.h>

typedef struct { int w, h; uint8_t *rgba, *index; } Png;       /* index: a colour's place in the PNG's own list, or NULL */
/* 0: it is none, or one that is not read: only up to 4096 x 4096, not interlaced. Free both when done */
int png_read(const uint8_t *p, size_t size, Png *png);
#endif
