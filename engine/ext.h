/* ext.h - memory outside the first megabyte (ext.c), in 16 KB pages: what the game gets from the
 * XMS and EMS drivers, the VESA card's memory, and the files the game has written. Snapshots share
 * the pages, and a page is copied only when it is next written. */
#ifndef ENG_EXT_H
#define ENG_EXT_H
#include <stdint.h>

enum {
    EXT_XMS = 0,     EXT_XMS_PAGES = 192,       /* 3 MB: the most the game asks for */
    EXT_EMS = 192,   EXT_EMS_PAGES = 192,
    EXT_VRAM = 384,  EXT_VRAM_PAGES = 64,       /* 1 MB */
    EXT_FILES = 448, EXT_FILE_PAGES = 4,        /* 64 KB for each written file */
    ENG_WFILES = 4,
    EXT_PAGES = EXT_FILES + EXT_FILE_PAGES * ENG_WFILES
};
#define EMS_FRAME 0xD000u                        /* segment of the EMS page frame */

typedef struct ExtPage { int refs; uint8_t b[0x4000]; } ExtPage;

uint8_t eng_ext_read(int page, unsigned off);
void eng_ext_write(int page, unsigned off, uint8_t v);

void eng_xms_call(void);                /* the XMS driver's entry: function in AH */
void eng_ems_call(void);                /* INT 67h */

/* for snapshots: hold or let go of a set of pages, and compare two */
void eng_ext_hold(ExtPage *const *p);
void eng_ext_drop(ExtPage **p);
int eng_ext_same(const ExtPage *a, const ExtPage *b);
#endif
