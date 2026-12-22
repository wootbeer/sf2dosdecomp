/* dos.h - DOS and the BIOS in C (dos.c): the EXE loader, memory blocks, files, interrupts */
#ifndef ENG_DOS_H
#define ENG_DOS_H
#include <stdio.h>

void eng_dos_init(const char *gamedir);         /* the interrupt vectors, the drivers, the files' folder */
/* the EXE at path into memory, ready to start with this command line; 0 done */
int eng_dos_load(const char *path, const char *args);
/* save what the game has written (it stays in memory: the game's folder is never changed) */
int eng_dos_save_written(const char *dir);
extern FILE *eng_dos_trace;                     /* log every DOS call here, or NULL */
#endif
