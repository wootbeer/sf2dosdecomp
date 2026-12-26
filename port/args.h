/* args.h - the command line (args.c) */
#ifndef PORT_ARGS_H
#define PORT_ARGS_H

typedef struct {
    const char *game, *join, *name, *saves;
    int full, host, load;               /* load: 1 to STATES */
    int result;                         /* the program's, if it ends here */
} Args;
int args_read(int argc, char **argv, Args *a);  /* 0: end, as after --help. The extras' go to extras.h */
#endif
