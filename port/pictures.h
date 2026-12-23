/* pictures.h - an extra: the player's own pictures in place of the game's, from a folder called pictures (pictures.c) */
#ifndef PORT_PICTURES_H
#define PORT_PICTURES_H
void pictures_folder(const char *path); /* look there, too, up to three. With a / at the end */
/* Each time it is turned on, the files are read again. game: the folder with the game's files. It gives how many are used */
int pictures_on(int on, const char *game);
#endif
