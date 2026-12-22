/* dosfile.c - files and memory, from DOS. It takes what it needs in registers, so they are used here, and are
 * not as they were afterwards. DOS sets the carry flag when it cannot do something */
#include "x86.h"
#include "lib.h"

enum { DOS = 0x21, DOS_CREATE = 0x3C, DOS_OPEN = 0x3D, DOS_CLOSE = 0x3E, DOS_READ = 0x3F, DOS_WRITE = 0x40, DOS_SEEK = 0x42,
       DOS_ALLOC = 0x48, DOS_FREE = 0x49 };
enum { FROM_START = 0, FROM_HERE = 1, FROM_END = 2 };

/* ---- files ---- */

/* 1: done */
static int dos(uint8_t what)
{
    ah = what;
    dos_int(DOS);
    return !get_cf();
}

static int named(uint8_t what, uint16_t name)
{
    al = 0;
    dx = name;
    return dos(what) ? ax : -1;
}

int file_open(uint16_t name) { return named(DOS_OPEN, name); }

int file_create(uint16_t name)
{
    cx = 0;                             /* a plain file */
    return named(DOS_CREATE, name);
}

void file_close(int file)
{
    bx = file;
    dos(DOS_CLOSE);
}

static int file_move(uint8_t what, int file, uint16_t seg, uint16_t at, uint16_t count)
{
    const uint16_t keep = ds;
    ds = seg; dx = at;
    bx = file; cx = count;
    const int done = dos(what);
    ds = keep;
    return done;
}

int file_read(int file, uint16_t seg, uint16_t at, uint16_t count) { return file_move(DOS_READ, file, seg, at, count); }
int file_write(int file, uint16_t seg, uint16_t at, uint16_t count) { return file_move(DOS_WRITE, file, seg, at, count); }

/* go to a place, and say where that is */
static uint32_t go(int file, uint8_t from, uint32_t place)
{
    bx = file; al = from;
    cx = place >> 16; dx = place;
    return dos(DOS_SEEK) ? (uint32_t)dx << 16 | ax : FILE_ERROR;
}

int file_seek(int file, uint32_t place) { return go(file, FROM_START, place) != FILE_ERROR; }
uint32_t file_tell(int file) { return go(file, FROM_HERE, 0); }

/* it stays where it is in the file */
uint32_t file_size(int file)
{
    const uint32_t here = file_tell(file);
    if (here == FILE_ERROR) return FILE_ERROR;
    const uint32_t size = go(file, FROM_END, 0);
    return size != FILE_ERROR && file_seek(file, here) ? size : FILE_ERROR;
}

/* ---- memory ---- */

uint16_t dos_alloc(uint32_t bytes)
{
    bx = (bytes + 15) >> 4;             /* in units of 16 bytes */
    return dos(DOS_ALLOC) ? ax : 0;
}

int dos_free(uint16_t seg)
{
    es = seg;
    return dos(DOS_FREE);
}
