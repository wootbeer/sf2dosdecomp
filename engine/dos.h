/* dos.h - DOS and the BIOS in C (dos.c): the EXE loader, memory blocks, files, interrupts */
#ifndef ENG_DOS_H
#define ENG_DOS_H
#include <stdio.h>

void eng_dos_init(const char *gamedir);         /* the interrupt vectors, the drivers, the files' folder */
/* the EXE at path (NULL: SF2.EXE in the game's folder) into memory, ready to start with this command line; 0 done */
int eng_dos_load(const char *path, const char *args);
/* save what the game has written (it stays in memory: the game's folder is never changed) */
int eng_dos_save_written(const char *dir);
/* look for files here first: what an earlier run saved. NULL: nowhere */
void eng_dos_saves(const char *dir);
/* the game's files, by the number in an EngHandle. -1: there is no such file */
const char *eng_dos_file_name(int file);
int eng_dos_file_find(const char *name);
extern void (*eng_dos_on_written)(void);        /* the game has closed a file it wrote */
extern void (*eng_dos_print)(char c);           /* where text goes instead of stdout */
extern FILE *eng_dos_trace;                     /* log every DOS call here, or NULL */
#endif
