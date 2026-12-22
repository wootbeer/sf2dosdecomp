/* ports.h - the PC's I/O ports (ports.c), and the keyboard and joysticks */
#ifndef ENG_PORTS_H
#define ENG_PORTS_H
#include <stdint.h>

uint8_t eng_port_in(uint16_t port);
void eng_port_out(uint16_t port, uint8_t v);
void eng_input_key(uint8_t scancode);           /* set 1; a release has 80h added */
/* joystick 0 or 1, plugged in from now on: x, y -1, 0 or 1, and its two buttons */
void eng_input_stick(int n, int x, int y, int b1, int b2);
#endif
