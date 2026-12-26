/* folders.h - where the game's files, the player's own and the saves are (folders.c) */
#ifndef PORT_FOLDERS_H
#define PORT_FOLDERS_H

/* asked: the player's choice, or NULL. NULL: not found */
const char *game_folder(const char *asked);
const char *game_files_wrong(void);     /* a text if one is missing or cut short. After eng_dos_load */

/* With portable.txt next to the program it is the folder saves there, else the user's own. It ends with a slash */
const char *saves_folder(const char *asked);

void find_soundfont(const char *saves);
void find_own(const char *saves);       /* music, pictures and an MT-32's ROMs */
#endif
