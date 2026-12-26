/* saves.h - the folder for the options, high scores and saved fights (saves.c) */
#ifndef PORT_SAVES_H
#define PORT_SAVES_H

/* With portable.txt next to the program it is the folder saves there, else the user's own. asked: another one, or NULL.
 * It ends with a slash. NULL: there is none */
const char *saves_folder(const char *asked);
#endif
