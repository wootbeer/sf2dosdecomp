/* vga.h - the video card (vga.c): text, mode 13h (320 x 200) and VESA mode 105h (1024 x 768) */
#ifndef ENG_VGA_H
#define ENG_VGA_H
#include <stdint.h>

void eng_vga_bios(void);                        /* INT 10h */
uint8_t eng_vga_in(uint16_t port);
void eng_vga_out(uint16_t port, uint8_t v);

/* the picture's size; 0: a text mode */
int eng_vga_size(int *w, int *h);
void eng_vga_row(int y, uint8_t *rgb);          /* one line of it */
uint32_t eng_vga_hash(void);                    /* of what is shown */
#endif
